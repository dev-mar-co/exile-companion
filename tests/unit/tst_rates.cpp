#include "services/rates/ratesprovider.h"
#include "testserver.h"

#include <QFile>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ec;

class TestRates : public QObject {
    Q_OBJECT

    static QByteArray overview()
    {
        QFile file(QStringLiteral(EC_FIXTURES "/answers/ninja-currency.json"));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

private Q_SLOTS:
    void conversion()
    {
        const auto rates = ExchangeRates::fromNinja(overview());
        QVERIFY(rates);
        QCOMPARE(rates.value().convert(2, u"divine"_s, u"exalted"_s), 390.);
        QCOMPARE(rates.value().convert(390, u"exalted"_s, u"divine"_s), 2.);
        QCOMPARE(rates.value().convert(1, u"alch"_s, u"divine"_s), 0.005109);
        QCOMPARE(rates.value().convert(7, u"mirror"_s, u"mirror"_s), 7.);
        QVERIFY(!rates.value().convert(1, u"mirror"_s, u"divine"_s)); // Unknown here.
        QVERIFY(!ExchangeRates::fromNinja("{}"));
        QVERIFY(!ExchangeRates::fromNinja("<html>"));
    }
    void requests()
    {
        qint64 now = 0;
        TestServer server;
        server.answer = [](const auto &) { return TestServer::Answer{.body = overview()}; };
        HttpClient http(u"test"_s);
        NinjaRates rates(http, server.url(), [&] { return now; });
        rates.request({});
        rates.request(u"My League"_s);
        QTRY_VERIFY(!rates.rates().isEmpty());
        QCOMPARE(server.requests.first().target,
                 "/poe2/api/economy/exchange/current/overview?league=My%20League&type=Currency");
        rates.request(u"My League"_s);
        now += NinjaRates::lifetime;

        // Old rates are better than none, but not those of another league.
        server.answer = [](const auto &) { return TestServer::Answer{.status = 500}; };
        rates.request(u"My League"_s);
        QTRY_VERIFY(rates.error());
        QCOMPARE(server.requests.size(), 2);
        QVERIFY(!rates.rates().isEmpty());
        rates.request(u"Standard"_s);
        QVERIFY(rates.rates().isEmpty());
        QTRY_VERIFY(rates.error());
        rates.request(u"Standard"_s); // Not again at once.
        QTest::qWait(30);
        QCOMPARE(server.requests.size(), 3);
        now += NinjaRates::retryAfter;
        rates.request(u"Standard"_s);
        QTRY_COMPARE(server.requests.size(), 4);
    }
};

QTEST_GUILESS_MAIN(TestRates)
#include "tst_rates.moc"
