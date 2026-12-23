#include "app/price/filteredits.h"

#include "core/item/category.h"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace ec::filteredits {
namespace {

using Number = std::optional<NumberFilter> ItemFilters::*;
using Flag = std::optional<bool> ItemFilters::*;

const QList<std::pair<QString, Number>> &numbers()
{
    static const QList<std::pair<QString, Number>> all{
        {u"itemLevel"_s, &ItemFilters::itemLevel},
        {u"requiredLevel"_s, &ItemFilters::requiredLevel},
        {u"mapTier"_s, &ItemFilters::mapTier},
        {u"areaLevel"_s, &ItemFilters::areaLevel},
        {u"gemLevel"_s, &ItemFilters::gemLevel},
        {u"gemSockets"_s, &ItemFilters::gemSockets},
        {u"quality"_s, &ItemFilters::quality},
        {u"augmentSockets"_s, &ItemFilters::augmentSockets},
        {u"unidentifiedTier"_s, &ItemFilters::unidentifiedTier},
        {u"unrevealedModifiers"_s, &ItemFilters::unrevealedModifiers},
        {u"stackSize"_s, &ItemFilters::stackSize},
    };
    return all;
}

const QList<std::pair<QString, Flag>> &flags()
{
    static const QList<std::pair<QString, Flag>> all{
        {u"corrupted"_s, &ItemFilters::corrupted},   {u"twiceCorrupted"_s, &ItemFilters::twiceCorrupted},
        {u"mirrored"_s, &ItemFilters::mirrored},     {u"sanctified"_s, &ItemFilters::sanctified},
        {u"fractured"_s, &ItemFilters::fractured},   {u"identified"_s, &ItemFilters::identified},
    };
    return all;
}

QString hiddenKey(StatFilter::Hidden hidden)
{
    using Hidden = StatFilter::Hidden;
    switch (hidden) {
    case Hidden::No: return {};
    case Hidden::ConstantRoll: return u"constantRoll"_s;
    case Hidden::EmptyModifier: return u"emptyModifier"_s;
    case Hidden::Crafting: return u"crafting"_s;
    case Hidden::LowSkillLevel: return u"lowSkillLevel"_s;
    case Hidden::MinorDamage: return u"minorDamage"_s;
    case Hidden::LowItemLevel: return u"lowItemLevel"_s;
    case Hidden::Waystone: return u"waystone"_s;
    case Hidden::PartOfTotal: return u"partOfTotal"_s;
    case Hidden::AugmentOnly: return u"augmentOnly"_s;
    }
    Q_UNREACHABLE_RETURN({});
}

QString elementKey(StatFilter::Element element)
{
    switch (element) {
    case StatFilter::Element::Any: return u"any"_s;
    case StatFilter::Element::Fire: return u"fire"_s;
    case StatFilter::Element::Cold: return u"cold"_s;
    case StatFilter::Element::Lightning: return u"lightning"_s;
    }
    Q_UNREACHABLE_RETURN({});
}

QString affixKey(StatFilter::Affix affix)
{
    switch (affix) {
    case StatFilter::Affix::Any: return u"any"_s;
    case StatFilter::Affix::Prefix: return u"prefix"_s;
    case StatFilter::Affix::Suffix: return u"suffix"_s;
    }
    Q_UNREACHABLE_RETURN({});
}

double stepOf(const FilterRoll &roll)
{
    const double size = std::abs(roll.value);
    switch (roll.precision) {
    case FilterRoll::Precision::Whole: return 1;
    case FilterRoll::Precision::Hundredths: return 0.01;
    case FilterRoll::Precision::Automatic: return size >= 10 ? 1 : size >= 2.3 ? 0.1 : 0.01;
    }
    Q_UNREACHABLE_RETURN(1);
}

/// "+#% to Fire Resistance" with the value of the item in it.
QString withValue(QString text, const std::optional<FilterRoll> &roll)
{
    if (!roll)
        return text;
    static const QRegularExpression placeholder(u"([+-]?)#"_s);
    QString out;
    qsizetype end = 0;
    for (const QRegularExpressionMatch &match : placeholder.globalMatch(text)) {
        out += QStringView(text).sliced(end, match.capturedStart() - end);
        if (match.captured(1) == "+"_L1 && roll->value >= 0)
            out += u'+';
        out += numberText(roll->value);
        end = match.capturedEnd();
    }
    out += QStringView(text).sliced(end);
    return out;
}

QVariant limit(const std::optional<double> &value) { return value ? QVariant(*value) : QVariant(); }

/// At which quality the value was worked out, or 0 for values without any.
int assumedQuality(const StatFilter &filter, const Item &item)
{
    using Property = StatFilter::Property;
    const bool depends = filter.property == Property::Armour || filter.property == Property::Evasion
        || filter.property == Property::EnergyShield || filter.property == Property::TotalDps
        || filter.property == Property::PhysicalDps;
    return depends && item.isModifiable() ? std::max(20, item.quality.value_or(0)) : 0;
}

} // namespace

QString tagKey(StatFilter::Tag tag)
{
    using Tag = StatFilter::Tag;
    switch (tag) {
    case Tag::Pseudo: return u"pseudo"_s;
    case Tag::Explicit: return u"explicit"_s;
    case Tag::Implicit: return u"implicit"_s;
    case Tag::Crafted: return u"crafted"_s;
    case Tag::Enchant: return u"enchant"_s;
    case Tag::Corrupted: return u"corrupted"_s;
    case Tag::Fractured: return u"fractured"_s;
    case Tag::Augment: return u"augment"_s;
    case Tag::Sanctum: return u"sanctum"_s;
    case Tag::Desecrated: return u"desecrated"_s;
    case Tag::Skill: return u"skill"_s;
    case Tag::Variant: return u"variant"_s;
    case Tag::Mutated: return u"mutated"_s;
    case Tag::Property: return {};
    }
    Q_UNREACHABLE_RETURN({});
}

QString title(const StatFilter &filter)
{
    // What was chosen has no value of its own, only limits.
    const bool own = !filter.added && filter.replaced.isEmpty();
    return own ? withValue(filter.text, filter.roll).trimmed() : filter.text;
}

QString numberText(double value, int decimals)
{
    QString text = QString::number(value, 'f', decimals);
    if (text.contains(u'.')) {
        while (text.endsWith(u'0'))
            text.chop(1);
        if (text.endsWith(u'.'))
            text.chop(1);
    }
    return text == "-0"_L1 ? u"0"_s : text;
}

ItemHeader header(const Item &item)
{
    ItemHeader out;
    const bool unique = item.isUnique() && !item.base->uniqueBase.isEmpty();
    out.name = unique ? item.base->name : item.title.isEmpty() ? item.base->name : item.title;
    out.base = unique ? item.base->uniqueBase : item.title.isEmpty() ? QString() : item.base->name;
    if (item.rarity) {
        switch (*item.rarity) {
        case Rarity::Normal: out.rarity = u"normal"_s; break;
        case Rarity::Magic: out.rarity = u"magic"_s; break;
        case Rarity::Rare: out.rarity = u"rare"_s; break;
        case Rarity::Unique: out.rarity = u"unique"_s; break;
        }
    }
    out.itemLevel = item.itemLevel.value_or(0);
    out.quality = item.quality.value_or(0);
    out.stackSize = item.stack ? item.stack->count : 0;
    const std::pair<bool, QString> states[] = {
        {item.unidentified, u"unidentified"_s},
        {item.twiceCorrupted, u"twiceCorrupted"_s},
        {item.corrupted && !item.twiceCorrupted, u"corrupted"_s},
        {item.mirrored, u"mirrored"_s},
        {item.sanctified, u"sanctified"_s},
        {item.fractured, u"fractured"_s},
    };
    for (const auto &[set, key] : states) {
        if (set)
            out.states << key;
    }
    return out;
}

QList<ItemFilterRow> itemRows(const Item &item, const ItemFilters &filters, const ItemFilters &initial, bool bulk)
{
    QList<ItemFilterRow> rows;
    const auto state = [&](const QString &key, const QString &value, const QString &text = {}) {
        ItemFilterRow row;
        row.key = key;
        row.state = value;
        row.enabled = value != "any"_L1;
        row.text = text;
        rows << row;
    };
    if (bulk) {
        // The exchange knows no filter but this one.
        if (filters.stackSize)
            rows << ItemFilterRow{u"stackSize"_s, true, filters.stackSize->enabled, filters.stackSize->value, {}, {}};
        return rows;
    }
    if (filters.name.isEmpty() && item.baseKnown && !category::tradeCategory(filters.category).isEmpty())
        state(u"base"_s, filters.useCategory ? u"any"_s : u"yes"_s, filters.type);
    if (initial.rarity == "magic"_L1 || initial.rarity == "normal"_L1)
        state(u"rarity"_s, filters.rarity == initial.rarity ? u"yes"_s : u"any"_s, initial.rarity);
    for (const auto &[key, member] : numbers()) {
        const std::optional<NumberFilter> &filter = filters.*member;
        if (filter && key != "stackSize"_L1)
            rows << ItemFilterRow{key, true, filter->enabled, filter->value, {}, {}};
    }
    if (!filters.ultimatumHint.isEmpty())
        state(u"ultimatumHint"_s, filters.useUltimatumHint ? u"yes"_s : u"any"_s, filters.ultimatumHint);
    for (const auto &[key, member] : flags()) {
        const std::optional<bool> &flag = filters.*member;
        const bool relevant = initial.*member || (key == "corrupted"_L1 && item.corrupted);
        if (relevant)
            state(key, !flag ? u"any"_s : *flag ? u"yes"_s : u"no"_s);
    }
    return rows;
}

QList<StatRow> statRows(const Item &item, const QList<StatFilter> &filters, Part part)
{
    QList<StatRow> rows;
    for (qsizetype i = 0; i < filters.size(); ++i) {
        const StatFilter &filter = filters.at(i);
        const bool useful = filter.hidden == StatFilter::Hidden::No;
        if (useful != (part == Part::Useful) || (part == Part::LessUsefulInUse && !filter.enabled))
            continue;
        const bool own = !filter.added && filter.replaced.isEmpty();
        StatRow row;
        row.index = int(i);
        row.text = title(filter);
        row.changeable = filter.property == StatFilter::Property::None;
        row.added = filter.added;
        row.replaced = filter.replaced;
        row.tag = filter.property == StatFilter::Property::None ? tagKey(filter.tag) : QString();
        QStringList tiers;
        for (const int tier : filter.tiers)
            tiers << u"T%1"_s.arg(tier);
        row.tiers = tiers.join(u" · "_s);
        row.hidden = hiddenKey(filter.hidden);
        row.enabled = filter.enabled;
        row.atQuality = assumedQuality(filter, item);
        if (filter.roll) {
            const FilterRoll &roll = *filter.roll;
            row.hasRoll = true;
            row.min = limit(roll.min);
            row.max = limit(roll.max);
            if (own) {
                row.defaultMin = roll.defaults.min;
                row.defaultMax = roll.defaults.max;
            }
            row.step = own || roll.precision == FilterRoll::Precision::Whole ? stepOf(roll) : 0.1;
            if (roll.bounds)
                row.bounds = u"%1–%2"_s.arg(numberText(roll.bounds->min), numberText(roll.bounds->max));
        }
        if (filter.property == StatFilter::Property::ElementalDps) {
            for (const auto &element : filter.elements)
                row.choices << elementKey(element.first);
            row.choice = elementKey(filter.element);
        } else if (filter.property == StatFilter::Property::EmptyModifier) {
            const auto free = freeAffixes(item);
            if (free && free->prefixes > 0 && free->suffixes > 0)
                row.choices = {u"any"_s, u"prefix"_s, u"suffix"_s};
            else
                row.choices = {affixKey(filter.affix)};
            row.choice = affixKey(filter.affix);
        }
        rows << row;
    }
    return rows;
}

void toggle(ItemFilters &filters, const ItemFilters &initial, const QString &key)
{
    for (const auto &[name, member] : numbers()) {
        if (name == key && filters.*member)
            (filters.*member)->enabled = !(filters.*member)->enabled;
    }
    for (const auto &[name, member] : flags()) {
        if (name != key)
            continue;
        std::optional<bool> &flag = filters.*member;
        if (!flag)
            flag = true;
        else if (*flag)
            flag = false;
        else
            flag.reset();
    }
    if (key == "base"_L1)
        filters.useCategory = !filters.useCategory;
    else if (key == "rarity"_L1)
        filters.rarity = filters.rarity == initial.rarity ? u"nonunique"_s : initial.rarity;
    else if (key == "ultimatumHint"_L1)
        filters.useUltimatumHint = !filters.useUltimatumHint;
}

void setValue(ItemFilters &filters, const QString &key, double value)
{
    for (const auto &[name, member] : numbers()) {
        if (name != key || !(filters.*member))
            continue;
        NumberFilter &filter = *(filters.*member);
        filter.value = std::max(0., value);
        if (filter.max && *filter.max < filter.value)
            filter.max.reset();
        filter.enabled = true;
    }
}

void choose(StatFilter &filter, const Item &item, const QString &choice)
{
    if (filter.property == StatFilter::Property::ElementalDps) {
        for (const auto &[element, roll] : std::as_const(filter.elements)) {
            if (elementKey(element) != choice)
                continue;
            filter.element = element;
            filter.roll = roll;
            filter.enabled = true;
            return;
        }
        return;
    }
    const auto free = freeAffixes(item);
    if (filter.property != StatFilter::Property::EmptyModifier || !free || !filter.roll)
        return;
    const std::pair<StatFilter::Affix, int> kinds[] = {
        {StatFilter::Affix::Any, free->prefixes + free->suffixes},
        {StatFilter::Affix::Prefix, free->prefixes},
        {StatFilter::Affix::Suffix, free->suffixes},
    };
    for (const auto &[affix, count] : kinds) {
        if (affixKey(affix) != choice || count <= 0)
            continue;
        const double value = count;
        filter.affix = affix;
        filter.roll->value = value;
        filter.roll->min = value;
        filter.roll->max.reset();
        filter.roll->defaults = {value, value};
        filter.enabled = true;
    }
}

} // namespace ec::filteredits
