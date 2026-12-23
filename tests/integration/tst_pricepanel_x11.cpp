#include "../unit/faketrade.h"

#include "app/application.h"

#include <QApplication>
#include <QBuffer>
#include <QPainter>
#include <QProcess>
#include <QQuickItem>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <memory>

using namespace ec;
using namespace Qt::StringLiterals;

/// Uses the panel as a player would: real pointer, real keys, a server that
/// answers like the trade site.
class TestPricePanel : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    QProcess m_windowManager;
    QProcess m_game;
    FakeTrade m_trade;
    std::unique_ptr<Application> m_app;

    static void xdotool(const QStringList &arguments)
    {
        QCOMPARE(QProcess::execute(QStringLiteral(EC_XDOTOOL), arguments), 0);
    }
    PriceCheck &check() { return m_app->priceCheck(); }
    QQuickWindow *panel() { return m_app->panelWindow(); }

    void setItem(const QByteArray &text)
    {
        QFile file(m_dir.filePath(u"item.txt"_s));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
    }
    static QByteArray itemText(const QString &name)
    {
        QFile file(QStringLiteral(EC_FIXTURES "/") + name);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    void setItemFile(const QString &name) { setItem(itemText(name)); }
    void open(const QString &keys = u"ctrl+alt+d"_s)
    {
        xdotool({u"key"_s, keys});
        QTRY_VERIFY(m_app->overlay().isPanelOpen());
        if (keys.contains(u"alt"))
            QTRY_VERIFY(panel()->isActive());
        QTest::qWait(200); // Layout and fade.
    }
    /// Finds what a person would read, anywhere below `root`.
    QQuickItem *find(const QString &text, QQuickItem *root = nullptr)
    {
        if (!root)
            root = panel()->contentItem();
        for (QQuickItem *child : root->childItems()) {
            if (!child->isVisible())
                continue;
            if (child->property("text").toString() == text)
                return child;
            if (QQuickItem *found = find(text, child))
                return found;
        }
        return nullptr;
    }
    void moveTo(QQuickItem *item, QPointF at = {0.5, 0.5})
    {
        QVERIFY(item);
        const QPointF scene = item->mapToScene({item->width() * at.x(), item->height() * at.y()});
        const QPoint global = panel()->geometry().topLeft() + scene.toPoint();
        xdotool({u"mousemove"_s, QString::number(global.x()), QString::number(global.y())});
        QTest::qWait(80);
    }
    void click(QQuickItem *item)
    {
        moveTo(item);
        xdotool({u"click"_s, u"1"_s});
        QTest::qWait(120);
    }
    void shoot(const QString &name)
    {
        const QString shots = qEnvironmentVariable("EC_SCREENSHOTS");
        if (shots.isEmpty())
            return;
        for (const auto &theme : {u"light"_s, u"dark"_s}) {
            m_app->settings().setTheme(theme);
            QTest::qWait(300);
            QVERIFY(panel()->grabWindow().save(u"%1/%2-%3.png"_s.arg(shots, name, theme)));
        }
    }

private Q_SLOTS:
    void initTestCase()
    {
        m_windowManager.start(QStringLiteral(EC_OPENBOX), QStringList{});
        QVERIFY(m_windowManager.waitForStarted());
        QTest::qWait(500);
        QImage picture(156, 312, QImage::Format_ARGB32); // Two by four cells, as a crossbow.
        picture.fill(Qt::transparent);
        QPainter painter(&picture);
        painter.setPen(QPen(QColor(0xB0, 0x80, 0x50), 22));
        painter.drawLine(78, 20, 78, 292);
        painter.drawArc(14, 40, 128, 120, 0, 180 * 16);
        painter.end();
        QBuffer buffer(&m_trade.picture);
        QVERIFY(picture.save(&buffer, "PNG"));
        m_app = std::make_unique<Application>(
            Application::Paths{m_dir.filePath(u"settings.json"_s), m_dir.filePath(u"test.log"_s),
                               QStringLiteral(EC_DATA), m_dir.filePath(u"trade"_s), m_dir.filePath(u"history.json"_s), m_dir.filePath(u"images"_s)},
            Application::Servers{m_trade.url(), m_trade.url(), m_trade.url()});
        m_app->settings().setLanguage(u"en"_s);
        QVERIFY(m_app->start(false));
        m_app->mainWindow()->hide();
        setItemFile(u"items/rare-ring.txt"_s);
        m_game.start(QStringLiteral(EC_FAKEGAME), {m_dir.filePath(u"item.txt"_s)});
        QTRY_VERIFY_WITH_TIMEOUT(m_app->overlay().isGameActive(), 10000);
        QTRY_COMPARE(check().leagues().size(), 4);
    }
    void init()
    {
        xdotool({u"mousemove"_s, u"1500"_s, u"700"_s});
        m_trade.status = 200;
        m_trade.currency = "exalted";
        m_trade.server.requests.clear();
    }
    void cleanup()
    {
        m_app->overlay().close();
        QTRY_VERIFY(!panel()->isActive());
        QTRY_VERIFY(m_app->overlay().isGameActive());
    }

    void asksForTheLeagueFirst()
    {
        QVERIFY(check().needsLeague());
        open();
        QCOMPARE(m_trade.to("search").size(), 0);
        shoot(u"price-league"_s);
        click(find(u"Standard"_s));
        QCOMPARE(m_app->settings().league(), u"Standard"_s);
        QVERIFY(!check().needsLeague());
        QVERIFY(!find(u"Hardcore"_s));
    }
    void clickTypeAndSearch()
    {
        open();
        shoot(u"price-filters"_s);
        // Turn the filter for strength off and on by its text.
        QQuickItem *strength = find(u"+20 total to Strength"_s);
        const bool before = check().statFilters()->index(1, 0).data(Qt::UserRole).value<StatRow>().enabled;
        click(strength);
        QCOMPARE(check().statFilters()->index(1, 0).data(Qt::UserRole).value<StatRow>().enabled, !before);

        // Type a limit. A comma is as good as a point, and Enter searches.
        QQuickItem *field = nullptr;
        for (QQuickItem *row = strength; row && !field; row = row->parentItem()) {
            for (QQuickItem *child : row->childItems()) {
                if (QQuickItem *hint = find(u"max"_s, child))
                    field = hint->parentItem();
            }
        }
        click(field);
        QVERIFY(field->hasActiveFocus());
        xdotool({u"key"_s, u"ctrl+a"_s, u"4"_s, u"2"_s, u"comma"_s, u"5"_s});
        QTRY_COMPARE(check().statFilters()->index(1, 0).data(Qt::UserRole).value<StatRow>().max.toDouble(), 42.5);
        QCOMPARE(field->property("text").toString(), u"42,5"_s);
        QVERIFY(field->hasActiveFocus());
        QCOMPARE(m_trade.to("search").size(), 0);
        xdotool({u"key"_s, u"Return"_s});
        QTRY_COMPARE(m_trade.to("search").size(), 1);
        QTRY_VERIFY(!check().isRunning());
        QTest::qWait(200);
        QVERIFY(find(u"34 found"_s));
        shoot(u"price-results"_s);

        click(find(u"20"_s)); // The cheapest one: what is it?
        QVERIFY(find(u"Invented Loop"_s));
        // Pictures are loaded for opened items only, and name no one.
        const auto pictures = [&] {
            return std::ranges::count_if(m_trade.server.requests, [](const TestServer::Request &request) {
                return request.target == "/gen/0.png" && request.headers.value("user-agent").startsWith("ExileCompanion/");
            });
        };
        QTRY_COMPARE(pictures(), 1);
        QVERIFY(std::ranges::none_of(m_trade.server.requests, [](const TestServer::Request &request) {
            return request.target.startsWith("/gen/") && request.target != "/gen/0.png";
        }));
        QTest::qWait(300);
        shoot(u"price-results-open"_s);
        click(find(u"20"_s));
        click(find(u"34"_s));
        QVERIFY(find(u"Frosted Makeshift Crossbow of Success"_s));
        shoot(u"price-results-crossbow"_s);
    }
    void goingOnToTheResultsSearches()
    {
        open(u"ctrl+d"_s);
        QCOMPARE(m_trade.to("search").size(), 0);
        xdotool({u"keydown"_s, u"ctrl"_s});
        moveTo(find(u"+20 total to Strength"_s));
        xdotool({u"keyup"_s, u"ctrl"_s});
        QTest::qWait(150);
        QVERIFY(m_app->overlay().isEngaged());
        QCOMPARE(m_trade.to("search").size(), 0);
        moveTo(find(u"Review the filters, then search."_s));
        QTRY_COMPARE(m_trade.to("search").size(), 1);
        QTRY_VERIFY(!check().isRunning());

        // From the second search on, only a click will do: after a change, and
        // also where the former results are gone.
        for (const bool otherPreset : {false, true}) {
            moveTo(find(u"+20 total to Strength"_s));
            if (otherPreset)
                check().setPreset(1);
            else
                check().setStatEnabled(0, false);
            QTest::qWait(150);
            QQuickItem *again = find(u"Search again"_s);
            moveTo(again);
            QTest::qWait(300);
            QCOMPARE(m_trade.to("search").size(), otherPreset ? 2 : 1);
            click(again);
            QTRY_COMPARE(m_trade.to("search").size(), otherPreset ? 3 : 2);
            QTRY_VERIFY(!check().isRunning());
        }
        check().setPreset(0);
        m_app->overlay().close();
        QTRY_VERIFY(m_app->overlay().isGameActive());
        open(u"ctrl+d"_s); // A new check starts anew.
        QVERIFY(find(u"Search"_s));
        xdotool({u"keydown"_s, u"ctrl"_s});
        moveTo(find(u"+20 total to Strength"_s));
        xdotool({u"keyup"_s, u"ctrl"_s});
        QTest::qWait(150);

        // And away again: the panel goes, as with any quick check.
        xdotool({u"mousemove"_s, u"1800"_s, u"700"_s});
        QTRY_VERIFY(!m_app->overlay().isPanelOpen());
    }
    /// A shorter list must not pull the panel away from under the pointer.
    void fewerResultsDoNotCloseThePanel()
    {
        m_trade.total = 34;
        open(u"ctrl+d"_s);
        xdotool({u"keydown"_s, u"ctrl"_s});
        moveTo(find(u"+20 total to Strength"_s));
        xdotool({u"keyup"_s, u"ctrl"_s});
        moveTo(find(u"Review the filters, then search."_s));
        QTRY_VERIFY(check().isSearched() && !check().isRunning());
        QTest::qWait(200);
        const int tall = panel()->height();
        xdotool({u"mousemove"_s, QString::number(panel()->x() + 200), QString::number(panel()->y() + tall - 20)});
        QTest::qWait(100);
        m_trade.total = 0;
        check().setCurrency(u"divine"_s);
        check().search();
        QTRY_VERIFY(!check().isRunning());
        QTest::qWait(200);
        QVERIFY(m_app->overlay().isPanelOpen());
        QCOMPARE(panel()->height(), tall);
        QVERIFY(find(u"Nothing found."_s));
        shoot(u"price-nothing"_s);
        m_trade.total = 34;
    }
    /// Closing an item must leave no gap, neither above nor below the list.
    void closedItemLeavesNoGap()
    {
        open(u"ctrl+alt+d"_s);
        check().search();
        QTRY_VERIFY(!check().isRunning());
        QTest::qWait(200);
        const auto top = [&] { return find(u"20"_s)->mapToItem(find(u"34 found"_s), QPointF()).y(); };
        auto *scroller = qobject_cast<QQuickItem *>(find(u"20"_s));
        while (scroller && !scroller->inherits("QQuickFlickable"))
            scroller = scroller->parentItem();
        QVERIFY(scroller);
        const qreal before = top();
        const qreal length = scroller->property("contentHeight").toReal();
        click(find(u"20"_s));
        QTRY_VERIFY(scroller->property("contentHeight").toReal() > length + 60);
        QCOMPARE(top(), before);
        click(find(u"20"_s));
        QTRY_COMPARE(scroller->property("contentHeight").toReal(), length);
        QCOMPARE(top(), before);
        shoot(u"price-results-closed"_s);
    }
    void options()
    {
        open();
        click(find(u"Standard · Instant buyout · Any currency"_s));
        shoot(u"price-options"_s);
        click(find(u"Also offline"_s));
        QCOMPARE(check().status(), u"any"_s);
    }
    void failureIsExplained()
    {
        m_trade.status = 503;
        open();
        check().setListed(u"1day"_s); // Not a search whose answer is known.
        check().search();
        QTRY_COMPARE(check().error(), u"trade.unavailable"_s);
        QTest::qWait(100);
        QVERIFY(find(u"The trade site is down, perhaps for maintenance."_s));
        shoot(u"price-error"_s);
    }
    void bulkOffers()
    {
        setItem("Item Class: Stackable Currency\nRarity: Currency\nRegal Orb\n--------\nStack Size: 7/20\n");
        open();
        QTRY_VERIFY(!check().isRunning());
        QTest::qWait(200);
        shoot(u"price-bulk"_s);
        click(find(u"Divine  3"_s));
        QCOMPARE(check().bulkCurrency(), u"divine"_s);
    }
    void manyFilters()
    {
        setItemFile(u"ee2/item-all-the-modifier-types.txt"_s);
        open();
        check().setShowHidden(true);
        QTest::qWait(200);
        shoot(u"price-crossbow"_s);
        QVERIFY(panel()->height() <= 1080);
    }
    void addAndChangeModifiers()
    {
        setItemFile(u"items/rare-ring.txt"_s);
        setItem(itemText(u"items/rare-ring.txt"_s).replace("+20(17-20) to Strength\n", "")
                    .replace("{ Suffix Modifier \"of the Bear\" (Tier: 4) \xe2\x80\x94 Attribute }\n", ""));
        m_app->settings().setKeepHistory(false); // Another test counts what is there.
        open();
        m_app->settings().setKeepHistory(true);
        QCOMPARE(check().freeModifiers(), 2);
        shoot(u"modifier-slots"_s);
        m_app->overlay().close();
        QTRY_VERIFY(m_app->overlay().isGameActive());
        setItemFile(u"items/rare-ring.txt"_s);
        open(u"ctrl+d"_s); // Also has to stay open while the user writes.
        xdotool({u"keydown"_s, u"ctrl"_s});
        moveTo(find(u"+20 total to Strength"_s));
        xdotool({u"keyup"_s, u"ctrl"_s});
        click(find(u"Add modifier"_s));
        xdotool({u"type"_s, u"--delay"_s, u"30"_s, u"35 light res"_s});
        QTest::qWait(200);
        shoot(u"modifier-add"_s);
        xdotool({u"mousemove"_s, u"1800"_s, u"1000"_s});
        QTest::qWait(300);
        QVERIFY(m_app->overlay().isPanelOpen());
        xdotool({u"key"_s, u"Return"_s});
        QTRY_COMPARE(check().freeModifiers(), 0);
        QVERIFY(find(u"#% to Lightning Resistance"_s));
        QVERIFY(!find(u"Add modifier"_s));

        // A right click, and a suggestion chosen with the mouse.
        moveTo(find(u"+20 total to Strength"_s));
        const auto strength = [this] {
            return check().statFilters()->index(1, 0).data(Qt::UserRole).value<StatRow>();
        };
        const bool enabled = strength().enabled;
        xdotool({u"click"_s, u"3"_s});
        QTest::qWait(150);
        QCOMPARE(strength().enabled, enabled); // Only the left button does that.
        QVERIFY(find(u"Instead of +20 total to Strength"_s));
        xdotool({u"type"_s, u"--delay"_s, u"30"_s, u"cast speed"_s});
        QTest::qWait(200);
        shoot(u"modifier-change"_s);
        click(find(u"#% increased Cast Speed"_s));
        QTest::qWait(150);
        QCOMPARE(check().statFilters()->index(1, 0).data(Qt::UserRole).value<StatRow>().replaced,
                 u"+20 total to Strength"_s);
        check().setShowHidden(true);
        QTest::qWait(150);
        shoot(u"modifier-done"_s);
        check().setShowHidden(false);
        QTest::qWait(150);

        // The pencil opens the same, and Escape leaves the panel open.
        click(find(u"Change modifier"_s));
        QVERIFY(find(u"Cancel"_s) || find(u"In English, such as: 35 cold resistance"_s));
        xdotool({u"key"_s, u"Escape"_s});
        QTest::qWait(150);
        QVERIFY(m_app->overlay().isPanelOpen());
        QVERIFY(!find(u"In English, such as: 35 cold resistance"_s));
        click(find(u"Bring back +20 total to Strength"_s));
        QTRY_VERIFY(find(u"+20 total to Strength"_s));
        xdotool({u"key"_s, u"Escape"_s});
        QTRY_VERIFY(!m_app->overlay().isPanelOpen());
    }
    void priceFixing()
    {
        setItemFile(u"ee2/unique-item.txt"_s);
        m_trade.currency = "mirror";
        open();
        QTRY_VERIFY(check().isSearched() && !check().isRunning());
        QTest::qWait(200);
        shoot(u"price-unique"_s);
        // Two batches are enough for this list.
        QVERIFY(check().isPriceFixed());
        click(find(u"Only exalted or divine"_s));
        QTRY_COMPARE(m_trade.lastQuery("search")[u"filters"][u"trade_filters"][u"filters"][u"price"][u"option"].toString(),
                     u"exalted_divine"_s);
    }
    void unknownItem()
    {
        setItem("Item Class: Things\nRarity: Currency\nInvented Thing\n--------\nStack Size: 1/20\n");
        open();
        QVERIFY(find(u"This item is not known yet."_s));
        shoot(u"price-unknown"_s);
    }
    void inPortuguese()
    {
        setItemFile(u"items/rare-ring.txt"_s);
        m_app->settings().setLanguage(u"pt_BR"_s);
        open();
        check().search();
        QTRY_VERIFY(!check().isRunning());
        QTest::qWait(200);
        click(find(u"20"_s));
        shoot(u"price-portuguese"_s);
        click(find(u"Adicionar modificador"_s));
        shoot(u"modifier-portuguese"_s);
        QVERIFY(find(u"Encontrados: 34"_s));
        m_app->settings().setLanguage(u"en"_s);
    }
    /// In the main window, with what the tests before have checked.
    void historyAndComparison()
    {
        setItem(itemText(u"items/rare-ring.txt"_s).replace("+90(85-99)", "+99(85-99)").replace("Dread Loop", "Grim Band"));
        open();
        m_app->overlay().close();
        QTRY_VERIFY(!panel()->isActive());

        QQuickWindow *window = m_app->mainWindow();
        const auto shootWindow = [&](const QString &name) {
            const QString shots = qEnvironmentVariable("EC_SCREENSHOTS");
            QTest::qWait(400);
            if (!shots.isEmpty())
                QVERIFY(window->grabWindow().save(u"%1/%2.png"_s.arg(shots, name)));
        };
        m_app->showMainWindow();
        QTRY_VERIFY(window->isActive());
        window->setProperty("page", u"history"_s);
        shootWindow(u"history"_s);
        ItemHistory &history = m_app->history();
        history.setFilter(u"ruby"_s);
        QTest::qWait(150);
        QCOMPARE(history.rows()->rowCount(), 2);
        for (const auto &name : {u"Grim Band"_s, u"Dread Loop"_s}) {
            QQuickItem *entry = find(name, window->contentItem());
            QVERIFY(entry);
            while (entry && !entry->property("open").isValid())
                entry = entry->parentItem();
            QVERIFY(entry);
            const QPointF box = entry->mapToScene({20, entry->height() / 2});
            QTest::mouseClick(window, Qt::LeftButton, {}, box.toPoint());
        }
        QCOMPARE(history.selected(), 2);
        shootWindow(u"history-selected"_s);
        QQuickItem *button = find(u"Compare"_s, window->contentItem());
        QVERIFY(button);
        QTest::mouseClick(window, Qt::LeftButton, {}, button->mapToScene({5, 5}).toPoint());
        QVERIFY(history.isComparing());
        shootWindow(u"comparison"_s);
        QVERIFY(find(u"# to maximum Life"_s, window->contentItem()));
        m_app->settings().setLanguage(u"pt_BR"_s);
        m_app->settings().setTheme(u"light"_s);
        shootWindow(u"comparison-light-pt"_s);
        history.closeComparison();
        history.setFilter({});
        shootWindow(u"history-light-pt"_s);
        window->setProperty("page", u"settings"_s);
        shootWindow(u"settings-light-pt"_s);
        m_app->settings().setLanguage(u"en"_s);
        m_app->settings().setTheme(u"dark"_s);
        shootWindow(u"settings"_s);
        window->hide();
    }
    void cleanupTestCase()
    {
        m_app.reset();
        m_game.terminate();
        m_game.waitForFinished();
        m_windowManager.terminate();
        m_windowManager.waitForFinished();
    }
};

int main(int argc, char *argv[])
{
    // Any warning about our QML is a defect.
    QApplication app(argc, argv);
    QApplication::setQuitOnLastWindowClosed(false);
    QTest::failOnWarning(QRegularExpression(u"qrc:/|\\.qml:"_s));
    TestPricePanel test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_pricepanel_x11.moc"
