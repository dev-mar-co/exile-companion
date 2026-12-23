#include "core/item/itemtext.h"

#include <QFile>
#include <QTest>

using namespace Qt::StringLiterals;

class TestItemText : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void recognises()
    {
        QVERIFY(ec::itemtext::looksLikeItem(u"Item Class: Rings\nRarity: Rare"));
        QVERIFY(ec::itemtext::looksLikeItem(u"Rarity: Currency\nUncut Skill Gem"));
        QVERIFY(!ec::itemtext::looksLikeItem(u""));
        QVERIFY(!ec::itemtext::looksLikeItem(u"a note about Item Class: Rings"));
    }
    void splitsFixture()
    {
        QFile file(QStringLiteral(EC_FIXTURES "/items/rare-ring.txt"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto sections = ec::itemtext::sections(QString::fromUtf8(file.readAll()));
        QCOMPARE(sections.size(), 5);
        QCOMPARE(sections.at(0).size(), 4);
        QCOMPARE(sections.at(2), QStringList{u"Item Level: 80"_s});
        QCOMPARE(sections.at(4).size(), 10);
    }
    void normalisesLineEndings()
    {
        QCOMPARE(ec::itemtext::sections(u"a\r\nb\r\n--------\r\n--------\r\nc\r\n"),
                 (QList<QStringList>{{u"a"_s, u"b"_s}, {u"c"_s}}));
        QVERIFY(ec::itemtext::sections(u"").isEmpty());
    }
};

QTEST_APPLESS_MAIN(TestItemText)
#include "tst_itemtext.moc"
