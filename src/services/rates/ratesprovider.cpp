#include "services/rates/ratesprovider.h"

#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lcRates, "ec.rates")

using namespace Qt::StringLiterals;

namespace ec {

NinjaRates::NinjaRates(HttpClient &http, QUrl server, RateLimiter::Clock clock, QObject *parent)
    : RatesProvider(parent), m_http(http), m_server(std::move(server)), m_clock(std::move(clock))
{
}

void NinjaRates::request(const QString &league)
{
    const bool sameLeague = league == m_league;
    if (league.isEmpty() || (sameLeague && m_clock() < m_nextRequest))
        return;
    if (!sameLeague) {
        // The rates of another league would be plainly wrong.
        m_league = league;
        m_rates = {};
        m_error.reset();
        Q_EMIT changed();
    }
    m_nextRequest = m_clock() + retryAfter;

    QUrl url = m_server;
    url.setPath(u"/poe2/api/economy/exchange/current/overview"_s);
    url.setQuery(u"league="_s + QString::fromLatin1(QUrl::toPercentEncoding(league)) + u"&type=Currency"_s);
    m_http.send({url}, this, [this, league](const HttpResponse &response) {
        if (league != m_league)
            return;
        const auto result = response.failure == HttpResponse::Failure::None && response.status == 200
            ? ExchangeRates::fromNinja(response.body)
            : Result<ExchangeRates>(Error{u"rates.unavailable"_s,
                                          u"HTTP %1 %2"_s.arg(response.status).arg(response.failureText)});
        if (result) {
            m_rates = result.value();
            m_error.reset();
            m_nextRequest = m_clock() + lifetime;
        } else {
            m_error = result.error();
            qCWarning(lcRates).noquote() << m_error->code << m_error->detail;
        }
        Q_EMIT changed();
    });
}

} // namespace ec
