#pragma once

#include "core/common/result.h"
#include "services/trade/listing.h"

#include <QObject>
#include <QTimer>

namespace ec {

struct HistoryEntry {
    QString id;
    QDateTime time;
    /// As the game copied it.
    QString text;
    QString name;
    QString base;
    QString rarity;
    QString league;
    /// The lowest price found, or that of one piece for bulk offers.
    std::optional<Money> price;
    /// How many listings there were, or -1 if none were searched for.
    int total = -1;
};

/// The last items that were checked, newest first, in a file on this machine.
class HistoryStore : public QObject {
    Q_OBJECT
public:
    static constexpr int currentVersion = 1;
    static constexpr int limit = 200;
    /// A check of the same item within this time continues the former one.
    static constexpr int sameCheckSeconds = 3'600;

    explicit HistoryStore(QString filePath, QObject *parent = nullptr);
    ~HistoryStore() override;

    /// A missing file is no error. One that cannot be read is kept as
    /// `<name>.invalid`.
    Status load();
    Status save();

    [[nodiscard]] const QList<HistoryEntry> &entries() const { return m_entries; }
    [[nodiscard]] const HistoryEntry *find(const QString &id) const;

    /// Adds an item and gives its id. `id` of the argument is ignored.
    QString record(HistoryEntry entry);
    void setResult(const QString &id, const std::optional<Money> &price, int total);
    void remove(const QString &id);
    void clear();

Q_SIGNALS:
    void changed();

private:
    void touch();

    QString m_filePath;
    QList<HistoryEntry> m_entries;
    QTimer m_saveTimer;
};

} // namespace ec
