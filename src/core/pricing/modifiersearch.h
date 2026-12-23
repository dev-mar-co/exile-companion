#pragma once

#include "core/data/livetradedata.h"
#include "core/pricing/filters.h"

namespace ec {

/// Finds modifiers by what the user writes, for items as they could be. The data
/// does not say which modifiers an item can have, so all of them are offered.
class ModifierSearch {
public:
    struct Entry {
        StatPtr stat;
        StatMatcher matcher;
        ModifierType type = ModifierType::Explicit;
    };

    /// `live` adds what the data pack does not have yet, and may be null.
    ModifierSearch(const Item &item, const GameData &data, const LiveTradeData *live = nullptr);

    [[nodiscard]] const QList<Entry> &entries() const { return m_entries; }
    /// Indices in `entries`, the best first. All words have to occur, in any
    /// order and possibly cut short. Numbers are ignored here.
    [[nodiscard]] QList<int> find(const QString &text, int limit) const;
    /// The number in a text such as "+35% cold res". Two of them, as in "adds 10
    /// to 20", count as their average, which is what the trade site does.
    [[nodiscard]] static std::optional<double> valueIn(const QString &text);
    /// A filter that is turned on and asks for `value` or better, if given.
    [[nodiscard]] StatFilter filter(int entry, std::optional<double> value) const;

private:
    QList<Entry> m_entries;
    /// What to look for words in, one per entry.
    QStringList m_texts;
};

} // namespace ec
