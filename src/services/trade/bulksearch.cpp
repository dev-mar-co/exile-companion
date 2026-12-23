#include "services/trade/bulksearch.h"

#include "core/pricing/tradequery.h"
#include "services/trade/listinggroups.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ec {

BulkSearch::BulkSearch(ItemSearchProvider &provider, QObject *parent) : QObject(parent), m_provider(provider) {}

QStringList BulkSearch::payWith(const QString &tag)
{
    QStringList currencies{u"exalted"_s, u"divine"_s, u"chaos"_s};
    currencies.removeAll(tag);
    return currencies;
}

void BulkSearch::reset()
{
    m_run.reset();
    m_running = false;
    m_offers.clear();
    m_error.reset();
}

void BulkSearch::clear()
{
    reset();
    Q_EMIT changed();
}

void BulkSearch::start(const Request &request)
{
    reset();
    m_request = request;
    ask(payWith(request.tag));
}

void BulkSearch::complete(const QString &currency)
{
    const auto known = std::ranges::find(m_offers, currency, &Offers::currency);
    if (m_running || known == m_offers.end() || known->complete || known->offers.size() >= shownOffers)
        return;
    ask({currency});
}

void BulkSearch::ask(const QStringList &currencies)
{
    m_run = std::make_unique<QObject>();
    m_running = true;
    m_error.reset();
    const QJsonObject query = makeExchangeQuery(m_request.tag, currencies, m_request.status, m_request.minimum);
    m_provider.exchange(m_request.league, query, m_run.get(),
                        [this, currencies](const Result<ExchangeResult> &result) {
        m_running = false;
        if (!result) {
            m_error = result.error();
            Q_EMIT changed();
            return;
        }
        const ExchangeResult &answer = result.value();
        for (const QString &currency : currencies) {
            Offers found;
            found.currency = currency;
            found.offers = offersFor(answer, currency, shownOffers);
            found.count = int(std::ranges::count_if(answer.offers, [&](const ExchangeOffer &offer) {
                return offer.pay.currency == currency;
            }));
            // With a single currency, the total of the site is about that one.
            found.complete = currencies.size() == 1 || answer.total <= answerLimit;
            if (currencies.size() == 1)
                found.count = std::max(found.count, answer.total);
            const auto known = std::ranges::find(m_offers, currency, &Offers::currency);
            if (known == m_offers.end())
                m_offers << found;
            else
                *known = found;
        }
        Q_EMIT changed();
    });
    Q_EMIT changed();
}

} // namespace ec
