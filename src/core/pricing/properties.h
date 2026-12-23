#pragma once

#include "core/pricing/filters.h"

namespace ec {

/// Names of the stats that go into the values of an item.
struct PropertyStats {
    QStringList flat;
    QStringList increased;
};

/// What an armour or damage value would be at 20% quality, which any buyer can
/// add to an item that can still be modified. `min` and `max` follow from the
/// rolls that go into it.
[[nodiscard]] StatRoll atFullQuality(double total, const PropertyStats &stats, const Item &item);

/// Adds the filters for defences, damage and waystone values. The stats which
/// these values already contain are taken out of `stats`, as the search would
/// otherwise ask for them twice.
void addPropertyFilters(QList<StatFilter> &filters, QList<StatTotal> &stats, const Item &item,
                        double tolerance);

} // namespace ec
