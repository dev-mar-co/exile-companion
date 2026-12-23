#include "services/trade/listinggroups.h"
#include "services/trade/tradeanswers.h"

#include <QFile>
#include <QJsonArray>
#include <QTest>
#include <QTimeZone>

using namespace Qt::StringLiterals;
using namespace ec;

class TestTradeAnswers : public QObject {
    Q_OBJECT

    static QJsonObject fixture(const QString &name)
    {
        QFile file(QStringLiteral(EC_FIXTURES "/answers/") + name);
        if (!file.open(QIODevice::ReadOnly))
            qFatal("%s", qPrintable(file.fileName()));
        HttpResponse response;
        response.status = 200;
        response.body = file.readAll();
        return tradeanswers::read(response).value();
    }
    static Listing listing(const QString &account, double amount, const QString &currency = u"exalted"_s)
    {
        Listing out;
        out.seller.account = account;
        out.price = Money{amount, currency};
        return out;
    }

private Q_SLOTS:
    void errors_data()
    {
        QTest::addColumn<int>("status");
        QTest::addColumn<QByteArray>("type");
        QTest::addColumn<QByteArray>("body");
        QTest::addColumn<QString>("code");
        const QByteArray json = "application/json";
        const QByteArray html = "text/html; charset=UTF-8";
        QTest::newRow("fine") << 200 << json << QByteArray("{}") << QString();
        QTest::newRow("limit") << 429 << json << QByteArray("{\"error\":{\"code\":3,\"message\":\"Rate limit exceeded\"}}")
                               << u"trade.rateLimited"_s;
        QTest::newRow("challenge") << 403 << html << QByteArray("<html>") << u"trade.blocked"_s;
        QTest::newRow("maintenance") << 503 << html << QByteArray("<html>") << u"trade.unavailable"_s;
        QTest::newRow("complex") << 400 << json << QByteArray("{\"error\":{\"code\":2,\"message\":\"Query is too complex\"}}")
                                 << u"trade.tooComplex"_s;
        QTest::newRow("refused") << 400 << json << QByteArray("{\"error\":{\"code\":2,\"message\":\"Invalid query\"}}")
                                 << u"trade.refused"_s;
        QTest::newRow("refused without reason") << 404 << html << QByteArray("<html>") << u"trade.refused"_s;
        QTest::newRow("not JSON") << 200 << html << QByteArray("<html>") << u"trade.badAnswer"_s;
        QTest::newRow("cut off") << 200 << json << QByteArray("{\"id\":\"a\",\"resu") << u"trade.badAnswer"_s;
    }
    void errors()
    {
        QFETCH(int, status);
        QFETCH(QByteArray, type);
        QFETCH(QByteArray, body);
        HttpResponse response;
        response.status = status;
        response.headers = {{"content-type", type}, {"retry-after", "42"}};
        response.body = body;
        const auto result = tradeanswers::read(response);
        QTEST(result ? QString() : result.error().code, "code");
        if (status == 429)
            QCOMPARE(result.error().retryAfter, 42);
    }
    void listings()
    {
        const auto result = tradeanswers::listings(fixture(u"listings.json"_s));
        QVERIFY(result);
        QCOMPARE(result.value().size(), 2); // One is null, one is gone.
        const Listing &first = result.value().first();
        QCOMPARE(first.price, (Money{15, u"exalted"_s}));
        QCOMPARE(first.fee, 80861);
        QCOMPARE(first.seller.status, Seller::Status::Offline);
        QCOMPARE(first.listed, QDateTime(QDate(2026, 6, 18), QTime(17, 37, 35), QTimeZone::UTC));
        QCOMPARE(first.item.itemLevel, 82);
        QCOMPARE(first.item.sockets, 2);
        QVERIFY(first.item.corrupted);
        QCOMPARE(first.item.properties.at(2).name, u"Elemental Damage"_s);
        QCOMPARE(first.item.properties.at(2).values, (QList<ListedProperty::Value>{{u"111-169"_s, 4}, {u"56-88"_s, 5}}));
        QCOMPARE(first.item.modifiers.size(), 3);
        QCOMPARE(first.item.modifiers.at(0).group, u"rune"_s);
        QCOMPARE(first.item.modifiers.at(1).group, u"fractured"_s);
        QCOMPARE(first.item.modifiers.at(1).text, u"Adds 111 to 169 Fire Damage"_s);
        QCOMPARE(first.item.modifiers.at(1).tiers, QStringList{u"P2"_s});
        const Listing &second = result.value().last();
        QVERIFY(!second.price);
        QCOMPARE(second.seller.status, Seller::Status::Away);
        QCOMPARE(second.item.modifiers.first().text, u"14% increased Rarity of Items found"_s);
    }
    void rollRanges()
    {
        using Ranges = QList<RollRange>;
        const auto two = Ranges{{u"41"_s, u"60"_s}, {u"15"_s, u"15"_s}};
        // Of a modifier with two lines, each gets its own.
        QCOMPARE(rangesFor(u"+47 to Accuracy Rating"_s, two), (Ranges{{u"41"_s, u"60"_s}}));
        QCOMPARE(rangesFor(u"15% increased Light Radius"_s, two), (Ranges{{u"15"_s, u"15"_s}}));
        // Not if both would do, if none does, or if there are too few.
        QVERIFY(rangesFor(u"+5 to Strength"_s, {{u"1"_s, u"9"_s}, {u"4"_s, u"6"_s}}).isEmpty());
        QVERIFY(rangesFor(u"+90 to Strength"_s, two).isEmpty());
        QVERIFY(rangesFor(u"Adds 1 to 2 Damage"_s, {{u"1"_s, u"2"_s}}).isEmpty());
        QVERIFY(rangesFor(u"Cannot be Frozen"_s, two).isEmpty());
        QCOMPARE(rangesFor(u"54% reduced Duration"_s, {{u"-55"_s, u"-51"_s}}), (Ranges{{u"51"_s, u"55"_s}}));
        QCOMPARE(rangesFor(u"Regenerate 19.5 Life"_s, {{u"18.1"_s, u"23"_s}}).size(), 1);
    }
    void exchange()
    {
        const auto result = tradeanswers::exchange(fixture(u"exchange.json"_s));
        QVERIFY(result);
        QCOMPARE(result.value().offers.size(), 3); // One lets the buyer choose.
        const auto exalted = offersFor(result.value(), u"exalted"_s, 8);
        QCOMPARE(exalted.size(), 2);
        QCOMPARE(exalted.first().unitPrice(), 195.); // 400 for 2 is 200 each.
        QCOMPARE(offersFor(result.value(), u"exalted"_s, 1).size(), 1);
        QVERIFY(offersFor(result.value(), u"divine"_s, 8).isEmpty());
    }
    void emptyResults()
    {
        const QJsonObject empty{{u"id"_s, u"a"_s}, {u"total"_s, 0}, {u"result"_s, QJsonArray()}};
        QVERIFY(tradeanswers::search(empty).value().listings.isEmpty());
        QVERIFY(tradeanswers::exchange(empty).value().offers.isEmpty());
        QCOMPARE(tradeanswers::search({}).error().code, u"trade.badAnswer"_s);
        QCOMPARE(tradeanswers::listings({}).error().code, u"trade.badAnswer"_s);
        QCOMPARE(tradeanswers::exchange({}).error().code, u"trade.badAnswer"_s);
        QCOMPARE(tradeanswers::leagues({}).error().code, u"trade.badAnswer"_s);
    }
    void leagues()
    {
        const auto result = tradeanswers::leagues(fixture(u"leagues.json"_s));
        QCOMPARE(result.value().size(), 4);
        QCOMPARE(result.value().at(2).id, u"Standard"_s);
    }
    void grouping()
    {
        const auto groups = groupListings({listing(u"a"_s, 1), listing(u"b"_s, 1), listing(u"a"_s, 2),
                                           listing(u"c"_s, 3), listing(u"d"_s, 4), listing(u"a"_s, 1),
                                           listing(u"a"_s, 5)});
        // The third is close to the first, the sixth has its price, the last is neither.
        QCOMPARE(groups.size(), 5);
        QCOMPARE(groups.first().listings, 3);
        QCOMPARE(groups.last().listing.price->amount, 5.);
    }
    void priceFixing()
    {
        QList<Listing> odd;
        for (int i = 0; i < 16; ++i)
            odd << listing(QString::number(i), 40, u"regal"_s);
        QVERIFY(looksPriceFixed(groupListings(odd)));
        QVERIFY(!looksPriceFixed(groupListings(odd.first(15)))); // Too few to tell.
        for (int i = 0; i < 5; ++i)
            odd[i].price = Money{1, u"divine"_s};
        QVERIFY(!looksPriceFixed(groupListings(odd)));
    }
};

QTEST_APPLESS_MAIN(TestTradeAnswers)
#include "tst_tradeanswers.moc"
