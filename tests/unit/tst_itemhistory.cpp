#include "faketrade.h"
#include "testdata.h"

#include "app/history/itemhistory.h"
#include "services/trade/tradesite.h"

#include <QTemporaryDir>

using namespace Qt::StringLiterals;
using namespace ec;

class TestItemHistory : public QObject {
    Q_OBJECT

    struct World {
        QTemporaryDir directory;
        FakeTrade trade;
        Settings settings{directory.filePath(u"settings.json"_s)};
        HttpClient http{u"Test"_s};
        TradeSite site{http, trade.url()};
        NinjaRates rates{http, trade.url()};
        PriceCheck check{std::shared_ptr<const GameData>(std::shared_ptr<void>(), &gameData()), site, rates, settings,
                         directory.filePath(u"live"_s)};
        HistoryStore store{directory.filePath(u"history.json"_s)};
        ItemHistory history{store, check, settings};

        World() { settings.setLeague(u"Standard"_s); }
        [[nodiscard]] QList<HistoryRow> rows()
        {
            QList<HistoryRow> out;
            for (int i = 0; i < history.rows()->rowCount(); ++i)
                out << history.rows()->index(i, 0).data(Qt::UserRole).value<HistoryRow>();
            return out;
        }
    };
    std::unique_ptr<World> m_world;

    static QString ring() { return fixture(u"items/rare-ring"_s); }
    static QString bow() { return fixture(u"ee2/rare-item"_s); }

private Q_SLOTS:
    void init() { m_world = std::make_unique<World>(); }
    void cleanup() { m_world.reset(); }

    void remembersItemAndPrice()
    {
        World &w = *m_world;
        w.check.check(ring());
        QCOMPARE(w.rows().size(), 1);
        QCOMPARE(w.rows().first().name, u"Dread Loop"_s);
        QCOMPARE(w.rows().first().total, -1);
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        QCOMPARE(w.rows().first().amount, u"20"_s);
        QCOMPARE(w.rows().first().currency, u"exalted"_s);
        QCOMPARE(w.rows().first().total, 34);
    }
    void bulkPrice()
    {
        World &w = *m_world;
        w.check.check(u"Item Class: Stackable Currency\nRarity: Currency\nRegal Orb\n--------\nStack Size: 7/20\n"_s);
        QTRY_VERIFY(!w.check.isRunning());
        QCOMPARE(w.rows().first().amount, u"95.5"_s);
        QCOMPARE(w.rows().first().total, 12);
    }
    void failureKeepsTheFormerPrice()
    {
        World &w = *m_world;
        w.check.check(ring());
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        w.trade.status = 503;
        w.check.setCurrency(u"divine"_s);
        w.check.search();
        QTRY_COMPARE(w.check.error(), u"trade.unavailable"_s);
        QCOMPARE(w.rows().first().amount, u"20"_s);
    }
    void anotherLeagueIsAnotherEntry()
    {
        World &w = *m_world;
        w.check.check(ring());
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        w.settings.setLeague(u"Hardcore"_s);
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        QCOMPARE(w.rows().size(), 2);
        QCOMPARE(w.rows().at(0).league, u"Hardcore"_s);
        QCOMPARE(w.rows().at(1).league, u"Standard"_s);
        QCOMPARE(w.rows().at(1).total, 34);
    }
    void leagueChosenLater()
    {
        World &w = *m_world;
        w.settings.setLeague({});
        w.check.check(ring());
        w.settings.setLeague(u"Standard"_s);
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        QCOMPARE(w.rows().size(), 1);
        QCOMPARE(w.rows().first().league, u"Standard"_s);
    }
    void canBeTurnedOff()
    {
        World &w = *m_world;
        w.check.check(bow());
        w.settings.setKeepHistory(false);
        w.check.check(ring());
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        QCOMPARE(w.rows().size(), 1);
        QCOMPARE(w.rows().first().name, u"Oblivion Strike"_s);
        QCOMPARE(w.rows().first().total, -1); // Not the price of the ring.
    }
    void notAnItemIsNotKept()
    {
        m_world->check.check(u"Some private text"_s);
        QCOMPARE(m_world->history.count(), 0);
    }
    void filterByNameOrBase()
    {
        World &w = *m_world;
        w.check.check(ring());
        w.check.check(bow());
        w.history.setFilter(u"ruby"_s);
        QCOMPARE(w.rows().size(), 1);
        w.history.setFilter(u"STRIKE"_s);
        QCOMPARE(w.rows().first().base, u"Rider Bow"_s);
        QCOMPARE(w.history.count(), 2);
    }
    void compareTwo()
    {
        World &w = *m_world;
        w.check.check(ring());
        w.check.check(bow());
        w.check.check(fixture(u"ee2/wand-rare-item"_s));
        const auto rows = w.rows();
        QVERIFY(!w.history.compare());
        w.history.toggleSelected(rows.at(0).id);
        w.history.toggleSelected(rows.at(1).id);
        w.history.toggleSelected(rows.at(2).id); // Takes the place of the first.
        QCOMPARE(w.history.selected(), 2);
        QVERIFY(!w.rows().at(0).selected);
        QVERIFY(w.history.compare());
        QVERIFY(w.history.isComparing());
        QCOMPARE(w.history.left().name, u"Oblivion Strike"_s);
        QCOMPARE(w.history.right().name, u"Dread Loop"_s);
        QVERIFY(w.history.comparison()->rowCount() > 5);
        QCOMPARE(w.check.item().name, u"Doom Bite"_s); // The check is left alone.
        w.history.closeComparison();
        w.history.remove(rows.at(1).id);
        QCOMPARE(w.history.selected(), 1);
        w.history.clear();
        QCOMPARE(w.history.selected(), 0);
        QCOMPARE(w.history.count(), 0);
    }
};

QTEST_MAIN(TestItemHistory)
#include "tst_itemhistory.moc"
