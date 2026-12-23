#include "services/net/ratelimiter.h"
#include "services/net/timedcache.h"

#include <QTest>

using namespace ec;

class TestRateLimiter : public QObject {
    Q_OBJECT

    qint64 m_now = 1'000'000;
    RateLimiter::Clock clock()
    {
        return [this] { return m_now; };
    }
    static QHash<QByteArray, QByteArray> headers(const QByteArray &limits, const QByteArray &states)
    {
        return {{"x-rate-limit-rules", "Ip"}, {"x-rate-limit-ip", limits}, {"x-rate-limit-ip-state", states}};
    }

private Q_SLOTS:
    void carefulUntilTheLimitsAreKnown()
    {
        RateLimiter limiter(clock());
        QCOMPARE(limiter.reserve(), 0);
        QCOMPARE(limiter.waitTime(), 7'000); // 5 s and the margin of 2 s.
        m_now += 7'000;
        QCOMPARE(limiter.waitTime(), 0);
    }
    void adoptsTheLimitsOfTheServer()
    {
        RateLimiter limiter(clock());
        limiter.reserve();
        limiter.update(headers("3:10:60,5:60:300", "1:10:0,1:60:0"));
        QCOMPARE(limiter.reserve(), 0);
        QCOMPARE(limiter.reserve(), 0);
        QCOMPARE(limiter.waitTime(), 12'000);
        m_now += 12'000;
        QCOMPARE(limiter.reserve(), 0);
        QCOMPARE(limiter.reserve(), 0);
        // Now the second rule is used up, whose first call goes after 62 s.
        QCOMPARE(limiter.waitTime(), 50'000);
    }
    void callsElsewhereCount()
    {
        RateLimiter limiter(clock());
        limiter.reserve();
        limiter.update(headers("5:10:60", "5:10:0")); // Four of them from a browser.
        QCOMPARE(limiter.waitTime(), 12'000);
        // The state of the server never frees what we have counted ourselves.
        limiter.update(headers("5:10:60", "0:10:0"));
        QCOMPARE(limiter.waitTime(), 12'000);
    }
    void penalties()
    {
        RateLimiter limiter(clock());
        limiter.update(headers("5:10:60", "6:10:60"));
        QCOMPARE(limiter.waitTime(), 60'000);
        RateLimiter other(clock());
        other.update({{"retry-after", "30"}});
        QCOMPARE(other.waitTime(), 30'000);
    }
    void severalPolicies()
    {
        RateLimiter limiter(clock());
        limiter.update({{"x-rate-limit-rules", "Account,Ip"},
                        {"x-rate-limit-account", "1:5:10"},
                        {"x-rate-limit-account-state", "1:5:0"},
                        {"x-rate-limit-ip", "8:10:60"},
                        {"x-rate-limit-ip-state", "1:10:0"}});
        QCOMPARE(limiter.waitTime(), 7'000);
    }
    void brokenHeadersChangeNothing_data()
    {
        QTest::addColumn<QByteArray>("limits");
        for (const char *limits : {"", "5", "a:b:c", "5:0:60", "-1:10:60", "5:10:60,", "0:10:60"})
            QTest::newRow(limits) << QByteArray(limits);
    }
    void brokenHeadersChangeNothing()
    {
        QFETCH(QByteArray, limits);
        RateLimiter limiter(clock());
        limiter.reserve();
        limiter.update(headers(limits, "1:10:0"));
        QCOMPARE(limiter.waitTime(), 7'000);
    }
    /// Plays a client that calls whenever it may against a server that counts.
    void neverExceedsTheLimits()
    {
        RateLimiter limiter(clock());
        QList<qint64> calls;
        const auto within = [&](qint64 seconds) {
            return std::ranges::count_if(calls, [&](qint64 t) { return t > m_now - seconds * 1'000; });
        };
        for (int i = 0; i < 400; ++i) {
            m_now += limiter.reserve();
            calls << m_now;
            QVERIFY(within(10) <= 5);
            QVERIFY(within(60) <= 15);
            QVERIFY(within(300) <= 30);
            m_now += 150;
            limiter.update(headers("5:10:60,15:60:300,30:300:1800",
                                   QByteArray::number(within(10)) + ":10:0," + QByteArray::number(within(60))
                                       + ":60:0," + QByteArray::number(within(300)) + ":300:0"));
        }
    }
    void cache()
    {
        TimedCache<int> cache(1'000, clock());
        cache.insert("a", 1);
        QCOMPARE(cache.find("a"), 1);
        QVERIFY(!cache.find("b"));
        m_now += 1'000;
        QVERIFY(!cache.find("a"));
        cache.insert("b", 2);
        QCOMPARE(cache.size(), 1); // "a" is gone for good.
    }
};

QTEST_APPLESS_MAIN(TestRateLimiter)
#include "tst_ratelimiter.moc"
