#pragma once

#include "services/trade/itemsearchprovider.h"

#include <QHash>

#include <memory>
#include <optional>

namespace ec {

/// Offers for goods that are all alike, by the currency they ask for. One
/// request covers the usual currencies; another is made only for a currency
/// that the first answer left out.
class BulkSearch : public QObject {
    Q_OBJECT
public:
    /// Offers the site sends at most, over all currencies.
    static constexpr int answerLimit = 100;
    static constexpr int shownOffers = 8;

    struct Request {
        QString league;
        /// What is wanted, as a trade tag.
        QString tag;
        /// `online` or `any`.
        QString status;
        std::optional<int> minimum = std::nullopt;
    };
    struct Offers {
        QString currency;
        QList<ExchangeOffer> offers;
        /// How many there are, or at least how many if `complete` is false.
        int count = 0;
        bool complete = true;
    };

    explicit BulkSearch(ItemSearchProvider &provider, QObject *parent = nullptr);

    void start(const Request &request);
    void clear();
    /// Asks for the offers in this currency, if the first answer had too few of
    /// them although there are more.
    void complete(const QString &currency);

    [[nodiscard]] bool isRunning() const { return m_running; }
    /// One for each currency to pay with, or empty before the answer.
    [[nodiscard]] const QList<Offers> &offers() const { return m_offers; }
    [[nodiscard]] const std::optional<Error> &error() const { return m_error; }

    /// Currencies to pay with. Nobody pays for a currency with itself.
    [[nodiscard]] static QStringList payWith(const QString &tag);

Q_SIGNALS:
    void changed();

private:
    void reset();
    void ask(const QStringList &currencies);

    ItemSearchProvider &m_provider;
    std::unique_ptr<QObject> m_run;
    Request m_request;
    bool m_running = false;
    QList<Offers> m_offers;
    std::optional<Error> m_error;
};

} // namespace ec
