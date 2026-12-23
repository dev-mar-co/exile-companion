#include "faketrade.h"

#include "services/trade/bulksearch.h"
#include "services/trade/tradesite.h"

#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ec;

class TestBulkSearch : public QObject {
    Q_OBJECT
    std::unique_ptr<FakeTrade> m_trade;
    HttpClient m_http{u"Test"_s};
    std::unique_ptr<TradeSite> m_site;
    std::unique_ptr<BulkSearch> m_search;

    void run(const BulkSearch::Request &request)
    {
        m_search->start(request);
        QVERIFY(m_search->isRunning());
        QTRY_VERIFY(!m_search->isRunning());
    }
    static QStringList have(const QJsonObject &query) { return query[u"have"].toVariant().toStringList(); }

private Q_SLOTS:
    void init()
    {
        m_trade = std::make_unique<FakeTrade>();
        m_site = std::make_unique<TradeSite>(m_http, m_trade->url());
        m_search = std::make_unique<BulkSearch>(*m_site);
    }
    void cleanup()
    {
        m_search.reset();
        m_site.reset();
        m_trade.reset();
    }

    void oneRequestForAllCurrencies()
    {
        run({u"Standard"_s, u"regal"_s, u"online"_s, 20});
        const QJsonObject query = m_trade->lastQuery("exchange");
        QCOMPARE(have(query), (QStringList{u"exalted"_s, u"divine"_s, u"chaos"_s}));
        QCOMPARE(query[u"want"].toArray().first().toString(), u"regal"_s);
        QCOMPARE(query[u"minimum"].toInt(), 20);
        QCOMPARE(m_search->offers().size(), 3);
        const BulkSearch::Offers &exalted = m_search->offers().at(0);
        QCOMPARE(exalted.count, 12);
        QCOMPARE(exalted.offers.size(), BulkSearch::shownOffers);
        QVERIFY(exalted.offers.at(0).unitPrice() <= exalted.offers.at(7).unitPrice());
        QVERIFY(exalted.complete);
        QCOMPARE(m_search->offers().at(2).count, 0); // Nobody asks for chaos.
        m_search->complete(u"chaos"_s);
        QVERIFY(!m_search->isRunning()); // The answer was all there is.
        QCOMPARE(m_trade->to("exchange").size(), 1);
    }
    void asksAgainOnlyForWhatIsMissing()
    {
        m_trade->offers = {{u"exalted"_s, 90}, {u"divine"_s, 2}};
        m_trade->offerTotal = 400;
        run({u"Standard"_s, u"regal"_s, u"online"_s});
        QVERIFY(!m_search->offers().at(1).complete);
        m_search->complete(u"exalted"_s);
        QVERIFY(!m_search->isRunning()); // There are enough of them to show.

        m_trade->offers[u"divine"_s] = 30;
        m_search->complete(u"divine"_s);
        QVERIFY(m_search->isRunning());
        QCOMPARE(m_search->offers().size(), 3); // The others stay meanwhile.
        QTRY_VERIFY(!m_search->isRunning());
        QCOMPARE(have(m_trade->lastQuery("exchange")), QStringList{u"divine"_s});
        QCOMPARE(m_search->offers().at(1).count, 30);
        QVERIFY(m_search->offers().at(1).complete);
        QCOMPARE(m_search->offers().at(0).count, 90);
    }
    void nobodyPaysWithTheSame()
    {
        run({u"Standard"_s, u"divine"_s, u"online"_s});
        QCOMPARE(have(m_trade->lastQuery("exchange")), (QStringList{u"exalted"_s, u"chaos"_s}));
    }
    void clearDropsTheAnswer()
    {
        m_search->start({u"Standard"_s, u"regal"_s, u"online"_s});
        m_search->clear();
        QTRY_COMPARE(m_trade->server.requests.size(), 1);
        QTest::qWait(50);
        QVERIFY(m_search->offers().isEmpty());
        QVERIFY(!m_search->isRunning());
    }
    void failure()
    {
        m_trade->status = 503;
        run({u"Standard"_s, u"regal"_s, u"online"_s});
        QCOMPARE(m_search->error()->code, u"trade.unavailable"_s);
        QVERIFY(m_search->offers().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestBulkSearch)
#include "tst_bulksearch.moc"
