#include "core/item/item.h"

#include <algorithm>
#include <cmath>
#include <limits>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

bool canBeAdded(ModifierType a, ModifierType b)
{
    return a == b || (isExplicitLike(a) && isExplicitLike(b));
}

/// For these, the text names what is granted, so two of them are never one.
bool isNamedGrant(const Stat &stat)
{
    return stat.ref == "Allocates #"_L1 || stat.ref == "Legacy of #"_L1;
}

bool sameStat(const ItemStat &a, const ItemStat &b)
{
    return a.stat->ref == b.stat->ref && (!isNamedGrant(*a.stat) || a.matcher.text == b.matcher.text);
}

double increased(double value, double percent, bool decimal)
{
    // The game cuts off what its display cannot show.
    const double scale = decimal ? 100 : 1;
    const double result = value + value * percent / 100;
    return std::trunc((result + std::numeric_limits<double>::epsilon()) * scale) / scale;
}

std::optional<StatRoll> effectiveRoll(const Modifier &modifier, const ItemStat &stat)
{
    std::optional<StatRoll> roll = stat.roll;
    if (roll && modifier.increase && !roll->unscalable) {
        for (double *value : {&roll->value, &roll->min, &roll->max})
            *value = increased(*value, *modifier.increase, roll->decimal);
    }
    return roll;
}

} // namespace

QString tradeName(ModifierType type)
{
    switch (type) {
    case ModifierType::Explicit: return u"explicit"_s;
    case ModifierType::Implicit: return u"implicit"_s;
    case ModifierType::Crafted: return u"crafted"_s;
    case ModifierType::Enchant: return u"enchant"_s;
    case ModifierType::Fractured: return u"fractured"_s;
    case ModifierType::Augment: return u"rune"_s;
    case ModifierType::Sanctum: return u"sanctum"_s;
    case ModifierType::Desecrated: return u"desecrated"_s;
    case ModifierType::Skill: return u"skill"_s;
    case ModifierType::Veiled: return u"veiled"_s;
    case ModifierType::Pseudo: return u"pseudo"_s;
    }
    Q_UNREACHABLE_RETURN({});
}

bool isExplicitLike(ModifierType type)
{
    switch (type) {
    case ModifierType::Explicit:
    case ModifierType::Fractured:
    case ModifierType::Veiled:
    case ModifierType::Desecrated:
    case ModifierType::Crafted:
    case ModifierType::Sanctum:
        return true;
    default:
        return false;
    }
}

std::optional<StatRoll> StatTotal::total() const
{
    if (sources.size() == 1)
        return sources.first().roll;
    StatRoll sum;
    for (const Source &source : sources) {
        const StatRoll roll = source.roll.value_or(StatRoll{.value = 1, .min = 1, .max = 1});
        sum.value += roll.value;
        sum.min += roll.min;
        sum.max += roll.max;
        sum.decimal |= roll.decimal;
        sum.option = roll.option;
    }
    return sum;
}

QList<StatTotal> totalStats(const QList<Modifier> &modifiers)
{
    QList<StatTotal> totals;
    for (qsizetype i = 0; i < modifiers.size(); ++i) {
        const Modifier &modifier = modifiers.at(i);
        for (const ItemStat &stat : modifier.stats) {
            StatTotal::Source source{i, stat, effectiveRoll(modifier, stat)};
            const auto existing = std::ranges::find_if(totals, [&](const StatTotal &total) {
                return canBeAdded(total.type, modifier.type) && sameStat(total.sources.first().stat, stat);
            });
            if (existing == totals.end()) {
                totals.append({stat.stat, modifier.type, {source}});
                continue;
            }
            existing->sources.append(source);
            if (modifier.type == ModifierType::Fractured)
                existing->type = ModifierType::Fractured;
        }
    }
    return totals;
}

} // namespace ec
