#pragma once

#include "core/pricing/filters.h"

namespace ec {

/// Filters on what the item is. `exact` asks for the same base rather than for
/// anything of its category.
[[nodiscard]] ItemFilters makeItemFilters(const Item &item, bool exact);

/// Ascendancy points that a trial key of this area level gives, or 0 if the item
/// is none. And the lowest area level for that many points.
[[nodiscard]] int ascendancyPoints(const QString &itemRef, int areaLevel);
[[nodiscard]] int areaLevelForPoints(const QString &itemRef, int points);

} // namespace ec
