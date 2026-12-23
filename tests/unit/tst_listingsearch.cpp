#include "services/trade/listingsearch.h"

#include <QSignalSpy>
#include <QTest>
#include <QTimer>

using namespace Qt::StringLiterals;
using namespace ec;

/// Answers from memory, each a moment later.
class FakeProvider : public ItemSearchProvider {
public:
    int results = 100;
    /// Sellers repeat after this many listings.
    int sellers = 1000;
    std::optional<Error> searchError;
    int fetchesUntilError = -1;
    QList<QStringList> fetched;

    void search(const QString &league, const QJsonObject &, QObject *context, Handler<SearchResult> handler) override
    {
        Result<SearchResult> result = SearchResult{league, results, {}};
        if (searchError) {
            result = *searchError;
        } else {
            SearchResult found{league, results, {}};
            for (int i = 0; i < results; ++i)
                found.listings << league + QString::number(i);
            result = found;
        }
        QTimer::singleShot(1, context, [=] { handler(result); });
    }
    void fetch(const QString &, const QStringList &ids, QObject *context, Handler<QList<Listing>> handler) override
    {
        QList<Listing> listings;
        for (const QString &id : ids) {
            Listing listing;
            listing.id = id;
            listing.seller.account = QString::number(id.mid(1).toInt() % sellers);
            listing.price = Money{1, u"exalted"_s};
            listings << listing;
        }
        fetched << ids;
        const bool fails = fetchesUntilError >= 0 && fetched.size() > fetchesUntilError;
        const Result<QList<Listing>> result =
            fails ? Result<QList<Listing>>(Error{u"trade.rateLimited"_s, {}}) : Result(listings);
        QTimer::singleShot(1, context, [=] { handler(result); });
    }
    void leagues(QObject *, Handler<QList<League>>) override {}
    void exchange(const QString &, const QJsonObject &, QObject *, Handler<ExchangeResult>) override {}
    void data(const QString &, QObject *, Handler<QByteArray>) override {}
    [[nodiscard]] QUrl searchPage(const QString &, const QString &) const override { return {}; }
    [[nodiscard]] QUrl searchPage(const QString &, const QJsonObject &) const override { return {}; }
    [[nodiscard]] QUrl exchangePage(const QString &, const QJsonObject &) const override { return {}; }
};

class TestListingSearch : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void stopsWhenItHasEnough()
    {
        FakeProvider provider;
        ListingSearch search(provider);
        search.start(u"A"_s, {});
        QVERIFY(search.isRunning());
        QTRY_VERIFY(!search.isRunning());
        QCOMPARE(provider.fetched.size(), 1);
        QCOMPARE(search.groups().size(), 10);
        QCOMPARE(search.result().total, 100);
        QVERIFY(!search.error());
    }
    void goesOnWhileFewSellersDominate()
    {
        FakeProvider provider;
        provider.results = 150;
        provider.sellers = 2;
        ListingSearch search(provider);
        search.start(u"A"_s, {});
        QTRY_VERIFY(!search.isRunning());
        QCOMPARE(provider.fetched.size(), 10); // The limit of 100 listings.
        QCOMPARE(search.groups().size(), 2);
        QCOMPARE(search.groups().first().listings, 50);
    }
    void fewResults()
    {
        FakeProvider provider;
        provider.results = 13;
        provider.sellers = 5;
        ListingSearch search(provider);
        search.start(u"A"_s, {});
        QTRY_VERIFY(!search.isRunning());
        QCOMPARE(provider.fetched.size(), 2);
        QCOMPARE(provider.fetched.last().size(), 3);
        provider.results = 0;
        search.start(u"B"_s, {});
        QTRY_VERIFY(!search.isRunning());
        QCOMPARE(provider.fetched.size(), 2);
        QVERIFY(search.groups().isEmpty() && !search.error());
    }
    void failures()
    {
        FakeProvider provider;
        provider.searchError = Error{u"trade.blocked"_s, {}};
        ListingSearch search(provider);
        search.start(u"A"_s, {});
        QTRY_VERIFY(!search.isRunning());
        QCOMPARE(search.error()->code, u"trade.blocked"_s);
        // What has arrived before a failure stays.
        provider.searchError.reset();
        provider.sellers = 2;
        provider.fetchesUntilError = 2;
        search.start(u"A"_s, {});
        QTRY_VERIFY(!search.isRunning());
        QCOMPARE(search.error()->code, u"trade.rateLimited"_s);
        QCOMPARE(search.groups().first().listings, 10);
    }
    void onlyTheLastSearchCounts()
    {
        FakeProvider provider;
        ListingSearch search(provider);
        search.start(u"A"_s, {});
        search.start(u"B"_s, {});
        QTRY_VERIFY(!search.isRunning());
        QTest::qWait(20);
        QCOMPARE(search.result().id, u"B"_s);
        for (const QStringList &ids : provider.fetched)
            QVERIFY(ids.first().startsWith(u'B'));
    }
    void restartFromWithinTheSignal()
    {
        FakeProvider provider;
        provider.sellers = 2;
        ListingSearch search(provider);
        bool restarted = false;
        bool endedEarly = false;
        connect(&search, &ListingSearch::changed, this, [&] {
            endedEarly |= restarted && !search.isRunning() && search.groups().isEmpty();
            if (!restarted && !search.groups().isEmpty()) {
                restarted = true;
                provider.sellers = 1000;
                search.start(u"B"_s, {});
            }
        });
        search.start(u"A"_s, {});
        QTRY_VERIFY(restarted && !search.isRunning());
        QCOMPARE(search.result().id, u"B"_s);
        QVERIFY(!endedEarly);
        QCOMPARE(search.groups().size(), 10);
        QCOMPARE(provider.fetched.size(), 2); // One each.
    }
    void clear()
    {
        FakeProvider provider;
        ListingSearch search(provider);
        search.start(u"A"_s, {});
        search.clear();
        QTest::qWait(20);
        QVERIFY(!search.isRunning() && search.groups().isEmpty() && provider.fetched.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestListingSearch)
#include "tst_listingsearch.moc"
