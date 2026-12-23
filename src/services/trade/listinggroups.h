#pragma once

#include "services/trade/listing.h"

namespace ec {

/// Listings of one seller that tell the same about the price. Without this,
/// someone who lists many items would dominate the list.
struct ListingGroup {
    /// The first one found.
    Listing listing;
    int listings = 1;
    int items = 1;
};
[[nodiscard]] QList<ListingGroup> groupListings(const QList<Listing> &listings);

/// Whether so many listings ask for unusual currencies that they look like an
/// attempt to mislead buyers.
[[nodiscard]] bool looksPriceFixed(const QList<ListingGroup> &groups);

/// The cheapest offers that ask for this currency.
[[nodiscard]] QList<ExchangeOffer> offersFor(const ExchangeResult &result, const QString &currency, int count);

} // namespace ec
