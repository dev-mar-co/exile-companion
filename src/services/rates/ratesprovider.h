#pragma once

#include "services/net/httpclient.h"
#include "services/net/ratelimiter.h"
#include "services/rates/exchangerates.h"

namespace ec {

/// Source of the exchange rates. Without them, prices show in the currency they
/// are listed in.
class RatesProvider : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    /// Asks for the rates of this league, unless they are recent. Called for each
    /// price check, so nothing is downloaded while nobody looks at prices.
    virtual void request(const QString &league) = 0;

    /// Empty until they arrive, and after the league changed.
    [[nodiscard]] const ExchangeRates &rates() const { return m_rates; }
    [[nodiscard]] const std::optional<Error> &error() const { return m_error; }

Q_SIGNALS:
    void changed();

protected:
    ExchangeRates m_rates;
    std::optional<Error> m_error;
};

class NinjaRates : public RatesProvider {
    Q_OBJECT
public:
    static constexpr qint64 lifetime = 30 * 60'000;
    static constexpr qint64 retryAfter = 4 * 60'000;

    explicit NinjaRates(HttpClient &http, QUrl server = QUrl(QStringLiteral("https://poe.ninja")),
                        RateLimiter::Clock clock = RateLimiter::steadyClock(), QObject *parent = nullptr);

    void request(const QString &league) override;

private:
    HttpClient &m_http;
    QUrl m_server;
    RateLimiter::Clock m_clock;
    QString m_league;
    qint64 m_nextRequest = 0;
};

} // namespace ec
