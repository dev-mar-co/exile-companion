#pragma once

#include "services/trade/listeditem.h"

#include <QDateTime>
#include <QList>
#include <QString>

#include <optional>

namespace ec {

struct League {
    QString id;
    QString name;
    bool operator==(const League &) const = default;
};

struct Money {
    double amount = 0;
    /// Trade tag, such as `exalted`.
    QString currency;
    bool operator==(const Money &) const = default;
};

struct Seller {
    enum class Status { Offline, Online, Away };
    QString account;
    Status status = Status::Offline;
};

struct Listing {
    QString id;
    QDateTime listed;
    /// Some sellers want to be asked.
    std::optional<Money> price;
    /// In gold, for an instant purchase. 0 if there is none.
    int fee = 0;
    Seller seller;
    ListedItem item;
};

struct SearchResult {
    /// Names this search on the site.
    QString id;
    /// All matches, while `listings` ends at a limit of the site.
    int total = 0;
    QStringList listings;
};

struct ExchangeOffer {
    QString id;
    QDateTime listed;
    Seller seller;
    /// `pay` buys this many.
    double amount = 0;
    Money pay;
    int stock = 0;

    [[nodiscard]] double unitPrice() const { return pay.amount / amount; }
};

struct ExchangeResult {
    QString id;
    int total = 0;
    /// The cheapest of each currency first. Currencies are not compared.
    QList<ExchangeOffer> offers;
};

} // namespace ec
