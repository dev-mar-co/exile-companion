#include "core/pricing/presets.h"

#include "core/item/category.h"
#include "core/pricing/itemfilters.h"
#include "core/pricing/properties.h"
#include "core/pricing/pseudostats.h"
#include "core/pricing/statfilters.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

using Tag = StatFilter::Tag;
using Hidden = StatFilter::Hidden;

bool isTablet(const Item &item) { return item.category == "TowerAugment"_L1; }

int affixesOfEachKind(const Item &item, Rarity rarity)
{
    const bool small = item.category == "Jewel"_L1 || item.category == "Relic"_L1 || isTablet(item);
    return rarity == Rarity::Magic ? 1 : small ? 2 : 3;
}

/// Flasks, charms and relics stay magic at best.
bool canBeRare(const Item &item)
{
    return category::isWeapon(item.category) || category::isArmour(item.category)
        || category::isShield(item.category) || category::isAccessory(item.category)
        || item.category == "Quiver"_L1 || item.category == "Jewel"_L1 || item.category == "Map"_L1
        || isTablet(item);
}

/// All slots for modifiers, taken or not, if the item had this rarity.
FreeAffixes affixSlots(const Item &item, Rarity rarity)
{
    const int each = affixesOfEachKind(item, rarity);
    FreeAffixes slots{each, each};
    for (const StatTotal &total : item.stats) {
        const auto roll = total.total();
        if (roll && total.stat->ref == "# Prefix Modifier allowed"_L1)
            slots.prefixes += int(roll->value);
        else if (roll && total.stat->ref == "# Suffix Modifier allowed"_L1)
            slots.suffixes += int(roll->value);
    }
    return slots;
}

int explicitCount(const Item &item)
{
    return int(std::ranges::count_if(item.modifiers, [](const Modifier &m) { return isExplicitLike(m.type); }));
}

void enableVisible(QList<StatFilter> &filters)
{
    for (StatFilter &filter : filters)
        filter.enabled = filter.enabled || filter.hidden == Hidden::No;
}

std::optional<StatFilter> emptyModifierFilter(const Item &item)
{
    const auto free = freeAffixes(item);
    if (!free)
        return std::nullopt;
    StatFilter filter;
    filter.property = StatFilter::Property::EmptyModifier;
    filter.ref = filter.text = u"# Empty Modifier"_s;
    filter.tag = Tag::Pseudo;
    filter.affix = free->suffixes == 0 ? StatFilter::Affix::Prefix
        : free->prefixes == 0          ? StatFilter::Affix::Suffix
                                       : StatFilter::Affix::Any;
    FilterRoll roll;
    roll.value = free->prefixes + free->suffixes;
    roll.min = roll.value;
    roll.defaults = {roll.value, roll.value};
    filter.roll = roll;
    return filter;
}

/// For items that are worth what their base and their best modifiers are.
QList<StatFilter> exactFilters(const Item &item, const GameData &data, const FilterOptions &options)
{
    const double tolerance = isTablet(item) ? 0 : std::min(2., options.tolerance);
    QList<StatFilter> filters;
    if (item.unidentified && item.isUnique()) {
        for (const StatTotal &total : item.stats) {
            if (total.type != ModifierType::Implicit)
                continue;
            filters << makeStatFilter(total, item, tolerance);
            filters.last().enabled = true;
        }
        return filters;
    }

    // On a nearly finished rare, the explicit modifiers are no longer about the
    // base. Looking for all of them at once would find nothing.
    const bool keepExplicit = item.category != "Map"_L1
        && (item.rarity == Rarity::Magic
            || (item.rarity == Rarity::Rare
                && (explicitCount(item) < 5 || isTablet(item) || item.category == "Jewel"_L1)));
    QList<StatTotal> stats;
    for (const StatTotal &total : item.stats) {
        switch (total.type) {
        case ModifierType::Explicit:
            if (keepExplicit)
                stats << total;
            break;
        case ModifierType::Implicit:
            if (!item.fractured)
                stats << total;
            break;
        case ModifierType::Fractured:
        case ModifierType::Desecrated:
        case ModifierType::Crafted:
            stats << ownSources(total, item);
            break;
        case ModifierType::Augment: // The buyer can replace those.
        case ModifierType::Veiled:
            break;
        default:
            stats << total;
        }
    }
    if (isTablet(item))
        addPseudoFilters(filters, stats, item, data, tolerance);
    for (const StatTotal &total : std::as_const(stats))
        filters << makeStatFilter(total, item, tolerance);

    for (StatFilter &filter : filters) {
        filter.hidden = Hidden::No;
        if ((item.fractured && filter.tag == Tag::Explicit) || (isTablet(item) && filter.tag == Tag::Implicit))
            continue;
        filter.enabled = filter.tag != Tag::Explicit || isTablet(item)
            || std::ranges::any_of(filter.tiers, [](int tier) { return tier <= 2; });
        if (filter.ref == "# uses remaining"_L1 && filter.roll) {
            filter.roll->min = filter.roll->value;
            filter.roll->defaults = {filter.roll->value, filter.roll->value};
        }
    }
    if (auto empty = emptyModifierFilter(item)) {
        empty->enabled = true;
        filters << *empty;
    }
    if (item.category == "Charm"_L1 || item.category == "Relic"_L1)
        enableVisible(filters);
    return filters;
}

/// Adjusts the filters for which the kind of item makes a difference.
void refine(QList<StatFilter> &filters, const Item &item)
{
    for (StatFilter &filter : filters) {
        switch (filter.tag) {
        case Tag::Augment:
            // Anyone can socket these, except where the sockets are the point.
            if (item.isUnique() && item.base->ref != "Morior Invictus"_L1
                && item.base->ref != "Darkness Enthroned"_L1) {
                filter.enabled = false;
                filter.hidden = Hidden::ConstantRoll;
            }
            break;
        case Tag::Skill:
            if (filter.roll) {
                filter.enabled = filter.roll->value >= 19;
                if (!filter.enabled)
                    filter.hidden = Hidden::LowSkillLevel;
            }
            break;
        case Tag::Enchant:
            // An anointment, which a buyer can replace as well.
            if (filter.ref == "Allocates #"_L1 && item.isModifiable())
                filter.enabled = false;
            break;
        default:
            break;
        }
        if (item.category == "Map"_L1 && filter.tag != Tag::Property && filter.tag != Tag::Desecrated) {
            filter.enabled = false;
            filter.hidden = Hidden::Waystone;
        }
    }
    if (item.rarity == Rarity::Magic && item.isModifiable()
        && item.itemLevel.value_or(100) < category::maxUsefulItemLevel(item.category) - 3) {
        StatFilter filter;
        filter.property = StatFilter::Property::MagicRarity;
        filter.ref = filter.text = u"Rarity: Magic"_s;
        filter.tag = Tag::Pseudo;
        filter.hidden = Hidden::LowItemLevel;
        filters << filter;
    }
    // With so few filters there is nothing to choose from.
    if (item.isUnique() && std::ranges::count(filters, Hidden::No, &StatFilter::hidden) <= 3)
        enableVisible(filters);
}

/// For items that are worth what they do.
QList<StatFilter> pseudoFilters(const Item &item, const GameData &data, const FilterOptions &options)
{
    QList<StatFilter> filters;
    const auto isSpecial = [](ModifierType type) {
        return type == ModifierType::Fractured || type == ModifierType::Desecrated || type == ModifierType::Crafted;
    };
    QList<StatTotal> stats = item.stats;
    for (StatTotal &total : stats) {
        // The site counts these as explicit modifiers too.
        if (isSpecial(total.type) && total.stat->tradeIds.contains(tradeName(ModifierType::Explicit)))
            total.type = ModifierType::Explicit;
    }
    addPropertyFilters(filters, stats, item, options.tolerance);
    // Totals of a unique with sockets would include what others put into theirs.
    if (!item.isUnique() || category::usualSockets(item.category, item.base->ref) == 0)
        addPseudoFilters(filters, stats, item, data, options.tolerance);

    if (item.isModifiable()) {
        // Offers the special modifiers on their own as well, for crafting.
        stats.removeIf([&](const StatTotal &total) { return isSpecial(total.type); });
        for (const StatTotal &total : item.stats) {
            if (isSpecial(total.type))
                stats << ownSources(total, item);
        }
    }
    for (const StatTotal &total : std::as_const(stats)) {
        if (total.type == ModifierType::Veiled)
            continue;
        StatFilter filter = makeStatFilter(total, item, options.tolerance);
        if (isSpecial(total.type) && total.stat->tradeIds.contains(tradeName(ModifierType::Explicit))) {
            filter.enabled = false;
            filter.hidden = Hidden::Crafting;
        }
        filters << filter;
    }
    if (item.veiled) {
        for (StatFilter &filter : filters)
            filter.enabled = false;
    }
    if (auto empty = emptyModifierFilter(item)) {
        empty->hidden = Hidden::EmptyModifier;
        filters << *empty;
    }
    refine(filters, item);
    return filters;
}

bool isFinished(const Item &item)
{
    return item.isUnique() || !item.isModifiable() || (item.quality == 20 && item.qualityType.isEmpty())
        || std::ranges::any_of(item.modifiers, [](const Modifier &m) { return m.type == ModifierType::Crafted; });
}

bool isWorthCrafting(const Item &item)
{
    const int maxLevel = category::maxUsefulItemLevel(item.category);
    return item.fractured || (item.category == "Jewel"_L1 && item.rarity == Rarity::Magic)
        || item.itemLevel.value_or(0) >= std::max(1, maxLevel - 15)
        || (item.sockets && item.sockets->current > item.sockets->usual) || item.quality.value_or(0) > 20;
}

bool hasOnlyExactPreset(const Item &item)
{
    if (!item.rarity || item.unidentified || item.rarity == Rarity::Normal)
        return true;
    if (item.isUnique())
        return false;
    return item.category.isEmpty() || item.category == "Flask"_L1 || item.category == "Relic"_L1
        || isTablet(item) || item.trialCount;
}

} // namespace

std::optional<FreeAffixes> freeAffixes(const Item &item)
{
    if (!item.isModifiable() || item.category == "Map"_L1
        || (item.rarity != Rarity::Rare && item.rarity != Rarity::Magic))
        return std::nullopt;
    const FreeAffixes slots = affixSlots(item, *item.rarity);
    int prefixes = 0;
    int suffixes = 0;
    for (const Modifier &modifier : item.modifiers) {
        if (!isExplicitLike(modifier.type))
            continue;
        prefixes += modifier.generation == Modifier::Generation::Prefix;
        suffixes += modifier.generation == Modifier::Generation::Suffix;
    }
    // Without any, the game did not say which modifiers are which.
    if (prefixes + suffixes == 0)
        return std::nullopt;
    const FreeAffixes free{std::max(0, slots.prefixes - prefixes), std::max(0, slots.suffixes - suffixes)};
    return free.prefixes + free.suffixes > 0 ? std::optional(free) : std::nullopt;
}

int freeModifiers(const Item &item)
{
    if (!item.isModifiable() || item.unidentified || !item.rarity || item.isUnique())
        return 0;
    const bool rare = canBeRare(item);
    if (!rare && item.category != "Flask"_L1 && item.category != "Charm"_L1 && item.category != "Relic"_L1)
        return 0;
    const FreeAffixes slots = affixSlots(item, rare ? Rarity::Rare : Rarity::Magic);
    return std::max(0, slots.prefixes + slots.suffixes - explicitCount(item));
}

QList<Preset> makePresets(const Item &item, const GameData &data, const FilterOptions &options)
{
    const auto exact = [&](Preset::Kind kind) {
        return Preset{kind, makeItemFilters(item, true), exactFilters(item, data, options)};
    };
    QList<Preset> presets;
    if (hasOnlyExactPreset(item)) {
        presets << exact(Preset::Kind::Exact);
    } else {
        presets << Preset{Preset::Kind::Pseudo, makeItemFilters(item, false), pseudoFilters(item, data, options)};
        if (!isFinished(item) && isWorthCrafting(item))
            presets << exact(Preset::Kind::BaseItem);
    }
    if (options.enableAll) {
        for (Preset &preset : presets)
            enableVisible(preset.stats);
    }
    return presets;
}

TradeApi tradeApi(const Item &item, const Preset &preset)
{
    const bool anyStat = std::ranges::any_of(preset.stats, &StatFilter::enabled);
    return anyStat || item.base->tradeTag.isEmpty() ? TradeApi::Search : TradeApi::Exchange;
}

bool isReadyToSearch(const Item &item)
{
    return item.isUnique() || item.unidentified || item.veiled || item.category == "Charm"_L1
        || item.category == "Relic"_L1 || category::tradeCategory(item.category).isEmpty();
}

} // namespace ec
