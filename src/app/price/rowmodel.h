#pragma once

#include <QAbstractListModel>

#include <algorithm>

namespace ec {

/// A list of value types for QML, in a role named `row`. New contents are
/// compared with the old, so that a text field keeps the focus and a list its
/// position when only some values change.
template<typename Row>
class RowModel final : public QAbstractListModel {
public:
    using QAbstractListModel::QAbstractListModel;

    [[nodiscard]] const QList<Row> &rows() const { return m_rows; }

    void setRows(const QList<Row> &rows)
    {
        const int common = int(std::min(rows.size(), m_rows.size()));
        if (m_rows.size() > common) {
            beginRemoveRows({}, common, int(m_rows.size()) - 1);
            m_rows.resize(common);
            endRemoveRows();
        }
        for (int i = 0; i < common; ++i) {
            if (m_rows.at(i) == rows.at(i))
                continue;
            m_rows[i] = rows.at(i);
            Q_EMIT dataChanged(index(i), index(i));
        }
        if (rows.size() > common) {
            beginInsertRows({}, common, int(rows.size()) - 1);
            m_rows += rows.mid(common);
            endInsertRows();
        }
    }

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : int(m_rows.size());
    }
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override
    {
        const bool known = checkIndex(index, CheckIndexOption::IndexIsValid) && role == Qt::UserRole;
        return known ? QVariant::fromValue(m_rows.at(index.row())) : QVariant();
    }
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override { return {{Qt::UserRole, "row"}}; }

private:
    QList<Row> m_rows;
};

} // namespace ec
