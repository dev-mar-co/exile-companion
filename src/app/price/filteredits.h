#pragma once

#include "app/price/pricerows.h"
#include "core/pricing/presets.h"

/// Turns filters into rows, and applies what the user does with them.
namespace ec::filteredits {

[[nodiscard]] ItemHeader header(const Item &item);

/// `initial` is the preset as it was made: a filter it has stays in view even
/// while the user has turned it off.
[[nodiscard]] QList<ItemFilterRow> itemRows(const Item &item, const ItemFilters &filters, const ItemFilters &initial,
                                            bool bulk);
/// The filters by how useful they are, or the less useful ones that are on.
enum class Part { Useful, LessUseful, LessUsefulInUse };
[[nodiscard]] QList<StatRow> statRows(const Item &item, const QList<StatFilter> &filters, Part part);
/// The text of the filter, with the value of the item.
[[nodiscard]] QString title(const StatFilter &filter);
[[nodiscard]] QString tagKey(StatFilter::Tag tag);

/// Turns a number on or off. Steps the others through no, any and yes.
void toggle(ItemFilters &filters, const ItemFilters &initial, const QString &key);
void setValue(ItemFilters &filters, const QString &key, double value);

/// Picks one element, or one kind of free modifier, by its key in the row.
void choose(StatFilter &filter, const Item &item, const QString &choice);

/// A number with up to `decimals` decimals, without trailing zeros.
[[nodiscard]] QString numberText(double value, int decimals = 2);

} // namespace ec::filteredits
