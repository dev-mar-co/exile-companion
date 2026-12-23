#pragma once

#include "core/data/livetradedata.h"
#include "core/item/item.h"

namespace ec {

/// Turns modifier lines of the game into stats with trade ids.
class StatMatching {
public:
    struct Context {
        ModifierType type = ModifierType::Explicit;
        QString category;
        std::optional<Rarity> rarity;
        QString itemRef;
    };
    struct Result {
        QList<ItemStat> stats;
        QStringList unknownLines;
    };

    /// `live` may be null. Both must outlive this object.
    StatMatching(const GameData &data, const LiveTradeData *live) : m_data(data), m_live(live) {}

    /// Matches all lines of a modifier. A stat may take several lines, and text
    /// in parentheses on lines of its own only explains and is skipped.
    [[nodiscard]] Result match(const QStringList &lines, const Context &context) const;
    [[nodiscard]] std::optional<ItemStat> matchOne(const QString &text, const Context &context) const;
    /// The stat of the group that `text` means on an item, or null.
    [[nodiscard]] static StatPtr resolve(const StatGroup &group, const QString &text, const Context &context);

private:
    const GameData &m_data;
    const LiveTradeData *m_live;
};

} // namespace ec
