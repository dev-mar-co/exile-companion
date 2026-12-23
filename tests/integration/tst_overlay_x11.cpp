#include "../unit/faketrade.h"

#include "app/application.h"

#include <QApplication>
#include <QProcess>
#include <QSet>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace ec;
using namespace Qt::StringLiterals;

/// Goes through the whole path: shortcut, copy, clipboard, panel and focus.
class TestOverlayX11 : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    QProcess m_windowManager;
    std::unique_ptr<QProcess> m_game;
    FakeTrade m_trade;
    std::unique_ptr<Application> m_app;

    static void xdotool(const QStringList &arguments)
    {
        QCOMPARE(QProcess::execute(QStringLiteral(EC_XDOTOOL), arguments), 0);
    }
    OverlayController &overlay() { return m_app->overlay(); }
    QByteArray gameKeys()
    {
        QTest::qWait(100);
        return m_game->readAllStandardOutput();
    }

    /// Codes of the keys that the game believes are down.
    QSet<QByteArray> keysHeldInGame()
    {
        QTest::qWait(100);
        for (const QByteArray &line : m_game->readAllStandardError().split('\n')) {
            if (line.startsWith('+'))
                m_held.insert(line.sliced(1));
            else if (line.startsWith('-'))
                m_held.remove(line.sliced(1));
        }
        return m_held;
    }
    QSet<QByteArray> m_held;

private Q_SLOTS:
    void initTestCase()
    {
        m_windowManager.start(QStringLiteral(EC_OPENBOX), QStringList{});
        QVERIFY(m_windowManager.waitForStarted());
        QTest::qWait(500);
        m_app = std::make_unique<Application>(Application::Paths{
            m_dir.filePath(u"settings.json"_s), m_dir.filePath(u"test.log"_s),
                               QStringLiteral(EC_DATA), m_dir.filePath(u"trade"_s), m_dir.filePath(u"history.json"_s), m_dir.filePath(u"images"_s)},
            Application::Servers{m_trade.url(), m_trade.url(), m_trade.url()});
        m_app->settings().setLanguage(u"en"_s);
        QVERIFY(m_app->start(false));
        m_app->mainWindow()->hide();
        QVERIFY(overlay().isSupported());
        QVERIFY(!overlay().isGameFound());

        m_game = std::make_unique<QProcess>();
        m_game->start(QStringLiteral(EC_FAKEGAME), {QStringLiteral(EC_FIXTURES "/items/rare-ring.txt")});
        QTRY_VERIFY_WITH_TIMEOUT(overlay().isGameActive(), 10000);
        QTRY_COMPARE(overlay().gameSize(), QSize(1920, 1080));
        QVERIFY(overlay().hotkeyConflicts().isEmpty());
    }
    void init()
    {
        xdotool({u"mousemove"_s, u"1500"_s, u"700"_s});
        (void)gameKeys();
    }
    void cleanup()
    {
        xdotool({u"keyup"_s, u"ctrl"_s, u"keyup"_s, u"alt"_s, u"keyup"_s, u"d"_s});
        overlay().close();
        QTRY_VERIFY(!m_app->panelWindow()->isActive());
    }

    void quickCheck()
    {
        xdotool({u"keydown"_s, u"ctrl"_s, u"key"_s, u"d"_s});
        QTRY_VERIFY(overlay().isPanelOpen());
        QCOMPARE(gameKeys(), QByteArray("copy\n")); // One copy and nothing else.
        QVERIFY(overlay().itemText().startsWith(u"Item Class: Rings"));
        QVERIFY(!overlay().isEngaged());

        // Beside the inventory, and no taller than what it shows.
        const QRect panel = m_app->panelWindow()->geometry();
        QCOMPARE(panel.right() + 1, 1920 - 666);
        QVERIFY(panel.height() > 100 && panel.height() < 1080);

        xdotool({u"keyup"_s, u"ctrl"_s, u"mousemove_relative"_s, u"60"_s, u"0"_s});
        QTRY_VERIFY(!overlay().isPanelOpen());
        QVERIFY(overlay().isGameActive());
    }
    void pinnedCheckTakesAndReturnsTheKeyboard()
    {
        xdotool({u"key"_s, u"ctrl+alt+d"_s});
        QTRY_VERIFY(overlay().isPanelOpen());
        QCOMPARE(gameKeys(), QByteArray("copy\n"));
        QTRY_VERIFY(m_app->panelWindow()->isActive());
        const QString shots = qEnvironmentVariable("EC_SCREENSHOTS");
        if (!shots.isEmpty())
            QVERIFY(m_app->panelWindow()->grabWindow().save(shots + u"/panel.png"_s));

        xdotool({u"key"_s, u"Escape"_s});
        QTRY_VERIFY(!overlay().isPanelOpen());
        QTRY_VERIFY(overlay().isGameActive());
        (void)gameKeys();
        xdotool({u"key"_s, u"w"_s});
        QCOMPARE(gameKeys(), QByteArray("other\n")); // The game has the keyboard again.
    }
    /// D also walks to the right. As long as it is down, nothing may reach the
    /// game, not even by auto repeat, and afterwards no key may seem held.
    void heldShortcutKeyNeverReachesTheGame_data()
    {
        QTest::addColumn<QStringList>("down");
        QTest::addColumn<QStringList>("up");
        QTest::newRow("quick") << QStringList{u"ctrl"_s, u"d"_s} << QStringList{u"d"_s, u"ctrl"_s};
        QTest::newRow("quick, ctrl up first") << QStringList{u"ctrl"_s, u"d"_s} << QStringList{u"ctrl"_s, u"d"_s};
        QTest::newRow("pinned") << QStringList{u"ctrl"_s, u"alt"_s, u"d"_s} << QStringList{u"d"_s, u"alt"_s, u"ctrl"_s};
        QTest::newRow("pinned, modifiers up first")
            << QStringList{u"ctrl"_s, u"alt"_s, u"d"_s} << QStringList{u"alt"_s, u"ctrl"_s, u"d"_s};
    }
    void heldShortcutKeyNeverReachesTheGame()
    {
        QFETCH(QStringList, down);
        QFETCH(QStringList, up);
        QCOMPARE(keysHeldInGame(), QSet<QByteArray>());
        for (const QString &key : std::as_const(down))
            xdotool({u"keydown"_s, key});
        QTest::qWait(900); // Longer than the delay of auto repeat.
        QCOMPARE(gameKeys(), QByteArray());
        for (const QString &key : std::as_const(up)) {
            xdotool({u"keyup"_s, key});
            QTest::qWait(150); // People do not release keys all at once.
        }
        QTRY_VERIFY(overlay().isPanelOpen());
        QCOMPARE(gameKeys(), QByteArray("copy\n"));
        QCOMPARE(keysHeldInGame(), QSet<QByteArray>());
        if (down.contains(u"alt"_s))
            QTRY_VERIFY(m_app->panelWindow()->isActive());
        else
            QVERIFY(!overlay().isEngaged());
    }
    /// Escape opens the menu of the game, so it must not follow the focus.
    void heldEscapeStaysInThePanel()
    {
        xdotool({u"key"_s, u"ctrl+alt+d"_s});
        QTRY_VERIFY(m_app->panelWindow()->isActive());
        (void)gameKeys();
        xdotool({u"keydown"_s, u"Escape"_s});
        QTest::qWait(900);
        QCOMPARE(gameKeys(), QByteArray());
        xdotool({u"keyup"_s, u"Escape"_s});
        QTRY_VERIFY(!overlay().isPanelOpen());
        QCOMPARE(gameKeys(), QByteArray());
        QCOMPARE(keysHeldInGame(), QSet<QByteArray>());
    }
    void noShortcutsOutsideTheGame()
    {
        m_app->showMainWindow();
        QTRY_VERIFY(!overlay().isGameActive());
        xdotool({u"key"_s, u"ctrl+d"_s});
        QTest::qWait(900);
        QVERIFY(!overlay().isPanelOpen());
        QCOMPARE(gameKeys(), QByteArray());
        m_app->mainWindow()->hide();
        QTRY_VERIFY(overlay().isGameActive());
    }
    void pagesLoad()
    {
        m_app->showMainWindow();
        for (const auto &theme : {u"light"_s, u"dark"_s}) {
            m_app->settings().setTheme(theme);
            for (const auto &page : {u"overview"_s, u"history"_s, u"settings"_s, u"about"_s}) {
                QVERIFY(m_app->mainWindow()->setProperty("page", page));
                QTest::qWait(400);
                const QImage image = m_app->mainWindow()->grabWindow();
                QVERIFY(!image.isNull());
                const QString shots = qEnvironmentVariable("EC_SCREENSHOTS");
                if (!shots.isEmpty())
                    QVERIFY(image.save(u"%1/%2-%3.png"_s.arg(shots, page, theme)));
            }
        }
        m_app->mainWindow()->hide();
    }
    void gameExitIsNoticed()
    {
        m_game->terminate();
        QVERIFY(m_game->waitForFinished());
        QTRY_VERIFY(!overlay().isGameFound());
    }
    void cleanupTestCase()
    {
        m_app.reset();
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
    TestOverlayX11 test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_overlay_x11.moc"
