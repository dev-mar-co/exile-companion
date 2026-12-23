#pragma once

#include "core/common/result.h"

#include <QHash>
#include <QSet>
#include <QStringList>

namespace ec {

/// "[ItemRarity|Rarity]" shows as "Rarity", and "[Spirit]" as "Spirit".
[[nodiscard]] QString withoutTradeMarkup(QString text);

/// What the trade site currently knows, from its `data/stats` and `data/items`
/// answers. Fills the gaps of the data pack, which lags behind the game. It is
/// in English only and says nothing about categories or which values are better.
class LiveTradeData {
public:
    static Result<LiveTradeData> fromJson(const QByteArray &stats, const QByteArray &items);

    /// Trade ids by modifier type, for a text with `#` in place of numbers.
    [[nodiscard]] QHash<QString, QStringList> findStat(const QString &text) const;
    /// All texts with their trade ids by modifier type.
    [[nodiscard]] const QHash<QString, QHash<QString, QStringList>> &stats() const { return m_stats; }
    [[nodiscard]] bool hasItemType(const QString &type) const { return m_types.contains(type); }
    [[nodiscard]] bool hasUnique(const QString &name, const QString &base) const;
    [[nodiscard]] qsizetype statCount() const { return m_stats.size(); }
    [[nodiscard]] qsizetype itemCount() const { return m_types.size(); }

private:
    QHash<QString, QHash<QString, QStringList>> m_stats;
    QSet<QString> m_types;
    QSet<std::pair<QString, QString>> m_uniques;
};

} // namespace ec
