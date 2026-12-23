#include "core/pricing/itemfilters.h"

#include "core/item/category.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

NumberFilter number(double value, bool enabled)
{
    NumberFilter filter;
    filter.value = value;
    filter.enabled = enabled;
    return filter;
}

/// Trial keys: the lowest area level for 1, 2, 3 … points.
QList<int> trialLevels(const QString &itemRef)
{
    if (itemRef == "Inscribed Ultimatum"_L1)
        return {1, 60, 75};
    if (itemRef == "Djinn Barya"_L1)
        return {1, 45, 60, 75};
    return {};
}

void addQuality(ItemFilters &filters, const Item &item)
{
    const int quality = item.quality.value_or(0);
    const QString &category = item.category;
    if (category == "Flask"_L1) {
        if (quality >= 20)
            filters.quality = number(quality, quality > 20);
    } else if (quality > 20 && (category::isWeapon(category) || category::isArmour(category) || category == "Charm"_L1)) {
        // Up to 20 anyone can add. On rares it rarely decides the price.
        filters.quality = number(quality, item.rarity != Rarity::Rare);
    } else if (quality > 0 && category == "Charm"_L1) {
        filters.quality = number(quality, quality >= 10);
    }
}

void addStates(ItemFilters &filters, const Item &item, bool exact)
{
    if (!item.rarity)
        return;
    // Someone who looks for a corrupted item would as well take a clean one, but
    // not the other way round. Corrupted magic jewels are a trade of their own.
    const bool magicJewel = item.rarity == Rarity::Magic && item.category == "Jewel"_L1;
    if (item.category != "Map"_L1 && !item.sanctified) {
        if (!item.corrupted || magicJewel)
            filters.corrupted = item.corrupted;
        if (item.corrupted && !item.twiceCorrupted)
            filters.twiceCorrupted = false;
    }
    if (!item.isUnique()) {
        if (!item.mirrored)
            filters.mirrored = false;
        if (!item.sanctified && (!item.corrupted || magicJewel))
            filters.sanctified = false;
    }
    if (exact && !item.fractured)
        filters.fractured = false;
}

QString rarityFilter(const Item &item, bool exact)
{
    switch (*item.rarity) {
    case Rarity::Unique: return u"unique"_s;
    case Rarity::Normal: return exact ? u"normal"_s : u"nonunique"_s;
    case Rarity::Magic: return item.category == "Jewel"_L1 ? u"magic"_s : u"nonunique"_s;
    case Rarity::Rare: return u"nonunique"_s;
    }
    Q_UNREACHABLE_RETURN({});
}

ItemFilters gemFilters(const Item &item)
{
    ItemFilters filters;
    filters.type = item.base->ref;
    filters.discriminator = item.base->tradeDisc;
    if (!item.corrupted)
        filters.corrupted = false;
    else if (!item.twiceCorrupted)
        filters.twiceCorrupted = false;
    if (item.gemLevel)
        filters.gemLevel = number(*item.gemLevel, *item.gemLevel >= 19);
    if (item.gemSockets)
        filters.gemSockets = number(*item.gemSockets, *item.gemSockets >= 3);
    if (item.quality)
        filters.quality = number(*item.quality, *item.quality >= 16);
    return filters;
}

} // namespace

int ascendancyPoints(const QString &itemRef, int areaLevel)
{
    const QList<int> levels = trialLevels(itemRef);
    const auto reached = std::ranges::count_if(levels, [=](int level) { return level <= areaLevel; });
    return levels.isEmpty() ? 0 : std::max(1, int(reached));
}

int areaLevelForPoints(const QString &itemRef, int points)
{
    const QList<int> levels = trialLevels(itemRef);
    return levels.isEmpty() ? 0 : levels.at(std::clamp<qsizetype>(points, 1, levels.size()) - 1);
}

ItemFilters makeItemFilters(const Item &item, bool exact)
{
    if (category::isGem(item.category) && item.base->tradeTag.isEmpty())
        return gemFilters(item);

    ItemFilters filters;
    filters.category = item.category;
    const bool knownUnique = item.isUnique() && !item.base->uniqueBase.isEmpty();
    filters.type = knownUnique ? item.base->uniqueBase : item.base->ref;
    if (knownUnique)
        filters.name = item.base->ref;
    filters.discriminator = item.base->tradeDisc;

    if (item.stack || !item.base->tradeTag.isEmpty()) {
        const int count = item.stack ? item.stack->count : 1;
        // Off, as the price of one is the same whatever the stack.
        filters.stackSize = number(count, false);
    }
    if (item.areaLevel) {
        filters.areaLevel = number(*item.areaLevel, true);
        // A trial key of a lower level gives the same points for less trouble,
        // so here the item's own level is the upper limit.
        if (const int points = ascendancyPoints(item.base->ref, *item.areaLevel)) {
            filters.areaLevel->value = areaLevelForPoints(item.base->ref, points);
            filters.areaLevel->max = *item.areaLevel;
        }
    }
    filters.ultimatumHint = item.ultimatumHint;
    if (!item.rarity)
        return filters;

    filters.rarity = rarityFilter(item, exact);
    // The site refuses a base it does not know. The category is the next best.
    const bool mustUseCategory = !item.baseKnown && !item.isUnique();
    filters.useCategory = !knownUnique && !category::tradeCategory(item.category).isEmpty()
        && (mustUseCategory
            || (!exact && !item.isUnique() && item.category != "Charm"_L1 && item.category != "Relic"_L1));

    if (item.waystone || item.base->mapTier > 0)
        filters.mapTier = number(item.base->mapTier, true);
    addQuality(filters, item);
    addStates(filters, item, exact);

    if (item.sockets) {
        const Item::Sockets &sockets = *item.sockets;
        const int available = item.isModifiable() ? std::max(sockets.current, sockets.usual) : sockets.current;
        if (available > 0)
            filters.augmentSockets = number(available, sockets.current > sockets.usual || item.corrupted);
    }
    if (item.rarity == Rarity::Rare && !exact && item.requirements && item.requirements->level > 0
        && item.requirements->level <= 75 && item.itemLevel.value_or(100) <= 75)
        filters.requiredLevel = number(item.requirements->level, false);

    const int maxLevel = category::maxUsefulItemLevel(item.category);
    if (item.itemLevel && maxLevel > 0 && !item.isUnique() && !item.areaLevel) {
        const bool matters = item.category != "Flask"_L1 && item.category != "Charm"_L1;
        filters.itemLevel = number(std::min(*item.itemLevel, maxLevel), exact && matters);
    }

    if (item.unidentifiedTier)
        filters.unidentifiedTier = number(*item.unidentifiedTier, *item.unidentifiedTier >= 5);
    else if (item.unidentified && item.isUnique())
        filters.identified = false;

    if (item.veiled) {
        const auto unrevealed = std::ranges::count(item.modifiers, ModifierType::Veiled, &Modifier::type);
        filters.unrevealedModifiers = number(double(unrevealed), item.isUnique());
        if (filters.itemLevel)
            filters.itemLevel->enabled = true;
    }
    return filters;
}

} // namespace ec
