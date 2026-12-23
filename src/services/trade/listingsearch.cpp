#include "services/trade/listingsearch.h"

#include <QPointer>

#include <algorithm>

namespace ec {

ListingSearch::ListingSearch(ItemSearchProvider &provider, QObject *parent)
    : QObject(parent), m_provider(provider)
{
}

void ListingSearch::clear()
{
    reset();
    Q_EMIT changed();
}

void ListingSearch::reset()
{
    m_run.reset();
    m_running = false;
    m_result = {};
    m_requested = 0;
    m_listings.clear();
    m_groups.clear();
    m_error.reset();
}

void ListingSearch::start(const QString &league, const QJsonObject &query)
{
    reset();
    m_run = std::make_unique<QObject>();
    m_running = true;
    const QPointer run(m_run.get());
    Q_EMIT changed();
    if (!run)
        return;
    m_provider.search(league, query, m_run.get(), [this](const Result<SearchResult> &result) {
        if (!result) {
            finish(result.error());
            return;
        }
        m_result = result.value();
        fetchNext();
    });
}

void ListingSearch::fetchNext()
{
    const QStringList next = m_result.listings.mid(m_requested, ItemSearchProvider::fetchLimit);
    if (next.isEmpty() || m_requested >= listingLimit || hasEnough()) {
        finish();
        return;
    }
    m_requested += next.size();
    m_provider.fetch(m_result.id, next, m_run.get(), [this](const Result<QList<Listing>> &result) {
        if (!result) {
            finish(result.error());
            return;
        }
        m_listings += result.value();
        m_groups = groupListings(m_listings);
        // Whoever listens may start another search, which this one must not touch.
        const QPointer run(m_run.get());
        Q_EMIT changed();
        if (run)
            fetchNext();
    });
}

bool ListingSearch::hasEnough() const
{
    const auto small = std::ranges::count_if(m_groups, [](const ListingGroup &group) { return group.listings <= 2; });
    return m_groups.size() >= wantedGroups && small >= wantedSmallGroups;
}

void ListingSearch::finish(std::optional<Error> error)
{
    m_running = false;
    m_error = std::move(error);
    Q_EMIT changed();
}

} // namespace ec
