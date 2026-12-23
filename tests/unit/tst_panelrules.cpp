#include "app/panelrules.h"

#include <QTest>

using namespace ec;
using Action = PanelRules::Action;

class TestPanelRules : public QObject {
    Q_OBJECT
    const QRect m_panel{100, 100, 400, 300};
    const QPoint m_origin{900, 500};
    const KeyCombo m_combo = *KeyCombo::parse(u"Ctrl + D");

    static PointerState at(QPoint position, bool ctrl = false, bool button = false)
    {
        return {.position = position, .ctrl = ctrl, .buttonDown = button};
    }
    PanelRules quick() const { return PanelRules::quick(m_origin, m_combo, 40); }

private Q_SLOTS:
    void staysWhileHeld()
    {
        PanelRules rules = quick();
        QCOMPARE(rules.update(at({1500, 900}, true), m_panel), Action::None);
        QCOMPARE(rules.update(at({1500, 900}, false), m_panel), Action::Close);
    }
    void toleratesSmallMoves()
    {
        PanelRules rules = quick();
        QCOMPARE(rules.update(at(m_origin + QPoint(24, 32)), m_panel), Action::None); // 40 px
        QCOMPARE(rules.update(at(m_origin + QPoint(25, 33)), m_panel), Action::Close);
    }
    void engagesOnceThenClosesOnLeave()
    {
        PanelRules rules = quick();
        QCOMPARE(rules.update(at({200, 200}, true), m_panel), Action::Engage);
        QCOMPARE(rules.update(at({210, 200}), m_panel), Action::None);
        QCOMPARE(rules.update(at({900, 200}), m_panel), Action::Close);
    }
    void clickInsidePins()
    {
        PanelRules rules = quick();
        QCOMPARE(rules.update(at({200, 200}), m_panel), Action::Engage);
        QCOMPARE(rules.update(at({200, 200}, false, true), m_panel), Action::None);
        QCOMPARE(rules.update(at({900, 200}), m_panel), Action::None);
        QCOMPARE(rules.update(at({900, 200}, false, true), m_panel), Action::Close);
    }
    void pinnedIgnoresButtonHeldWhenOpened()
    {
        PanelRules rules = PanelRules::pinned();
        QCOMPARE(rules.update(at({900, 200}, false, true), m_panel), Action::None);
        QCOMPARE(rules.update(at({900, 200}), m_panel), Action::None);
        QCOMPARE(rules.update(at({900, 200}, false, true), m_panel), Action::Close);
    }
    void placement()
    {
        // The second monitor of a two monitor desktop.
        const QRect game(1920, 0, 1920, 1080);
        const QRect overInventory = panelArea(game, {3600, 700}, 440);
        QCOMPARE(overInventory.right() + 1, 3840 - 666);
        QCOMPARE(overInventory.width(), 440);
        const QRect overStash = panelArea(game, {2100, 400}, 440);
        QCOMPARE(overStash.left(), 1920 + 666);
    }
    void placementStaysInsideNarrowGame()
    {
        const QRect game(0, 0, 800, 1000);
        for (const int x : {50, 750})
            QVERIFY(game.contains(panelArea(game, {x, 100}, 440)));
        QCOMPARE(panelArea(QRect(0, 0, 300, 600), {10, 10}, 440).width(), 300);
    }
};

QTEST_APPLESS_MAIN(TestPanelRules)
#include "tst_panelrules.moc"
