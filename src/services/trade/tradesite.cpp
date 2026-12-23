#include "services/trade/tradesite.h"

#include "services/trade/tradeanswers.h"

#include <QJsonDocument>
#include <QPointer>
#include <QTimer>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

QByteArray encoded(const QString &text) { return QUrl::toPercentEncoding(text); }
QByteArray compact(const QJsonObject &json) { return QJsonDocument(json).toJson(QJsonDocument::Compact); }

Error tooSoon(qint64 wait)
{
    Error error{u"trade.rateLimited"_s, u"own limit"_s};
    error.retryAfter = int((wait + 999) / 1'000);
    return error;
}

/// Hands over a result that is there already. Handlers are never called from
/// within the request, which callers could hardly be ready for.
template<typename T>
void later(QObject *context, const ItemSearchProvider::Handler<T> &handler, const Result<T> &result)
{
    QTimer::singleShot(0, context, [handler, result] { handler(result); });
}

} // namespace

TradeSite::TradeSite(HttpClient &http, QUrl server, RateLimiter::Clock clock, QObject *parent)
    : ItemSearchProvider(parent)
    , m_http(http)
    , m_server(std::move(server))
    , m_searchLimit(clock)
    , m_fetchLimit(clock)
    , m_exchangeLimit(clock)
    , m_searches(cacheLifetime, clock)
    , m_listings(cacheLifetime, clock)
    , m_exchanges(cacheLifetime, clock)
{
}

QUrl TradeSite::url(const QByteArray &path, const QByteArray &query) const
{
    QUrl url = m_server;
    url.setPath(QString::fromLatin1(path), QUrl::TolerantMode);
    if (!query.isEmpty())
        url.setQuery(QString::fromLatin1(query), QUrl::TolerantMode);
    return url;
}

template<typename T>
void TradeSite::ask(RateLimiter &limiter, TimedCache<T> &cache, const QByteArray &key, const HttpRequest &request,
                    Reader<T> reader, QObject *context, Handler<T> handler)
{
    if (const auto known = cache.find(key)) {
        later<T>(context, handler, *known);
        return;
    }
    if (const qint64 wait = limiter.waitTime(); wait >= longestWait) {
        later<T>(context, handler, tooSoon(wait));
        return;
    }
    // The answer is of use to the limits and the cache even if nobody waits for
    // it any more, hence `this` as the context of the request.
    QTimer::singleShot(limiter.reserve(), this,
                       [this, &limiter, &cache, key, request, reader, context = QPointer(context), handler] {
        m_http.send(request, this, [&limiter, &cache, key, reader, context, handler](const HttpResponse &response) {
            limiter.update(response.headers);
            const auto answer = tradeanswers::read(response);
            const Result<T> result = answer ? reader(answer.value()) : Result<T>(answer.error());
            if (result)
                cache.insert(key, result.value());
            if (context)
                handler(result);
        });
    });
}

void TradeSite::leagues(QObject *context, Handler<QList<League>> handler)
{
    m_http.send({url("/api/trade2/data/leagues")}, context, [handler](const HttpResponse &response) {
        const auto answer = tradeanswers::read(response);
        handler(answer ? tradeanswers::leagues(answer.value()) : Result<QList<League>>(answer.error()));
    });
}

void TradeSite::data(const QString &name, QObject *context, Handler<QByteArray> handler)
{
    m_http.send({url("/api/trade2/data/" + encoded(name))}, context, [handler](const HttpResponse &response) {
        const auto answer = tradeanswers::read(response);
        handler(answer ? Result<QByteArray>(response.body) : Result<QByteArray>(answer.error()));
    });
}

void TradeSite::search(const QString &league, const QJsonObject &query, QObject *context,
                       Handler<SearchResult> handler)
{
    const QByteArray body = compact(query);
    const QByteArray key = league.toUtf8() + '\n' + body;
    // A search is of no use if its listings cannot be fetched.
    if (const qint64 wait = m_fetchLimit.waitTime(); wait >= longestWait && !m_searches.find(key)) {
        later<SearchResult>(context, handler, tooSoon(wait));
        return;
    }
    ask<SearchResult>(m_searchLimit, m_searches, key, {url("/api/trade2/search/" + encoded(league)), body},
                      &tradeanswers::search, context, std::move(handler));
}

void TradeSite::fetch(const QString &searchId, const QStringList &listings, QObject *context,
                      Handler<QList<Listing>> handler)
{
    Q_ASSERT(!listings.isEmpty() && listings.size() <= fetchLimit);
    QByteArrayList ids;
    for (const QString &id : listings)
        ids << encoded(id);
    const QByteArray key = ids.join(',');
    ask<QList<Listing>>(m_fetchLimit, m_listings, key,
                        {url("/api/trade2/fetch/" + key, "query=" + encoded(searchId))},
                        &tradeanswers::listings, context, std::move(handler));
}

void TradeSite::exchange(const QString &league, const QJsonObject &query, QObject *context,
                         Handler<ExchangeResult> handler)
{
    const QByteArray body = compact(query);
    ask<ExchangeResult>(m_exchangeLimit, m_exchanges, league.toUtf8() + '\n' + body,
                        {url("/api/trade2/exchange/" + encoded(league)), body},
                        &tradeanswers::exchange, context, std::move(handler));
}

QUrl TradeSite::searchPage(const QString &league, const QString &searchId) const
{
    return url("/trade2/search/poe2/" + encoded(league) + '/' + encoded(searchId));
}

QUrl TradeSite::searchPage(const QString &league, const QJsonObject &query) const
{
    return url("/trade2/search/poe2/" + encoded(league), "q=" + encoded(QString::fromUtf8(compact(query))));
}

QUrl TradeSite::exchangePage(const QString &league, const QJsonObject &query) const
{
    // The page wants the bare query under a name of its own.
    const QJsonObject page{{u"exchange"_s, query.value("query"_L1)}};
    return url("/trade2/exchange/poe2/" + encoded(league), "q=" + encoded(QString::fromUtf8(compact(page))));
}

} // namespace ec
