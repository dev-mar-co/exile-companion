#include "services/trade/listeditem.h"

#include "core/data/livetradedata.h"

#include <QJsonArray>
#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

QList<ListedProperty> properties(const QJsonValue &json)
{
    QList<ListedProperty> out;
    for (const QJsonValueConstRef entry : json.toArray()) {
        const QJsonObject object = entry.toObject();
        ListedProperty property;
        property.name = withoutTradeMarkup(object.value("name"_L1).toString());
        const int mode = object.value("displayMode"_L1).toInt();
        property.layout = mode == 1 ? ListedProperty::Layout::ValueFirst
            : mode == 3 ? ListedProperty::Layout::Inserted : ListedProperty::Layout::NameFirst;
        for (const QJsonValueConstRef value : object.value("values"_L1).toArray()) {
            const QJsonArray pair = value.toArray();
            property.values << ListedProperty::Value{withoutTradeMarkup(pair.at(0).toString()), pair.at(1).toInt()};
        }
        if (!property.name.isEmpty() || !property.values.isEmpty())
            out << property;
    }
    return out;
}

/// The ranges of one modifier. With a `stat`, only those that name it.
QList<RollRange> rollRanges(const QJsonObject &mod, const QString &stat = {})
{
    QList<RollRange> out;
    for (const QJsonValueConstRef entry : mod.value("magnitudes"_L1).toArray()) {
        const QJsonObject range = entry.toObject();
        if (stat.isEmpty() || range.value("hash"_L1).toString() == stat)
            out << RollRange{range.value("min"_L1).toString(), range.value("max"_L1).toString()};
    }
    return out;
}

void addTier(ListedModifier &modifier, const QJsonObject &mod)
{
    if (const QString tier = mod.value("tier"_L1).toString(); !tier.isEmpty())
        modifier.tiers << tier;
}

/// An entry that brings its own details.
ListedModifier detailed(const QJsonObject &json, const QString &group)
{
    ListedModifier out;
    out.group = group;
    out.text = withoutTradeMarkup(json.value("description"_L1).toString());
    // "stat.fractured.stat_709508406" is more exact than the list it is in.
    const QStringList hash = json.value("hash"_L1).toString().split(u'.');
    if (hash.size() == 3 && hash.first() == "stat"_L1)
        out.group = hash.at(1);
    const QJsonArray mods = json.value("mods"_L1).toArray();
    for (const QJsonValueConstRef mod : mods)
        addTier(out, mod.toObject());
    // The ranges of several modifiers do not say what each one added.
    if (mods.size() == 1)
        out.ranges = rangesFor(out.text, rollRanges(mods.first().toObject()));
    return out;
}

/// An entry that is a plain text. Its details are elsewhere, at the same place.
ListedModifier plain(const QString &text, const QString &group, const QJsonArray &hash, const QJsonArray &mods)
{
    ListedModifier out;
    out.group = group;
    out.text = withoutTradeMarkup(text);
    const QJsonArray indexes = hash.at(1).toArray();
    for (const QJsonValueConstRef index : indexes)
        addTier(out, mods.at(index.toInt(-1)).toObject());
    if (indexes.size() == 1)
        out.ranges = rangesFor(out.text, rollRanges(mods.at(indexes.first().toInt(-1)).toObject(), hash.at(0).toString()));
    return out;
}

} // namespace

QList<std::pair<qsizetype, qsizetype>> numbersIn(const QString &text)
{
    static const QRegularExpression number(u"\\d+(?:\\.\\d+)?"_s);
    QList<std::pair<qsizetype, qsizetype>> out;
    for (const QRegularExpressionMatch &match : number.globalMatch(text))
        out.append({match.capturedStart(), match.capturedLength()});
    return out;
}

QList<RollRange> rangesFor(const QString &text, const QList<RollRange> &ranges)
{
    const auto numbers = numbersIn(text);
    if (numbers.isEmpty() || ranges.size() < numbers.size())
        return {};

    QList<RollRange> usable = ranges;
    for (RollRange &range : usable) {
        bool isMin = false;
        bool isMax = false;
        const double min = range.min.toDouble(&isMin);
        const double max = range.max.toDouble(&isMax);
        if (!isMin || !isMax)
            return {};
        // "51% reduced" is -51 to the site.
        if (min <= 0 && max <= 0) {
            const auto positive = [](const QString &value) { return value.startsWith(u'-') ? value.sliced(1) : value; };
            range = {positive(range.max), positive(range.min)};
        }
    }

    QList<RollRange> found;
    for (qsizetype first = 0; first + numbers.size() <= usable.size(); ++first) {
        bool fits = true;
        for (qsizetype i = 0; i < numbers.size() && fits; ++i) {
            const double value = QStringView(text).sliced(numbers.at(i).first, numbers.at(i).second).toDouble();
            const double min = usable.at(first + i).min.toDouble();
            const double max = usable.at(first + i).max.toDouble();
            const auto within = [&](double v) { return v >= min - 0.005 && v <= max + 0.005; };
            fits = within(value) || within(-value);
        }
        if (!fits)
            continue;
        const QList<RollRange> candidate = usable.sliced(first, numbers.size());
        if (!found.isEmpty() && found != candidate)
            return {};
        found = candidate;
    }
    return found;
}

ListedItem listedItem(const QJsonObject &json)
{
    ListedItem out;
    out.name = json.value("name"_L1).toString();
    out.typeLine = withoutTradeMarkup(json.value("typeLine"_L1).toString());
    out.rarity = json.value("rarity"_L1).toString();
    // Never a file of this computer.
    if (const QUrl icon(json.value("icon"_L1).toString()); icon.scheme().startsWith("http"_L1))
        out.icon = icon;
    out.itemLevel = json.value("ilvl"_L1).toInt();
    out.stackSize = std::max(1, json.value("stackSize"_L1).toInt(1));
    out.identified = json.value("identified"_L1).toBool(true);
    out.corrupted = json.value("corrupted"_L1).toBool();
    out.sockets = int(json.value("sockets"_L1).toArray().size());
    out.properties = properties(json.value("properties"_L1));
    out.requirements = properties(json.value("requirements"_L1));
    out.skills = properties(json.value("grantedSkills"_L1));

    const QJsonObject extended = json.value("extended"_L1).toObject();
    static const std::pair<QLatin1StringView, QString> groups[] = {
        {"enchantMods"_L1, u"enchant"_s},       {"runeMods"_L1, u"rune"_s},
        {"utilityMods"_L1, u"utility"_s},       {"implicitMods"_L1, u"implicit"_s},
        {"fracturedMods"_L1, u"fractured"_s},   {"explicitMods"_L1, u"explicit"_s},
        {"craftedMods"_L1, u"crafted"_s},       {"desecratedMods"_L1, u"desecrated"_s},
        {"mutatedMods"_L1, u"mutated"_s},
    };
    for (const auto &[key, group] : groups) {
        const QJsonArray entries = json.value(key).toArray();
        const QJsonArray mods = extended.value("mods"_L1).toObject().value(group).toArray();
        QJsonArray hashes = extended.value("hashes"_L1).toObject().value(group).toArray();
        if (hashes.size() != entries.size())
            hashes = {}; // No telling which belongs to which.
        for (qsizetype i = 0; i < entries.size(); ++i) {
            const QJsonValue entry = entries.at(i);
            const ListedModifier modifier = entry.isString()
                ? plain(entry.toString(), group, hashes.at(i).toArray(), mods)
                : detailed(entry.toObject(), group);
            if (!modifier.text.isEmpty())
                out.modifiers << modifier;
        }
    }
    // Only names such as "Prefix05", which tell the kind and nothing else.
    for (const QJsonValueConstRef entry : json.value("veiledMods"_L1).toArray()) {
        ListedModifier modifier;
        modifier.group = u"veiled"_s;
        if (const QString name = entry.toString(); name.startsWith("Prefix"_L1))
            modifier.tiers << u"P"_s;
        else if (name.startsWith("Suffix"_L1))
            modifier.tiers << u"S"_s;
        out.modifiers << modifier;
    }
    return out;
}

} // namespace ec
