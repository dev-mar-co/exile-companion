#include "core/common/keycombo.h"

#include <QTest>

using ec::KeyCombo;
using namespace Qt::StringLiterals;

class TestKeyCombo : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void roundTrip_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<QString>("canonical");
        QTest::newRow("simple") << u"Ctrl + D"_s << u"Ctrl + D"_s;
        QTest::newRow("loose") << u"alt+CTRL+d"_s << u"Ctrl + Alt + D"_s;
        QTest::newRow("function") << u"f5"_s << u"F5"_s;
        QTest::newRow("named") << u"Shift + space"_s << u"Shift + Space"_s;
        QTest::newRow("letter f") << u"Ctrl + F"_s << u"Ctrl + F"_s;
    }
    void roundTrip()
    {
        QFETCH(QString, input);
        QFETCH(QString, canonical);
        const auto combo = KeyCombo::parse(input);
        QVERIFY(combo);
        QCOMPARE(combo->toString(), canonical);
        QCOMPARE(KeyCombo::parse(canonical), combo);
    }
    void rejects_data()
    {
        QTest::addColumn<QString>("input");
        for (const auto &text : {u""_s, u"Ctrl"_s, u"Ctrl + D + E"_s, u"Ctrl + Nope"_s, u"F25"_s, u"Ctrl + +"_s})
            QTest::newRow(qPrintable(u"'%1'"_s.arg(text))) << text;
    }
    void rejects()
    {
        QFETCH(QString, input);
        QVERIFY(!KeyCombo::parse(input));
    }
    void fromQtKey()
    {
        QCOMPARE(KeyCombo::fromQtKey(Qt::Key_D, Qt::ControlModifier | Qt::AltModifier),
                 KeyCombo::parse(u"Ctrl + Alt + D"));
        QCOMPARE(KeyCombo::fromQtKey(Qt::Key_F12, Qt::NoModifier), KeyCombo::parse(u"F12"));
        QVERIFY(!KeyCombo::fromQtKey(Qt::Key_Control, Qt::ControlModifier));
    }
    void rules()
    {
        QVERIFY(KeyCombo::parse(u"Ctrl + C")->isReservedByGame());
        QVERIFY(!KeyCombo::parse(u"Ctrl + D")->isReservedByGame());
        QVERIFY(KeyCombo::parse(u"F5")->isSafeGlobalShortcut());
        QVERIFY(!KeyCombo::parse(u"D")->isSafeGlobalShortcut());
        QVERIFY(!KeyCombo::parse(u"Shift + D")->isSafeGlobalShortcut());
        QVERIFY(!KeyCombo::parse(u"F")->isSafeGlobalShortcut());
    }
};

QTEST_APPLESS_MAIN(TestKeyCombo)
#include "tst_keycombo.moc"
