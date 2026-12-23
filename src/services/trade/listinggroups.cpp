#include "services/trade/listinggroups.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ec {

QList<ListingGroup> groupListings(const QList<Listing> &listings)
{
    QList<ListingGroup> groups;
    for (const Listing &listing : listings) {
        const auto same = std::ranges::find_if(groups, [&](const ListingGroup &group) {
            // The list is sorted by price: neighbours cost about the same.
            const bool close = groups.constData() + groups.size() - &group <= 2;
            return group.listing.seller.account == listing.seller.account
                && (close || group.listing.price == listing.price);
        });
        if (same == groups.end() || listing.seller.account.isEmpty()) {
            groups << ListingGroup{listing, 1, listing.item.stackSize};
        } else {
            ++same->listings;
            same->items += listing.item.stackSize;
        }
    }
    return groups;
}

bool looksPriceFixed(const QList<ListingGroup> &groups)
{
    if (groups.size() <= 15)
        return false;
    const auto usual = std::ranges::count_if(groups, [](const ListingGroup &group) {
        if (!group.listing.price)
            return false;
        const auto &[amount, currency] = *group.listing.price;
        if (currency.contains("chaos"_L1) || currency.contains("exalted"_L1) || currency.contains("divine"_L1))
            return true;
        // Small change is usual too, but hardly anyone collects 30 of these.
        return amount < 30 && (currency == "aug"_L1 || currency == "regal"_L1 || currency == "transmute"_L1);
    });
    return usual < 5;
}

QList<ExchangeOffer> offersFor(const ExchangeResult &result, const QString &currency, int count)
{
    QList<ExchangeOffer> offers;
    for (const ExchangeOffer &offer : result.offers) {
        if (offers.size() < count && offer.pay.currency == currency)
            offers << offer;
    }
    return offers;
}

} // namespace ec
