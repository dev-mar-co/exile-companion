#pragma once

#include "services/net/httpclient.h"
#include "services/net/ratelimiter.h"
#include "services/net/timedcache.h"
#include "services/trade/itemsearchprovider.h"

namespace ec {

/// The trade site of Path of Exile 2, used without a login.
class TradeSite : public ItemSearchProvider {
    Q_OBJECT
public:
    /// A request that would have to wait for longer than this is refused, so
    /// that a price never turns up for an item the user has long left.
    static constexpr qint64 longestWait = 1'500;
    static constexpr qint64 cacheLifetime = 300'000;

    explicit TradeSite(HttpClient &http, QUrl server = QUrl(QStringLiteral("https://www.pathofexile.com")),
                       RateLimiter::Clock clock = RateLimiter::steadyClock(), QObject *parent = nullptr);

    void leagues(QObject *context, Handler<QList<League>> handler) override;
    void search(const QString &league, const QJsonObject &query, QObject *context,
                Handler<SearchResult> handler) override;
    void fetch(const QString &searchId, const QStringList &listings, QObject *context,
               Handler<QList<Listing>> handler) override;
    void exchange(const QString &league, const QJsonObject &query, QObject *context,
                  Handler<ExchangeResult> handler) override;
    void data(const QString &name, QObject *context, Handler<QByteArray> handler) override;

    [[nodiscard]] QUrl searchPage(const QString &league, const QString &searchId) const override;
    [[nodiscard]] QUrl searchPage(const QString &league, const QJsonObject &query) const override;
    [[nodiscard]] QUrl exchangePage(const QString &league, const QJsonObject &query) const override;

private:
    template<typename T>
    using Reader = Result<T> (*)(const QJsonObject &);

    /// A request that counts against a limit and whose answer is kept.
    template<typename T>
    void ask(RateLimiter &limiter, TimedCache<T> &cache, const QByteArray &key, const HttpRequest &request,
             Reader<T> reader, QObject *context, Handler<T> handler);
    /// `path` and `query` are percent-encoded.
    [[nodiscard]] QUrl url(const QByteArray &path, const QByteArray &query = {}) const;

    HttpClient &m_http;
    QUrl m_server;
    RateLimiter m_searchLimit;
    RateLimiter m_fetchLimit;
    RateLimiter m_exchangeLimit;
    TimedCache<SearchResult> m_searches;
    TimedCache<QList<Listing>> m_listings;
    TimedCache<ExchangeResult> m_exchanges;
};

} // namespace ec
