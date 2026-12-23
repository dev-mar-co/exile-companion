#include "services/trade/leaguelist.h"
#include "services/trade/livedatastore.h"
#include "services/trade/tradesite.h"
#include "testserver.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ec;

class TestTradeSite : public QObject {
    Q_OBJECT

    qint64 m_now = 0;
    HttpClient m_http{u"ExileCompanion/test"_s};
    std::unique_ptr<TestServer> m_server;
    std::unique_ptr<TradeSite> m_site;

    static constexpr auto searchAnswer = R"({"id":"S1","total":2,"result":["a1","a2"]})";
    static QByteArray fixture(const QString &name)
    {
        QFile file(QStringLiteral(EC_FIXTURES "/answers/") + name);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    template<typename T>
    static bool wait(const std::optional<Result<T>> &result)
    {
        return QTest::qWaitFor([&] { return result.has_value(); });
    }
    std::optional<Result<SearchResult>> search(const QString &league, const QJsonObject &query = {})
    {
        std::optional<Result<SearchResult>> out;
        QObject context;
        m_site->search(league, query, &context, [&](const Result<SearchResult> &result) { out = result; });
        (void)wait(out);
        return out;
    }

private Q_SLOTS:
    void init()
    {
        m_now = 0;
        m_http.setTimeout(std::chrono::seconds(5));
        m_server = std::make_unique<TestServer>();
        m_site = std::make_unique<TradeSite>(m_http, m_server->url(), [this] { return m_now; });
    }
    void requests()
    {
        m_server->answer = [](const TestServer::Request &request) {
            return TestServer::Answer{.body = request.method == "POST" ? searchAnswer : R"({"result":[]})"};
        };
        const auto result = search(u"HC League, 100%"_s, {{u"a"_s, 1}});
        QVERIFY(result && *result);
        QCOMPARE(result->value().listings.size(), 2);
        const auto post = m_server->requests.first();
        QCOMPARE(post.target, "/api/trade2/search/HC%20League%2C%20100%25");
        QCOMPARE(post.body, R"({"a":1})");
        QCOMPARE(post.headers.value("content-type"), "application/json");
        QCOMPARE(post.headers.value("user-agent"), "ExileCompanion/test");
        QVERIFY(!post.headers.contains("cookie"));

        std::optional<Result<QList<Listing>>> listings;
        m_site->fetch(u"S1"_s, {u"a1"_s, u"a2"_s}, this, [&](const auto &r) { listings = r; });
        QVERIFY(wait(listings) && *listings);
        QCOMPARE(m_server->requests.last().target, "/api/trade2/fetch/a1,a2?query=S1");
    }
    void answersAreKept()
    {
        m_server->answer = [](const auto &) { return TestServer::Answer{.body = searchAnswer}; };
        QVERIFY(*search(u"A"_s));
        // At once, although the limit would not allow another request.
        QVERIFY(*search(u"A"_s));
        QCOMPARE(m_server->requests.size(), 1);
        m_now += TradeSite::cacheLifetime;
        QVERIFY(*search(u"A"_s));
        QCOMPARE(m_server->requests.size(), 2);
    }
    void refusesInsteadOfWaiting()
    {
        m_server->answer = [](const auto &) { return TestServer::Answer{.body = searchAnswer}; };
        QVERIFY(*search(u"A"_s));
        const auto refused = search(u"B"_s);
        QVERIFY(refused && !*refused);
        QCOMPARE(refused->error().code, u"trade.rateLimited"_s);
        QCOMPARE(refused->error().retryAfter, 7);
        QCOMPARE(m_server->requests.size(), 1);
    }
    void limitOfTheServer()
    {
        m_server->answer = [](const auto &) {
            return TestServer::Answer{.status = 429, .headers = {{"Retry-After", "60"}}};
        };
        QCOMPARE(search(u"A"_s)->error().retryAfter, 60);
        m_now += 30'000;
        QCOMPARE(search(u"A"_s)->error().retryAfter, 30);
        QCOMPARE(m_server->requests.size(), 1); // Not a single call during the penalty.
    }
    void timeout()
    {
        m_http.setTimeout(std::chrono::milliseconds(50));
        m_server->answer = [](const auto &) { return TestServer::Answer{.silent = true}; };
        QCOMPARE(search(u"A"_s)->error().code, u"network.timeout"_s);
    }
    void noConnection()
    {
        m_server->close();
        QCOMPARE(search(u"A"_s)->error().code, u"network.failed"_s);
    }
    void nobodyWaits()
    {
        m_server->answer = [](const auto &) { return TestServer::Answer{.body = searchAnswer}; };
        bool called = false;
        auto context = std::make_unique<QObject>();
        m_site->search(u"A"_s, {}, context.get(), [&](const auto &) { called = true; });
        context.reset();
        QTRY_COMPARE(m_server->requests.size(), 1);
        QTest::qWait(50);
        QVERIFY(!called);
        QVERIFY(*search(u"A"_s)); // The answer was not in vain.
        QCOMPARE(m_server->requests.size(), 1);
    }
    void pages()
    {
        const TradeSite site(m_http);
        QCOMPARE(site.searchPage(u"My League"_s, u"abc"_s).toEncoded(),
                 "https://www.pathofexile.com/trade2/search/poe2/My%20League/abc");
        const QUrl page = site.searchPage(u"Standard"_s, QJsonObject{{u"a"_s, u"1 & 2"_s}});
        QCOMPARE(page.toEncoded(),
                 "https://www.pathofexile.com/trade2/search/poe2/Standard?q=%7B%22a%22%3A%221%20%26%202%22%7D");
        QCOMPARE(site.exchangePage(u"Standard"_s, QJsonObject{{u"engine"_s, u"new"_s}, {u"query"_s, 1}}).toEncoded(),
                 "https://www.pathofexile.com/trade2/exchange/poe2/Standard?q=%7B%22exchange%22%3A1%7D");
    }

    void leagueIsNeverGuessed()
    {
        QTemporaryDir directory;
        Settings settings(directory.filePath(u"settings.json"_s));
        LeagueList list(*m_site, settings);
        QVERIFY(list.needsChoice());
        settings.setLeague(u"Fate of the Vaal"_s);
        QVERIFY(!list.needsChoice()); // As long as we do not know better.
        m_server->answer = [](const auto &) { return TestServer::Answer{.body = fixture(u"leagues.json"_s)}; };
        list.load();
        QTRY_VERIFY(!list.isLoading());
        QCOMPARE(list.leagues().size(), 4);
        QVERIFY(list.needsChoice());
        QCOMPARE(settings.league(), u"Fate of the Vaal"_s);
        settings.setLeague(u"Standard"_s);
        QVERIFY(!list.needsChoice());
        settings.setLeague(u"Friends (PL12345)"_s);
        QVERIFY(!list.needsChoice());
        // A failure keeps the list.
        m_server->answer = [](const auto &) { return TestServer::Answer{.status = 503}; };
        list.load();
        QTRY_VERIFY(!list.isLoading());
        QCOMPARE(list.error()->code, u"trade.unavailable"_s);
        QCOMPARE(list.leagues().size(), 4);
    }

    void liveData()
    {
        QTemporaryDir directory;
        m_server->answer = [](const TestServer::Request &request) {
            return TestServer::Answer{.body = request.target.endsWith("stats")
                ? R"({"result":[{"id":"explicit","entries":[{"id":"explicit.stat_1","text":"# to Example"}]}]})"
                : R"({"result":[{"id":"weapon","entries":[{"type":"Example Bow"}]}]})"};
        };
        LiveDataStore store(*m_site, directory.filePath(u"live"_s));
        store.load();
        QVERIFY(!store.data());
        store.refresh();
        QTRY_VERIFY(store.data());
        QVERIFY(store.data()->hasItemType(u"Example Bow"_s));
        QVERIFY(!store.error());
        store.refresh(); // Recent enough.
        QTest::qWait(50);
        QCOMPARE(m_server->requests.size(), 2);

        LiveDataStore later(*m_site, directory.filePath(u"live"_s));
        later.load();
        QVERIFY(later.data() && later.data()->hasItemType(u"Example Bow"_s));
        m_server->answer = [](const auto &) { return TestServer::Answer{.body = R"({"result":[]})"}; };
        later.refresh(true);
        QTRY_VERIFY(later.error());
        QVERIFY(later.data()); // A useless answer replaces nothing.
        LiveDataStore again(*m_site, directory.filePath(u"live"_s));
        again.load();
        QVERIFY(again.data());
    }
};

QTEST_GUILESS_MAIN(TestTradeSite)
#include "tst_tradesite.moc"
