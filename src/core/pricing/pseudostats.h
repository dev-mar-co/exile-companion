#pragma once

#include "core/pricing/filters.h"

namespace ec {

/// Adds filters for totals such as "total Elemental Resistance", which the trade
/// site computes as well. The stats they consist of are taken out of `stats`.
void addPseudoFilters(QList<StatFilter> &filters, QList<StatTotal> &stats, const Item &item,
                      const GameData &data, double tolerance);

} // namespace ec
