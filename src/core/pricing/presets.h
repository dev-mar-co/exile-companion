#pragma once

#include "core/pricing/filters.h"

namespace ec {

/// The ways to look for items like this one, the most fitting one first.
[[nodiscard]] QList<Preset> makePresets(const Item &item, const GameData &data, const FilterOptions &options);

/// Free prefixes and suffixes. Empty if the item can take no more.
struct FreeAffixes {
    int prefixes = 0;
    int suffixes = 0;
};
[[nodiscard]] std::optional<FreeAffixes> freeAffixes(const Item &item);
/// How many modifiers could still be added, by making the item rare if need be.
[[nodiscard]] int freeModifiers(const Item &item);

/// Which part of the trade site answers for this item.
enum class TradeApi {
    /// Single listings, one by one.
    Search,
    /// Goods that are all alike, such as currency.
    Exchange,
};
[[nodiscard]] TradeApi tradeApi(const Item &item, const Preset &preset);

/// Whether the preset is good enough to search without asking the user. On other
/// items only the user knows which modifiers matter, and a search that has to be
/// repeated is a waste of the few requests the trade site allows.
[[nodiscard]] bool isReadyToSearch(const Item &item);

} // namespace ec
