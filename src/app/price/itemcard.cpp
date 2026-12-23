#include "app/price/itemcard.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

QString kindOf(int colour)
{
    switch (colour) {
    case 1: return u"augmented"_s;
    case 4: return u"fire"_s;
    case 5: return u"cold"_s;
    case 6: return u"lightning"_s;
    case 7: return u"chaos"_s;
    default: return u"value"_s;
    }
}

CardLine line(const ListedProperty &property)
{
    CardLine out;
    const auto add = [&](const QString &text, const QString &kind) {
        if (!text.isEmpty())
            out.parts << TextPart{text, kind};
    };
    const QString label = u"label"_s;

    if (property.layout == ListedProperty::Layout::Inserted) {
        QString rest = property.name;
        for (qsizetype i = 0; i < property.values.size(); ++i) {
            const QString place = u"{%1}"_s.arg(i);
            const qsizetype at = rest.indexOf(place);
            if (at < 0)
                continue;
            add(rest.first(at), label);
            add(property.values.at(i).text, kindOf(property.values.at(i).colour));
            rest = rest.sliced(at + place.size());
        }
        add(rest, label);
        return out;
    }
    const bool nameFirst = property.layout == ListedProperty::Layout::NameFirst;
    if (nameFirst)
        add(property.values.isEmpty() || property.name.isEmpty() ? property.name : property.name + u": "_s, label);
    for (qsizetype i = 0; i < property.values.size(); ++i) {
        if (i > 0)
            add(u", "_s, label);
        add(property.values.at(i).text, kindOf(property.values.at(i).colour));
    }
    if (!nameFirst && !property.name.isEmpty())
        add(u" "_s + property.name, label);
    return out;
}

QList<CardLine> lines(const QList<ListedProperty> &properties)
{
    QList<CardLine> out;
    for (const ListedProperty &property : properties)
        out << line(property);
    return out;
}

CardModifier modifier(const ListedModifier &listed)
{
    CardModifier out;
    out.group = listed.group;

    const auto numbers = numbersIn(listed.text);
    qsizetype done = 0;
    if (listed.ranges.size() == numbers.size()) {
        for (qsizetype i = 0; i < numbers.size(); ++i) {
            const RollRange &range = listed.ranges.at(i);
            if (range.min == range.max)
                continue; // Always the same.
            const qsizetype end = numbers.at(i).first + numbers.at(i).second;
            out.parts << TextPart{listed.text.sliced(done, end - done), u"modifier"_s}
                      << TextPart{u"(%1-%2)"_s.arg(range.min, range.max), u"range"_s};
            done = end;
        }
    }
    if (done < listed.text.size())
        out.parts << TextPart{listed.text.sliced(done), u"modifier"_s};

    QStringList tiers;
    bool prefix = false;
    bool suffix = false;
    for (const QString &tier : listed.tiers) {
        prefix |= tier.startsWith(u'P');
        suffix |= tier.startsWith(u'S');
        // Modifiers from essences have the tier 0, which says nothing.
        if (const int number = QStringView(tier).sliced(1).toInt(); number > 0)
            tiers << u"T%1"_s.arg(number);
    }
    out.affix = prefix && suffix ? u"both"_s : prefix ? u"prefix"_s : suffix ? u"suffix"_s : QString();
    out.tier = tiers.join(u'+');
    return out;
}

} // namespace

ItemCard itemCard(const ListedItem &item)
{
    ItemCard out;
    out.name = item.name.isEmpty() ? item.typeLine : item.name;
    out.base = item.name.isEmpty() ? QString() : item.typeLine;
    out.icon = item.icon;
    out.rarity = item.rarity.toLower();
    out.itemLevel = item.itemLevel;
    out.stackSize = item.stackSize;
    out.sockets = item.sockets;
    if (!item.identified)
        out.states << u"unidentified"_s;
    if (item.corrupted)
        out.states << u"corrupted"_s;

    QList<ListedProperty> properties = item.properties;
    // The first one names the class of the item.
    if (!properties.isEmpty() && properties.first().values.isEmpty())
        out.itemClass = properties.takeFirst().name;
    out.properties = lines(properties);
    out.requirements = lines(item.requirements);
    out.skills = lines(item.skills);

    static const QStringList fixed{u"enchant"_s, u"rune"_s, u"utility"_s, u"implicit"_s};
    for (const ListedModifier &listed : item.modifiers)
        (fixed.contains(listed.group) ? out.fixedModifiers : out.modifiers) << modifier(listed);
    std::ranges::stable_sort(out.modifiers, {}, [](const CardModifier &entry) {
        return entry.affix == "prefix"_L1 ? 0 : entry.affix == "suffix"_L1 ? 2 : 1;
    });
    return out;
}

} // namespace ec
