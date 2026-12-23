#pragma once

#include <QDateTime>
#include <QtQml/qqmlregistration.h>

namespace ec {

struct HistoryRow {
    Q_GADGET
    QML_VALUE_TYPE(historyRow)
    Q_PROPERTY(QString id MEMBER id)
    Q_PROPERTY(QDateTime time MEMBER time)
    Q_PROPERTY(QString text MEMBER text)
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(QString base MEMBER base)
    Q_PROPERTY(QString rarity MEMBER rarity)
    Q_PROPERTY(QString league MEMBER league)
    Q_PROPERTY(QString amount MEMBER amount)
    Q_PROPERTY(QString currency MEMBER currency)
    Q_PROPERTY(int total MEMBER total)
    Q_PROPERTY(bool selected MEMBER selected)
public:
    QString id;
    QDateTime time;
    QString text;
    QString name;
    QString base;
    QString rarity;
    QString league;
    /// Empty if no price is known.
    QString amount;
    QString currency;
    /// -1 if there was no search.
    int total = -1;
    bool selected = false;
    bool operator==(const HistoryRow &) const = default;
};

struct CompareRow {
    Q_GADGET
    QML_VALUE_TYPE(compareRow)
    Q_PROPERTY(QString text MEMBER text)
    Q_PROPERTY(QString left MEMBER left)
    Q_PROPERTY(QString right MEMBER right)
    Q_PROPERTY(int better MEMBER better)
public:
    QString text;
    /// Empty if the item lacks it.
    QString left;
    QString right;
    /// -1 for the left one, 1 for the right one, or 0.
    int better = 0;
    bool operator==(const CompareRow &) const = default;
};

} // namespace ec
