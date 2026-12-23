#pragma once

#include "app/history/historyrows.h"
#include "app/price/pricecheck.h"
#include "services/history/historystore.h"

namespace ec {

/// Keeps what was checked, and puts two of those items side by side.
class ItemHistory : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App")
    Q_PROPERTY(QAbstractItemModel *rows READ rows CONSTANT)
    /// All entries, while `rows` has those that match the filter.
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY changed)
    Q_PROPERTY(int selected READ selected NOTIFY changed)
    Q_PROPERTY(bool comparing READ isComparing NOTIFY comparisonChanged)
    Q_PROPERTY(ec::HistoryRow left READ left NOTIFY comparisonChanged)
    Q_PROPERTY(ec::HistoryRow right READ right NOTIFY comparisonChanged)
    Q_PROPERTY(QAbstractItemModel *comparison READ comparison CONSTANT)

public:
    ItemHistory(HistoryStore &store, PriceCheck &check, Settings &settings, QObject *parent = nullptr);

    [[nodiscard]] QAbstractItemModel *rows() { return &m_rows; }
    [[nodiscard]] int count() const { return int(m_store.entries().size()); }
    [[nodiscard]] QString filter() const { return m_filter; }
    void setFilter(const QString &filter);
    [[nodiscard]] int selected() const { return int(m_selected.size()); }
    [[nodiscard]] bool isComparing() const { return m_comparing; }
    [[nodiscard]] HistoryRow left() const { return m_left; }
    [[nodiscard]] HistoryRow right() const { return m_right; }
    [[nodiscard]] QAbstractItemModel *comparison() { return &m_comparison; }

    /// A third one takes the place of the one selected first.
    Q_INVOKABLE void toggleSelected(const QString &id);
    Q_INVOKABLE void remove(const QString &id);
    Q_INVOKABLE void clear();
    /// Puts the two selected items side by side. False if one of them can no
    /// longer be read.
    Q_INVOKABLE bool compare();
    Q_INVOKABLE void closeComparison();

Q_SIGNALS:
    void changed();
    void comparisonChanged();

private:
    void onItemRead(const QString &text);
    void onPriced();
    void update();
    [[nodiscard]] HistoryRow toRow(const HistoryEntry &entry) const;

    HistoryStore &m_store;
    PriceCheck &m_check;
    Settings &m_settings;
    /// The entry of the item that is being checked.
    QString m_current;
    QString m_filter;
    QStringList m_selected;
    RowModel<HistoryRow> m_rows;
    bool m_comparing = false;
    HistoryRow m_left;
    HistoryRow m_right;
    RowModel<CompareRow> m_comparison;
};

} // namespace ec
