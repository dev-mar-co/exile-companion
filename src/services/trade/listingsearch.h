#pragma once

#include "services/trade/itemsearchprovider.h"
#include "services/trade/listinggroups.h"

#include <memory>

namespace ec {

/// One search at a time, with as many listings as it takes to judge a price.
/// Starting another one makes the answers to the former arrive in vain.
class ListingSearch : public QObject {
    Q_OBJECT
public:
    /// Loading ends once there are this many different sellers, of which some
    /// are no bulk sellers, or at the limit.
    static constexpr int wantedGroups = 10;
    static constexpr int wantedSmallGroups = 7;
    static constexpr int listingLimit = 100;

    explicit ListingSearch(ItemSearchProvider &provider, QObject *parent = nullptr);

    void start(const QString &league, const QJsonObject &query);
    /// Forgets the search and its results.
    void clear();

    [[nodiscard]] bool isRunning() const { return m_running; }
    [[nodiscard]] const SearchResult &result() const { return m_result; }
    [[nodiscard]] const QList<ListingGroup> &groups() const { return m_groups; }
    /// Set if the search failed, or stopped before it had enough. In the latter
    /// case there are listings as well.
    [[nodiscard]] const std::optional<Error> &error() const { return m_error; }

Q_SIGNALS:
    void changed();

private:
    void reset();
    void fetchNext();
    [[nodiscard]] bool hasEnough() const;
    void finish(std::optional<Error> error = std::nullopt);

    ItemSearchProvider &m_provider;
    /// Context of the current requests. Replacing it drops their answers.
    std::unique_ptr<QObject> m_run;
    bool m_running = false;
    SearchResult m_result;
    qsizetype m_requested = 0;
    QList<Listing> m_listings;
    QList<ListingGroup> m_groups;
    std::optional<Error> m_error;
};

} // namespace ec
