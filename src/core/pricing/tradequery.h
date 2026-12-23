#pragma once

#include "core/pricing/filters.h"

#include <QJsonObject>

namespace ec {

struct ListingOptions {
    /// `securable` (instant buyout), `available`, `online` or `any`.
    QString status = QStringLiteral("securable");
    /// Only listings priced in this currency. Empty for any.
    QString currency;
    /// Maximum age of the listing, such as `1day`. Empty for any.
    QString listed;
    /// One listing for each seller.
    bool collapse = true;
};

/// The body of a search request for the trade site.
[[nodiscard]] QJsonObject makeSearchQuery(const Preset &preset, const ListingOptions &options, const GameData &data);

/// The body of a request for goods that are traded in bulk. `have` are the
/// currencies to pay with. Offers of less than `minimum` are left out.
[[nodiscard]] QJsonObject makeExchangeQuery(const QString &wantedTag, const QStringList &have, const QString &status,
                                            std::optional<int> minimum = std::nullopt);

} // namespace ec
