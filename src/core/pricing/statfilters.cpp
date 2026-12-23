#include "core/pricing/statfilters.h"

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

using Precision = FilterRoll::Precision;
using Tag = StatFilter::Tag;

int decimals(double value, Precision precision)
{
    switch (precision) {
    case Precision::Whole: return 0;
    case Precision::Hundredths: return 2;
    case Precision::Automatic: break;
    }
    const double size = std::abs(value);
    return size >= 10 ? 0 : size >= 2.3 ? 1 : 2;
}

/// The matcher that writes a value the way the game would.
StatMatcher wording(const StatTotal &total, const std::optional<StatRoll> &roll)
{
    const QList<StatMatcher> &matchers = total.stat->matchers;
    const auto first = [&](auto predicate) -> std::optional<StatMatcher> {
        const auto it = std::ranges::find_if(matchers, predicate);
        return it == matchers.end() ? std::nullopt : std::optional(*it);
    };
    std::optional<StatMatcher> found;
    if (roll) {
        const double fixed = roll->option.value_or(roll->value);
        found = first([&](const StatMatcher &m) { return m.value == fixed; });
        if (!found) {
            const bool negative = roll->value < 0 && roll->max < 0;
            found = first([&](const StatMatcher &m) { return !m.value && m.negate == negative; });
        }
    }
    if (!found)
        found = first([](const StatMatcher &m) { return !m.value; });
    return found ? *found : total.sources.first().stat.matcher;
}

Tag tagOf(const StatTotal &total, const Item &item)
{
    const auto from = [&](Modifier::Generation generation) {
        return std::ranges::any_of(total.sources, [&](const StatTotal::Source &source) {
            return source.modifier >= 0 && item.modifiers.at(source.modifier).generation == generation;
        });
    };
    const QStringList &fixed = item.base->fixedStats;
    const bool variant = !fixed.isEmpty() && !fixed.contains(total.stat->ref);
    switch (total.type) {
    case ModifierType::Explicit:
        if (variant)
            return Tag::Variant;
        return item.isUnique() && from(Modifier::Generation::Mutated) ? Tag::Mutated : Tag::Explicit;
    case ModifierType::Implicit:
        return variant && item.base->uniqueBase.startsWith("Runemastered"_L1) ? Tag::Variant : Tag::Implicit;
    case ModifierType::Enchant:
        return from(Modifier::Generation::Corrupted) ? Tag::Corrupted : Tag::Enchant;
    case ModifierType::Crafted: return Tag::Crafted;
    case ModifierType::Fractured: return Tag::Fractured;
    case ModifierType::Augment: return Tag::Augment;
    case ModifierType::Sanctum: return Tag::Sanctum;
    case ModifierType::Desecrated: return Tag::Desecrated;
    case ModifierType::Skill: return Tag::Skill;
    case ModifierType::Veiled:
    case ModifierType::Pseudo: return Tag::Pseudo;
    }
    Q_UNREACHABLE_RETURN(Tag::Explicit);
}

/// Some items are sought for exactly what they are: a buyer of a perfect roll
/// wants that one, and nothing can be added to what cannot be modified.
bool wantsExactValue(const StatTotal &total, const StatRoll &roll, const Item &item)
{
    if (item.rarity == Rarity::Magic && !item.isModifiable())
        return true;
    const bool perfectMatters = item.isUnique()
        || (item.rarity == Rarity::Magic
            && (item.category == "Jewel"_L1 || item.category == "TowerAugment"_L1))
        || std::ranges::any_of(total.sources, [&](const StatTotal::Source &source) {
               if (source.modifier < 0)
                   return false;
               const Modifier &modifier = item.modifiers.at(source.modifier);
               return modifier.tier == 1 && modifier.type == ModifierType::Fractured;
           });
    if (!perfectMatters)
        return false;
    switch (total.stat->better) {
    case Stat::Better::Higher: return roll.value >= roll.max;
    case Stat::Better::Lower: return roll.value <= roll.min;
    case Stat::Better::NotComparable: return false;
    }
    return false;
}

FilterRoll makeRoll(const StatTotal &total, const StatRoll &roll, const Item &item, double tolerance,
                    Precision precision)
{
    const Stat::Better better = total.stat->better;
    if (wantsExactValue(total, roll, item))
        tolerance = 0;

    FilterRoll out;
    out.precision = precision;
    out.value = roundRoll(roll.value, precision, Rounding::TowardsZero);
    out.inverted = total.stat->inverted;
    const FilterRange possible{roundRoll(roll.min, precision, Rounding::Down),
                               roundRoll(roll.max, precision, Rounding::Up)};
    if (better == Stat::Better::NotComparable) {
        out.defaults = {roll.value, roll.value};
        out.min = out.max = roll.value;
        return out;
    }
    // The value of a unique is judged within what it can roll, that of other
    // items by its size. Crit varies too little around its base for the latter.
    const double scale = item.isUnique() || precision == Precision::Hundredths ? roll.max - roll.min
                                                                              : std::abs(roll.value);
    const double margin = scale * tolerance / 100;
    // The size of the value decides on the decimals, not that of the limit.
    const double step = std::pow(10, decimals(roll.value, precision));
    out.defaults.min = std::max(std::floor((roll.value - margin) * step + 1e-9) / step, possible.min);
    out.defaults.max = std::min(std::ceil((roll.value + margin) * step - 1e-9) / step, possible.max);
    if (item.isUnique() && roll.min != roll.max)
        out.bounds = possible;
    if (better == Stat::Better::Higher)
        out.min = out.defaults.min;
    else
        out.max = out.defaults.max;
    return out;
}

/// Turns "-20% increased" into "20% reduced".
void showOpposite(FilterRoll &roll)
{
    const auto flip = [](const std::optional<double> &value) {
        return value ? std::optional(-*value) : std::nullopt;
    };
    roll.inverted = !roll.inverted;
    roll.value = -roll.value;
    roll.defaults = {-roll.defaults.max, -roll.defaults.min};
    if (roll.bounds)
        roll.bounds = FilterRange{-roll.bounds->max, -roll.bounds->min};
    const auto min = flip(roll.max);
    roll.max = flip(roll.min);
    roll.min = min;
}

/// Every copy of a unique has its constant values, so they only distract.
void hideConstant(StatFilter &filter, const Item &item)
{
    const bool jewelImplicit = filter.tag == Tag::Implicit && item.category == "Jewel"_L1;
    const bool constantByNature = filter.tag == Tag::Implicit || filter.tag == Tag::Explicit
        || filter.tag == Tag::Pseudo;
    if (!item.isUnique() || jewelImplicit || !constantByNature || filter.ref == "# uses remaining"_L1)
        return;
    if (filter.roll && filter.roll->bounds)
        return;
    if (filter.roll)
        filter.roll->min = filter.roll->max = std::nullopt;
    filter.hidden = StatFilter::Hidden::ConstantRoll;
}

} // namespace

double roundRoll(double value, Precision precision, Rounding rounding)
{
    const double step = std::pow(10, decimals(value, precision));
    // Keeps 81.0000001 or 80.9999999 from losing or gaining a step.
    constexpr double epsilon = 1e-9;
    switch (rounding) {
    case Rounding::TowardsZero:
        return std::trunc(value * step + std::copysign(epsilon, value)) / step;
    case Rounding::Down: return std::floor(value * step + epsilon) / step;
    case Rounding::Up: return std::ceil(value * step - epsilon) / step;
    }
    return value;
}

StatFilter makeStatFilter(const StatTotal &total, const Item &item, double tolerance)
{
    const Stat &stat = *total.stat;
    const std::optional<StatRoll> roll = total.total();
    const StatMatcher matcher = wording(total, roll);

    StatFilter filter;
    filter.tradeIds = stat.tradeIds.value(tradeName(total.type));
    filter.ref = stat.ref;
    filter.text = matcher.text;
    filter.tag = tagOf(total, item);
    for (const StatTotal::Source &source : total.sources) {
        if (source.modifier < 0)
            continue;
        if (const auto tier = item.modifiers.at(source.modifier).tier)
            filter.tiers << *tier;
    }
    if (stat.option && roll && roll->option) {
        filter.option = roll->option;
        filter.enabled = true;
        if (total.type != ModifierType::Enchant)
            filter.tag = Tag::Variant;
    }
    // A value which merely repeats the option says nothing of its own.
    if (roll && (!filter.option || roll->option != roll->value)) {
        const bool decimal = stat.decimal
            || std::ranges::any_of(total.sources, [&](const StatTotal::Source &source) {
                   return source.stat.stat->ref == stat.ref && source.roll && source.roll->decimal;
               });
        filter.roll = makeRoll(total, *roll, item, tolerance,
                               decimal ? Precision::Automatic : Precision::Whole);
        if (matcher.negate)
            showOpposite(*filter.roll);
    }
    hideConstant(filter, item);
    return filter;
}

StatFilter makePropertyFilter(StatFilter::Property property, const QString &text, const StatRoll &roll,
                              const Item &item, double tolerance, Precision precision)
{
    auto stat = std::make_shared<Stat>();
    stat->ref = text;
    stat->matchers = {StatMatcher{.text = text}};
    if (property == StatFilter::Property::ReloadTime)
        stat->better = Stat::Better::Lower;
    const StatTotal total{stat, ModifierType::Pseudo, {{-1, {stat, stat->matchers.first(), roll}, roll}}};

    StatFilter filter;
    filter.ref = filter.text = text;
    filter.tag = Tag::Pseudo;
    filter.property = property;
    filter.roll = makeRoll(total, roll, item, tolerance, precision);
    hideConstant(filter, item);
    filter.tag = Tag::Property;
    return filter;
}

StatTotal ownSources(const StatTotal &total, const Item &item)
{
    StatTotal own = total;
    own.sources.removeIf([&](const StatTotal::Source &source) {
        return source.modifier >= 0 && item.modifiers.at(source.modifier).type != total.type;
    });
    return own;
}

} // namespace ec
