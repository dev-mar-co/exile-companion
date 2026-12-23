#include "core/pricing/tradequery.h"

#include "core/item/category.h"

#include <QJsonArray>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

using Property = StatFilter::Property;
using Element = StatFilter::Element;

QJsonObject range(std::optional<double> min, std::optional<double> max = std::nullopt)
{
    QJsonObject json;
    if (min)
        json.insert("min"_L1, *min);
    if (max)
        json.insert("max"_L1, *max);
    return json;
}

QJsonObject range(const std::optional<FilterRoll> &roll)
{
    if (!roll)
        return {};
    if (!roll->inverted)
        return range(roll->min, roll->max);
    const auto negative = [](std::optional<double> value) {
        return value ? std::optional(-*value) : std::nullopt;
    };
    return range(negative(roll->max), negative(roll->min));
}

/// `query.filters`, where each filter sits in a group of its own kind.
class FilterGroups {
public:
    void set(const QString &group, const QString &name, const QJsonObject &value)
    {
        if (!value.isEmpty())
            m_groups[group].insert(name, value);
    }
    void option(const QString &group, const QString &name, const QString &value)
    {
        if (!value.isEmpty())
            set(group, name, {{"option"_L1, value}});
    }
    /// The site wants truth values as text.
    void option(const QString &group, const QString &name, std::optional<bool> value)
    {
        if (value)
            option(group, name, *value ? u"true"_s : u"false"_s);
    }
    void min(const QString &group, const QString &name, const std::optional<NumberFilter> &filter)
    {
        if (filter && filter->enabled)
            set(group, name, range(filter->value, filter->max));
    }
    [[nodiscard]] QJsonObject toJson() const
    {
        QJsonObject json;
        for (auto it = m_groups.cbegin(); it != m_groups.cend(); ++it)
            json.insert(it.key(), QJsonObject{{"filters"_L1, it.value()}});
        return json;
    }

private:
    QHash<QString, QJsonObject> m_groups;
};

const QString typeFilters = u"type_filters"_s;
const QString equipmentFilters = u"equipment_filters"_s;
const QString mapFilters = u"map_filters"_s;
const QString miscFilters = u"misc_filters"_s;
const QString tradeFilters = u"trade_filters"_s;

void addItemFilters(FilterGroups &groups, const ItemFilters &item)
{
    if (item.useCategory)
        groups.option(typeFilters, u"category"_s, category::tradeCategory(item.category));
    groups.option(typeFilters, u"rarity"_s, item.rarity);
    groups.min(typeFilters, u"ilvl"_s, item.itemLevel);
    groups.min(typeFilters, u"quality"_s, item.quality);
    if (item.requiredLevel && item.requiredLevel->enabled)
        groups.set(u"req_filters"_s, u"lvl"_s, range(std::nullopt, item.requiredLevel->value));
    groups.min(equipmentFilters, u"rune_sockets"_s, item.augmentSockets);
    if (item.mapTier && item.mapTier->enabled)
        groups.set(mapFilters, u"map_tier"_s, range(item.mapTier->value, item.mapTier->value));
    if (item.useUltimatumHint)
        groups.option(mapFilters, u"ultimatum_hint"_s, item.ultimatumHint);
    groups.min(miscFilters, u"gem_level"_s, item.gemLevel);
    groups.min(miscFilters, u"gem_sockets"_s, item.gemSockets);
    groups.min(miscFilters, u"area_level"_s, item.areaLevel);
    groups.min(miscFilters, u"unidentified_tier"_s, item.unidentifiedTier);
    groups.option(miscFilters, u"identified"_s, item.identified);
    groups.option(miscFilters, u"corrupted"_s, item.corrupted);
    groups.option(miscFilters, u"twice_corrupted"_s, item.twiceCorrupted);
    groups.option(miscFilters, u"mirrored"_s, item.mirrored);
    groups.option(miscFilters, u"sanctified"_s, item.sanctified);
    groups.option(miscFilters, u"fractured_item"_s, item.fractured);
    if (item.unrevealedModifiers && item.unrevealedModifiers->enabled)
        groups.option(miscFilters, u"veiled"_s, true);
}

/// Group and name of the filters for values of the item.
std::pair<QString, QString> propertyPath(Property property)
{
    switch (property) {
    case Property::Armour: return {equipmentFilters, u"ar"_s};
    case Property::Evasion: return {equipmentFilters, u"ev"_s};
    case Property::EnergyShield: return {equipmentFilters, u"es"_s};
    case Property::RunicWard: return {equipmentFilters, u"ward"_s};
    case Property::Block: return {equipmentFilters, u"block"_s};
    case Property::TotalDps: return {equipmentFilters, u"dps"_s};
    case Property::PhysicalDps: return {equipmentFilters, u"pdps"_s};
    case Property::ElementalDps: return {equipmentFilters, u"edps"_s};
    case Property::CritChance: return {equipmentFilters, u"crit"_s};
    case Property::AttacksPerSecond: return {equipmentFilters, u"aps"_s};
    case Property::ReloadTime: return {equipmentFilters, u"reload_time"_s};
    case Property::Spirit: return {equipmentFilters, u"spirit"_s};
    case Property::MapRevives: return {mapFilters, u"map_revives"_s};
    case Property::MapPackSize: return {mapFilters, u"map_packsize"_s};
    // The game renamed these two, the site kept its names.
    case Property::MapMagicMonsters:
    case Property::MapEffectiveness: return {mapFilters, u"map_magic_monsters"_s};
    case Property::MapRareMonsters:
    case Property::MapMonsterRarity: return {mapFilters, u"map_rare_monsters"_s};
    case Property::MapDropChance: return {mapFilters, u"map_bonus"_s};
    case Property::MapItemRarity: return {mapFilters, u"map_iir"_s};
    case Property::None:
    case Property::EmptyModifier:
    case Property::MagicRarity: break;
    }
    return {};
}

QJsonObject statJson(QString id, const StatFilter &filter)
{
    if (filter.option)
        id += u'|' + QString::number(*filter.option, 'f', 0);
    return {{"id"_L1, id}, {"value"_L1, range(filter.roll)}, {"disabled"_L1, !filter.enabled}};
}

/// Between `min` and `max` of `filters` have to match.
QJsonObject someOf(const QJsonArray &filters, bool disabled, std::optional<double> max = std::nullopt)
{
    return {{"type"_L1, u"count"_s},
            {"value"_L1, range(1, max)},
            {"disabled"_L1, disabled},
            {"filters"_L1, filters}};
}

/// The site can only ask for elemental damage as a whole. Damage of one element
/// is found by excluding weapons that add another.
QJsonObject withoutOtherElements(Element wanted, const GameData &data)
{
    QJsonArray excluded;
    const std::pair<Element, QString> sources[] = {
        {Element::Fire, u"Adds # to # Fire Damage"_s},
        {Element::Cold, u"Adds # to # Cold Damage"_s},
        {Element::Lightning, u"Adds # to # Lightning Damage"_s},
    };
    for (const auto &[element, ref] : sources) {
        const StatGroup *group = element == wanted ? nullptr : data.findStatByRef(ref);
        if (!group)
            continue;
        for (const StatPtr &stat : group->stats) {
            if (stat->ref != ref)
                continue;
            QStringList types = stat->tradeIds.keys();
            types.sort(); // Equal searches must look alike to the cache.
            for (const QString &type : std::as_const(types)) {
                for (const QString &id : stat->tradeIds.value(type))
                    excluded << QJsonObject{{"id"_L1, id}};
            }
        }
    }
    return {{"type"_L1, u"not"_s}, {"filters"_L1, excluded}};
}

QString emptyModifierId(StatFilter::Affix affix)
{
    switch (affix) {
    case StatFilter::Affix::Prefix: return u"pseudo.pseudo_number_of_empty_prefix_mods"_s;
    case StatFilter::Affix::Suffix: return u"pseudo.pseudo_number_of_empty_suffix_mods"_s;
    case StatFilter::Affix::Any: break;
    }
    return u"pseudo.pseudo_number_of_empty_affix_mods"_s;
}

} // namespace

QJsonObject makeSearchQuery(const Preset &preset, const ListingOptions &options, const GameData &data)
{
    FilterGroups groups;
    groups.option(tradeFilters, u"price"_s, options.currency);
    groups.option(tradeFilters, u"indexed"_s, options.listed);
    if (options.collapse)
        groups.option(tradeFilters, u"collapse"_s, true);
    addItemFilters(groups, preset.item);

    QJsonArray all;        // Every one of these has to match.
    QJsonArray moreGroups; // And every one of these groups.
    for (const StatFilter &filter : preset.stats) {
        switch (filter.property) {
        case Property::None: {
            if (filter.tradeIds.size() == 1) {
                all << statJson(filter.tradeIds.first(), filter);
            } else if (!filter.tradeIds.isEmpty()) {
                QJsonArray alternatives;
                for (const QString &id : filter.tradeIds)
                    alternatives << statJson(id, filter);
                moreGroups << someOf(alternatives, !filter.enabled);
            }
            break;
        }
        case Property::EmptyModifier:
            moreGroups << someOf({statJson(emptyModifierId(filter.affix), filter)}, !filter.enabled, 1);
            break;
        case Property::MagicRarity:
            if (filter.enabled)
                groups.option(typeFilters, u"rarity"_s, u"magic"_s);
            break;
        default: {
            if (!filter.enabled)
                break;
            const auto [group, name] = propertyPath(filter.property);
            groups.set(group, name, range(filter.roll));
            if (filter.property == Property::ElementalDps && filter.element != Element::Any)
                moreGroups << withoutOtherElements(filter.element, data);
            break;
        }
        }
    }
    if (const auto &unrevealed = preset.item.unrevealedModifiers; unrevealed && unrevealed->enabled) {
        all << QJsonObject{{"id"_L1, u"pseudo.pseudo_number_of_unrevealed_mods"_s},
                           {"value"_L1, range(unrevealed->value)},
                           {"disabled"_L1, false}};
    }

    QJsonArray stats{QJsonObject{{"type"_L1, u"and"_s}, {"filters"_L1, all}}};
    for (const QJsonValueConstRef group : std::as_const(moreGroups))
        stats << group;

    QJsonObject query{{"status"_L1, QJsonObject{{"option"_L1, options.status}}},
                      {"stats"_L1, stats},
                      {"filters"_L1, groups.toJson()}};
    const auto named = [&](const QString &name) -> QJsonValue {
        if (preset.item.discriminator.isEmpty())
            return name;
        return QJsonObject{{"discriminator"_L1, preset.item.discriminator}, {"option"_L1, name}};
    };
    if (!preset.item.name.isEmpty())
        query.insert("name"_L1, named(preset.item.name));
    if (!preset.item.useCategory && !preset.item.type.isEmpty())
        query.insert("type"_L1, named(preset.item.type));
    return {{"query"_L1, query}, {"sort"_L1, QJsonObject{{"price"_L1, u"asc"_s}}}};
}

QJsonObject makeExchangeQuery(const QString &wantedTag, const QStringList &have, const QString &status,
                              std::optional<int> minimum)
{
    QJsonObject query{{"have"_L1, QJsonArray::fromStringList(have)},
                      {"want"_L1, QJsonArray{wantedTag}},
                      {"status"_L1, QJsonObject{{"option"_L1, status}}}};
    if (minimum)
        query.insert("minimum"_L1, *minimum);
    return {{"engine"_L1, u"new"_s},
            {"query"_L1, query},
            {"sort"_L1, QJsonObject{{"have"_L1, u"asc"_s}}}};
}

} // namespace ec
