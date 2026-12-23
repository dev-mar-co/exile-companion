#include "core/pricing/properties.h"

#include "core/item/category.h"
#include "core/pricing/statfilters.h"

using namespace Qt::StringLiterals;

namespace ec {
namespace {

using Precision = FilterRoll::Precision;
using Property = StatFilter::Property;
using Element = StatFilter::Element;

const PropertyStats &armourStats()
{
    static const PropertyStats stats{
        {u"# to Armour"_s},
        {u"#% increased Armour"_s, u"#% increased Armour and Energy Shield"_s,
         u"#% increased Armour and Evasion"_s, u"#% increased Armour, Evasion and Energy Shield"_s}};
    return stats;
}
const PropertyStats &evasionStats()
{
    static const PropertyStats stats{
        {u"# to Evasion Rating"_s},
        {u"#% increased Evasion Rating"_s, u"#% increased Armour and Evasion"_s,
         u"#% increased Evasion and Energy Shield"_s, u"#% increased Armour, Evasion and Energy Shield"_s}};
    return stats;
}
const PropertyStats &energyShieldStats()
{
    static const PropertyStats stats{
        {u"# to maximum Energy Shield"_s},
        {u"#% increased Energy Shield"_s, u"#% increased Armour and Energy Shield"_s,
         u"#% increased Evasion and Energy Shield"_s, u"#% increased Armour, Evasion and Energy Shield"_s}};
    return stats;
}
const PropertyStats &runicWardStats()
{
    static const PropertyStats stats{{u"# to maximum Runic Ward"_s}, {u"#% increased Runic Ward"_s}};
    return stats;
}
const PropertyStats &physicalStats()
{
    static const PropertyStats stats{{u"Adds # to # Physical Damage"_s}, {u"#% increased Physical Damage"_s}};
    return stats;
}
const PropertyStats blockStats{{}, {u"#% increased Block chance"_s}};
const PropertyStats speedStats{{}, {u"#% increased Attack Speed"_s}};
const PropertyStats spiritStats{{}, {u"#% increased Spirit"_s}};
const PropertyStats critStats{{u"#% to Critical Hit Chance"_s}, {u"#% increased Critical Hit Chance"_s}};
const PropertyStats fireStats{{u"Adds # to # Fire Damage"_s}, {}};
const PropertyStats coldStats{{u"Adds # to # Cold Damage"_s}, {}};
const PropertyStats lightningStats{{u"Adds # to # Lightning Damage"_s}, {}};

struct Contribution {
    StatRoll flat;
    StatRoll increased;
};

void add(StatRoll &sum, const StatRoll &roll)
{
    sum.value += roll.value;
    sum.min += roll.min;
    sum.max += roll.max;
}

Contribution contribution(const PropertyStats &stats, const Item &item)
{
    Contribution out;
    for (const StatTotal &total : item.stats) {
        const auto roll = total.total();
        if (!roll)
            continue;
        if (stats.flat.contains(total.stat->ref))
            add(out.flat, *roll);
        else if (stats.increased.contains(total.stat->ref))
            add(out.increased, *roll);
    }
    return out;
}

/// What the value could have been with other rolls. Reload time is divided by
/// what increases the attack speed, all else is multiplied.
StatRoll withBounds(double total, const PropertyStats &stats, const Item &item, bool divided = false)
{
    const auto [flat, increased] = contribution(stats, item);
    const auto factor = [&](double percent) {
        const double f = 1 + percent / 100;
        return divided ? 1 / f : f;
    };
    const double base = total / factor(increased.value) - flat.value;
    StatRoll roll;
    roll.value = total;
    roll.min = (base + flat.min) * factor(increased.min);
    roll.max = (base + flat.max) * factor(increased.max);
    if (roll.min > roll.max)
        std::swap(roll.min, roll.max);
    return roll;
}

StatRoll product(const StatRoll &a, const StatRoll &b)
{
    StatRoll roll;
    roll.value = a.value * b.value;
    roll.min = a.min * b.min;
    roll.max = a.max * b.max;
    return roll;
}

void removeStats(QList<StatTotal> &stats, std::initializer_list<const PropertyStats *> used)
{
    stats.removeIf([&](const StatTotal &total) {
        return std::ranges::any_of(used, [&](const PropertyStats *property) {
            return property->flat.contains(total.stat->ref) || property->increased.contains(total.stat->ref);
        });
    });
}

class Builder {
public:
    Builder(QList<StatFilter> &filters, const Item &item, double tolerance)
        : m_filters(filters), m_item(item), m_tolerance(tolerance) {}

    StatFilter &add(Property property, const QString &text, const StatRoll &roll, bool enabled,
                    Precision precision = Precision::Whole)
    {
        StatFilter filter = makePropertyFilter(property, text, roll, m_item, m_tolerance, precision);
        filter.enabled = enabled;
        m_filters << filter;
        return m_filters.last();
    }

private:
    QList<StatFilter> &m_filters;
    const Item &m_item;
    const double m_tolerance;
};

void addDefences(Builder &builder, QList<StatTotal> &stats, const Item &item)
{
    const Item::Defences &d = item.defences;
    if (d.armour)
        builder.add(Property::Armour, u"Armour: #"_s, atFullQuality(*d.armour, armourStats(), item), true);
    if (d.evasion)
        builder.add(Property::Evasion, u"Evasion Rating: #"_s, atFullQuality(*d.evasion, evasionStats(), item), true);
    if (d.energyShield)
        builder.add(Property::EnergyShield, u"Energy Shield: #"_s,
                    atFullQuality(*d.energyShield, energyShieldStats(), item), true);
    if (d.block)
        builder.add(Property::Block, u"Block: #%"_s, withBounds(*d.block, blockStats, item), false);
    if (d.runicWard)
        builder.add(Property::RunicWard, u"Runic Ward: #"_s, withBounds(*d.runicWard, runicWardStats(), item), false);
    if (d.armour || d.evasion || d.energyShield || d.block || d.runicWard)
        removeStats(stats, {&armourStats(), &evasionStats(), &energyShieldStats(), &runicWardStats(), &blockStats});
}

void addWeapon(Builder &builder, QList<StatTotal> &stats, const Item &item, double tolerance)
{
    const Item::Weapon &w = item.weapon;
    const StatRoll speed = withBounds(w.attacksPerSecond.value_or(0), speedStats, item);
    const StatRoll physical = product(atFullQuality(w.physical.value_or(0), physicalStats(), item), speed);

    const std::tuple<Element, std::optional<double>, const PropertyStats &> sources[] = {
        {Element::Fire, w.fire, fireStats},
        {Element::Cold, w.cold, coldStats},
        {Element::Lightning, w.lightning, lightningStats},
    };
    StatRoll elemental;
    QList<std::pair<Element, StatRoll>> elements;
    for (const auto &[element, damage, property] : sources) {
        if (!damage)
            continue;
        const StatRoll dps = product(withBounds(*damage, property, item), speed);
        elements.append({element, dps});
        add(elemental, dps);
    }
    StatRoll total = physical;
    add(total, elemental);

    if (elemental.value > 0) {
        builder.add(Property::TotalDps, u"Total DPS: #"_s, total, true);
        const bool minor = elemental.value / total.value < 0.15;
        StatFilter &filter = builder.add(Property::ElementalDps, u"Elemental DPS: #"_s, elemental, !minor);
        if (minor)
            filter.hidden = StatFilter::Hidden::MinorDamage;
        filter.elements.append({Element::Any, *filter.roll});
        for (const auto &[element, dps] : elements) {
            filter.elements.append(
                {element, *makePropertyFilter(Property::ElementalDps, {}, dps, item, tolerance).roll});
        }
    }
    if (w.physical) {
        const bool minor = physical.value < 0.67 * total.value;
        StatFilter &filter = builder.add(Property::PhysicalDps, u"Physical DPS: #"_s, physical,
                                         !minor && category::isMartialWeapon(item.category));
        if (minor)
            filter.hidden = StatFilter::Hidden::MinorDamage;
    }
    if (w.attacksPerSecond)
        builder.add(Property::AttacksPerSecond, u"Attacks per Second: #"_s, speed, false, Precision::Automatic);
    if (w.critChance)
        builder.add(Property::CritChance, u"Critical Hit Chance: #%"_s, withBounds(*w.critChance, critStats, item),
                    false, Precision::Hundredths);
    if (w.reloadTime)
        builder.add(Property::ReloadTime, u"Reload Time: #"_s, withBounds(*w.reloadTime, speedStats, item, true),
                    false, Precision::Automatic);
    if (item.spirit)
        builder.add(Property::Spirit, u"Spirit: #"_s, withBounds(*item.spirit, spiritStats, item), true);

    if (w.attacksPerSecond || w.critChance || w.physical || elemental.value > 0 || item.spirit) {
        static const PropertyStats crit{critStats.flat, {}};
        removeStats(stats, {&physicalStats(), &speedStats, &crit, &fireStats, &coldStats, &lightningStats, &spiritStats});
    }
}

void addWaystone(Builder &builder, const Item::Waystone &waystone)
{
    const auto put = [&](Property property, const QString &text, std::optional<int> value) {
        if (!value.value_or(0))
            return;
        StatRoll roll;
        roll.value = roll.min = roll.max = *value;
        StatFilter &filter = builder.add(property, text, roll, false);
        if (property == Property::MapRevives)
            filter.hidden = StatFilter::Hidden::Waystone;
    };
    put(Property::MapRevives, u"Revives Available: #"_s, waystone.revives);
    put(Property::MapPackSize, u"Monster Pack Size: #%"_s, waystone.packSize);
    put(Property::MapMagicMonsters, u"Magic Monsters: #%"_s, waystone.magicMonsters);
    put(Property::MapRareMonsters, u"Rare Monsters: #%"_s, waystone.rareMonsters);
    put(Property::MapDropChance, u"Waystone Drop Chance: #%"_s, waystone.dropChance);
    put(Property::MapItemRarity, u"Item Rarity: #%"_s, waystone.itemRarity);
    put(Property::MapMonsterRarity, u"Monster Rarity: #%"_s, waystone.monsterRarity);
    put(Property::MapEffectiveness, u"Monster Effectiveness: #%"_s, waystone.effectiveness);
}

} // namespace

StatRoll atFullQuality(double total, const PropertyStats &stats, const Item &item)
{
    const auto [flat, increased] = contribution(stats, item);
    const double current = item.quality.value_or(0);
    const double quality = item.isModifiable() ? std::max(20., current) : current;
    const auto factor = [](double percent) { return 1 + percent / 100; };
    const double base = total / factor(current) / factor(increased.value) - flat.value;
    StatRoll roll;
    roll.value = (base + flat.value) * factor(increased.value) * factor(quality);
    roll.min = (base + flat.min) * factor(increased.min) * factor(quality);
    roll.max = (base + flat.max) * factor(increased.max) * factor(quality);
    return roll;
}

void addPropertyFilters(QList<StatFilter> &filters, QList<StatTotal> &stats, const Item &item,
                        double tolerance)
{
    Builder builder(filters, item, tolerance);
    if (category::isArmour(item.category))
        addDefences(builder, stats, item);
    if (category::isWeapon(item.category))
        addWeapon(builder, stats, item, tolerance);
    if (item.waystone)
        addWaystone(builder, *item.waystone);
}

} // namespace ec
