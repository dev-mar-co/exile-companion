#pragma once

#include "core/data/livetradedata.h"
#include "core/item/item.h"

namespace ec {

/// Reads the text that the game copies for an item.
class ItemParser {
public:
    /// `live` fills what the pack lacks and may be null. Both are kept by reference.
    explicit ItemParser(const GameData &data, const LiveTradeData *live = nullptr)
        : m_data(data), m_live(live) {}

    /// Fails with `item.notAnItem` if the text is no item in the pack's language,
    /// and with `item.unknown` if nothing at all is known about it.
    [[nodiscard]] Result<Item> parse(const QString &text) const;

private:
    const GameData &m_data;
    const LiveTradeData *m_live;
};

} // namespace ec
