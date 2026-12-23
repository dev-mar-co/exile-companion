#pragma once

#include "app/price/itemcard.h"

#include <QDateTime>
#include <QStringList>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

/// What the panel shows, as plain values for QML. Words of the interface appear
/// as keys, which QML translates. Texts of the game stay as they are.
namespace ec {

struct ItemHeader {
    Q_GADGET
    QML_VALUE_TYPE(itemHeader)
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(QString base MEMBER base)
    Q_PROPERTY(QString rarity MEMBER rarity)
    Q_PROPERTY(int itemLevel MEMBER itemLevel)
    Q_PROPERTY(int quality MEMBER quality)
    Q_PROPERTY(int stackSize MEMBER stackSize)
    Q_PROPERTY(QStringList states MEMBER states)
public:
    QString name;
    /// Empty if the name is that of the base.
    QString base;
    /// `normal`, `magic`, `rare`, `unique` or empty.
    QString rarity;
    /// These are 0 if the item has none.
    int itemLevel = 0;
    int quality = 0;
    int stackSize = 0;
    /// Such as `corrupted` and `unidentified`.
    QStringList states;
    bool operator==(const ItemHeader &) const = default;
};

struct StatRow {
    Q_GADGET
    QML_VALUE_TYPE(statRow)
    Q_PROPERTY(int index MEMBER index)
    Q_PROPERTY(QString text MEMBER text)
    Q_PROPERTY(QString tag MEMBER tag)
    Q_PROPERTY(QString tiers MEMBER tiers)
    Q_PROPERTY(QString hidden MEMBER hidden)
    Q_PROPERTY(bool enabled MEMBER enabled)
    Q_PROPERTY(bool hasRoll MEMBER hasRoll)
    Q_PROPERTY(QVariant min MEMBER min)
    Q_PROPERTY(QVariant max MEMBER max)
    Q_PROPERTY(QVariant defaultMin MEMBER defaultMin)
    Q_PROPERTY(QVariant defaultMax MEMBER defaultMax)
    Q_PROPERTY(double step MEMBER step)
    Q_PROPERTY(QString bounds MEMBER bounds)
    Q_PROPERTY(int atQuality MEMBER atQuality)
    Q_PROPERTY(QStringList choices MEMBER choices)
    Q_PROPERTY(QString choice MEMBER choice)
    Q_PROPERTY(bool changeable MEMBER changeable)
    Q_PROPERTY(bool added MEMBER added)
    Q_PROPERTY(QString replaced MEMBER replaced)
public:
    /// In the list of all filters of the preset.
    int index = 0;
    QString text;
    QString tag;
    QString tiers;
    /// Why the filter is usually of no use, or empty.
    QString hidden;
    bool enabled = false;
    bool hasRoll = false;
    /// Invalid if there is no limit.
    QVariant min;
    QVariant max;
    /// What to offer for an empty limit, if anything.
    QVariant defaultMin;
    QVariant defaultMax;
    double step = 1;
    /// What a unique can roll, such as `20–30`.
    QString bounds;
    /// The value is the one at this quality, or 0.
    int atQuality = 0;
    QStringList choices;
    QString choice;
    /// A modifier, which another one can take the place of.
    bool changeable = false;
    /// Not on the item, but wanted by the user.
    bool added = false;
    /// What the item has instead, or empty.
    QString replaced;
    bool operator==(const StatRow &) const = default;
};

/// A modifier that fits what the user wrote.
struct ModifierSuggestion {
    Q_GADGET
    QML_VALUE_TYPE(modifierSuggestion)
    Q_PROPERTY(int id MEMBER id)
    Q_PROPERTY(QString text MEMBER text)
    Q_PROPERTY(QString tag MEMBER tag)
    Q_PROPERTY(bool present MEMBER present)
public:
    int id = 0;
    QString text;
    QString tag;
    /// There is a filter for it already.
    bool present = false;
    bool operator==(const ModifierSuggestion &) const = default;
};

struct ItemFilterRow {
    Q_GADGET
    QML_VALUE_TYPE(itemFilterRow)
    Q_PROPERTY(QString key MEMBER key)
    Q_PROPERTY(bool isNumber MEMBER isNumber)
    Q_PROPERTY(bool enabled MEMBER enabled)
    Q_PROPERTY(double value MEMBER value)
    Q_PROPERTY(QString state MEMBER state)
    Q_PROPERTY(QString text MEMBER text)
public:
    QString key;
    bool isNumber = false;
    bool enabled = false;
    double value = 0;
    /// `yes`, `no` or `any`, for filters without a number.
    QString state;
    QString text;
    bool operator==(const ItemFilterRow &) const = default;
};

struct ListingRow {
    Q_GADGET
    QML_VALUE_TYPE(listingRow)
    Q_PROPERTY(QString amount MEMBER amount)
    Q_PROPERTY(QString currency MEMBER currency)
    Q_PROPERTY(QString converted MEMBER converted)
    Q_PROPERTY(QString convertedCurrency MEMBER convertedCurrency)
    Q_PROPERTY(int listings MEMBER listings)
    Q_PROPERTY(QDateTime listed MEMBER listed)
    Q_PROPERTY(QString seller MEMBER seller)
    Q_PROPERTY(QString sellerStatus MEMBER sellerStatus)
    Q_PROPERTY(ec::ItemCard item MEMBER item)
public:
    /// Empty if the seller names no price.
    QString amount;
    QString currency;
    /// About the same in a common currency. Empty if unknown or the same.
    QString converted;
    QString convertedCurrency;
    int listings = 1;
    QDateTime listed;
    QString seller;
    /// `offline`, `online` or `away`.
    QString sellerStatus;
    ItemCard item;
    bool operator==(const ListingRow &) const = default;
};

struct OfferRow {
    Q_GADGET
    QML_VALUE_TYPE(offerRow)
    Q_PROPERTY(QString unitPrice MEMBER unitPrice)
    Q_PROPERTY(QString pay MEMBER pay)
    Q_PROPERTY(QString get MEMBER get)
    Q_PROPERTY(int stock MEMBER stock)
    Q_PROPERTY(int trades MEMBER trades)
    Q_PROPERTY(QDateTime listed MEMBER listed)
    Q_PROPERTY(QString seller MEMBER seller)
    Q_PROPERTY(QString sellerStatus MEMBER sellerStatus)
public:
    QString unitPrice;
    QString pay;
    QString get;
    int stock = 0;
    /// How often the stock allows for this trade.
    int trades = 0;
    QDateTime listed;
    QString seller;
    QString sellerStatus;
    bool operator==(const OfferRow &) const = default;
};

struct BulkCurrency {
    Q_GADGET
    QML_VALUE_TYPE(bulkCurrency)
    Q_PROPERTY(QString currency MEMBER currency)
    Q_PROPERTY(int count MEMBER count)
    Q_PROPERTY(bool complete MEMBER complete)
public:
    QString currency;
    int count = 0;
    bool complete = true;
    bool operator==(const BulkCurrency &) const = default;
};

} // namespace ec
