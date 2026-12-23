#pragma once

#include "core/pricing/filters.h"

namespace ec {

/// Rounds `value` as its display does, towards zero, downwards or upwards.
enum class Rounding { TowardsZero, Down, Up };
[[nodiscard]] double roundRoll(double value, FilterRoll::Precision precision, Rounding rounding);

/// The filter for a stat of the item, or for a sum of them. It starts disabled,
/// unless the stat selects an option, which means a different modifier each.
[[nodiscard]] StatFilter makeStatFilter(const StatTotal &total, const Item &item, double tolerance);

/// The filter for a value of the item itself.
[[nodiscard]] StatFilter makePropertyFilter(StatFilter::Property property, const QString &text,
                                            const StatRoll &roll, const Item &item, double tolerance,
                                            FilterRoll::Precision precision = FilterRoll::Precision::Whole);

/// The part of a sum that stems from modifiers of its own type only.
[[nodiscard]] StatTotal ownSources(const StatTotal &total, const Item &item);

} // namespace ec
