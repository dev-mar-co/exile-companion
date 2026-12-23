#pragma once

#include "core/data/livetradedata.h"
#include "services/trade/itemsearchprovider.h"

#include <QDateTime>

#include <memory>

namespace ec {

/// Keeps a copy of the item and stat lists of the trade site, which fill the
/// gaps of the data pack, and renews it about once a day.
class LiveDataStore : public QObject {
    Q_OBJECT
public:
    static constexpr int maxAgeHours = 24;

    LiveDataStore(ItemSearchProvider &provider, QString directory, QObject *parent = nullptr);

    /// Reads the saved copy, if there is one.
    void load();
    /// Downloads new lists if the copy is too old, or in any case with `force`.
    /// If that fails, the old ones stay in use.
    void refresh(bool force = false);

    /// Null as long as there are none.
    [[nodiscard]] std::shared_ptr<const LiveTradeData> data() const { return m_data; }
    [[nodiscard]] QDateTime updated() const { return m_updated; }
    [[nodiscard]] const std::optional<Error> &error() const { return m_error; }

Q_SIGNALS:
    void changed();

private:
    void finish(const std::optional<Error> &error);
    Status save(const QByteArray &stats, const QByteArray &items);

    ItemSearchProvider &m_provider;
    QString m_directory;
    std::shared_ptr<const LiveTradeData> m_data;
    QDateTime m_updated;
    bool m_loading = false;
    std::optional<Error> m_error;
};

} // namespace ec
