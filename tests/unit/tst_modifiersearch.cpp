#include "testdata.h"

#include "core/item/itemparser.h"
#include "core/pricing/modifiersearch.h"
#include "core/pricing/presets.h"

#include <QDir>
#include <QFile>

using namespace Qt::StringLiterals;
using namespace ec;

class TestModifierSearch : public QObject {
    Q_OBJECT

    static Item parse(const QString &text)
    {
        const auto item = ItemParser(gameData()).parse(text);
        if (!item)
            qFatal("%s", qPrintable(item.error().code));
        return item.value();
    }
    static Item ring() { return parse(fixture(u"items/rare-ring"_s)); }
    static QStringList texts(const ModifierSearch &search, const QString &words, int limit = 30)
    {
        QStringList out;
        for (const int id : search.find(words, limit))
            out << search.filter(id, std::nullopt).text;
        return out;
    }

private Q_SLOTS:
    void words_data()
    {
        QTest::addColumn<QString>("written");
        QTest::addColumn<QString>("first");
        QTest::newRow("cut short") << u"cold res"_s << u"#% to Cold Resistance"_s;
        QTest::newRow("with a number") << u"+35% to Cold Resistance"_s << u"#% to Cold Resistance"_s;
        QTest::newRow("other order") << u"LIFE maximum"_s << u"# to maximum Life"_s;
        QTest::newRow("total") << u"total cold res"_s << u"#% total to Cold Resistance"_s;
        QTest::newRow("two numbers") << u"adds 10 to 20 cold damage"_s << u"Adds # to # Cold Damage"_s;
        QTest::newRow("usual wording") << u"cast speed"_s << u"#% increased Cast Speed"_s;
        QTest::newRow("opposite") << u"reduced attribute req"_s << u"#% reduced Attribute Requirements"_s;
    }
    void words()
    {
        QFETCH(QString, written);
        QFETCH(QString, first);
        const ModifierSearch search(ring(), gameData());
        const QStringList found = texts(search, written);
        QVERIFY(!found.isEmpty());
        QCOMPARE(found.first(), first);
    }
    void nothingAndTooMuch()
    {
        const ModifierSearch search(ring(), gameData());
        QVERIFY(texts(search, u"35"_s).isEmpty());
        QVERIFY(texts(search, u"life xyzzy"_s).isEmpty());
        QCOMPARE(texts(search, u"damage"_s, 7).size(), 7);
    }
    void values()
    {
        QCOMPARE(ModifierSearch::valueIn(u"35% cold"_s), 35.);
        QCOMPARE(ModifierSearch::valueIn(u"crit 2,5"_s), 2.5);
        QCOMPARE(ModifierSearch::valueIn(u"adds 10 to 20"_s), 15.);
        QVERIFY(!ModifierSearch::valueIn(u"cold"_s));
    }
    /// The same words have another id where they change the item itself.
    void dependsOnTheItem()
    {
        const auto idOf = [](const Item &item) {
            const ModifierSearch search(item, gameData());
            for (const int id : search.find(u"to armour"_s, 30)) {
                if (search.entries().at(id).matcher.text == "# to Armour"_L1)
                    return search.filter(id, 1).tradeIds;
            }
            return QStringList();
        };
        Item body = ring();
        body.category = u"Body Armour"_s;
        QCOMPARE(idOf(ring()), QStringList{u"explicit.stat_809229260"_s});
        QCOMPARE(idOf(body), QStringList{u"explicit.stat_3484657501"_s});
    }
    void limits()
    {
        const ModifierSearch search(ring(), gameData());
        const auto filter = [&](const QString &words, std::optional<double> value) {
            return search.filter(search.find(words, 1).first(), value);
        };
        const StatFilter cold = filter(u"cold res"_s, 35);
        QVERIFY(cold.enabled);
        QCOMPARE(cold.roll->min, 35.);
        QVERIFY(!cold.roll->max);
        QVERIFY(!filter(u"cold res"_s, std::nullopt).roll->min);
        // Less is better here, which the opposite wording turns into more.
        const StatFilter reduced = filter(u"reduced attribute req"_s, 20);
        QCOMPARE(reduced.roll->min, 20.);
        QVERIFY(reduced.roll->inverted);
        const StatFilter increased = filter(u"increased attribute req"_s, 20);
        QCOMPARE(increased.roll->max, 20.);
        QVERIFY(!increased.roll->min);
    }
    /// Whatever is offered must be something the site can be asked for.
    void allEntriesHaveIds()
    {
        const ModifierSearch search(ring(), gameData());
        QVERIFY(search.entries().size() > 1'000);
        for (int i = 0; i < search.entries().size(); ++i)
            QVERIFY2(!search.filter(i, 1).tradeIds.isEmpty(), qPrintable(search.entries().at(i).matcher.text));
    }
    void newerThanThePack()
    {
        const auto live = LiveTradeData::fromJson(
            R"({"result": [{"id": "explicit", "entries": [
                {"id": "explicit.stat_1", "text": "+#% to Invented [Thing|Things]"},
                {"id": "explicit.stat_2", "text": "+#% to [Resistances|Cold Resistance]"},
                {"id": "explicit.stat_3", "text": "Bow Attacks fire # additional Rune Arrows"}]}]})",
            R"({"result": [{"id": "x", "entries": [{"type": "Ruby Ring"}]}]})");
        QVERIFY(live.ok());
        QVERIFY(texts(ModifierSearch(ring(), gameData()), u"invented"_s).isEmpty());
        const ModifierSearch search(ring(), gameData(), &live.value());
        QCOMPARE(texts(search, u"invented things"_s), QStringList{u"#% to Invented Things"_s});
        QCOMPARE(search.filter(search.find(u"invented"_s, 1).first(), 5).tradeIds, QStringList{u"explicit.stat_1"_s});
        // What the pack has stays as it is, and is offered once.
        QCOMPARE(texts(search, u"cold res"_s).count(u"#% to Cold Resistance"_s), 1);
        QVERIFY(search.filter(search.find(u"cold res"_s, 1).first(), 5).tradeIds != QStringList{u"explicit.stat_2"_s});
    }
    /// With the current answers of the trade site, if there are any at hand.
    void currentLists()
    {
        const QDir directory(qEnvironmentVariable("EC_LIVE"));
        QFile stats(directory.filePath(u"stats.json"_s));
        QFile items(directory.filePath(u"items.json"_s));
        if (qEnvironmentVariableIsEmpty("EC_LIVE") || !stats.open(QIODevice::ReadOnly) || !items.open(QIODevice::ReadOnly))
            QSKIP("EC_LIVE is not set");
        const auto live = LiveTradeData::fromJson(stats.readAll(), items.readAll());
        QVERIFY(live.ok());
        const ModifierSearch before(ring(), gameData());
        const ModifierSearch search(ring(), gameData(), &live.value());
        qInfo() << before.entries().size() << "entries from the pack," << search.entries().size() << "with the lists";
        QSet<QString> offered;
        for (int i = 0; i < search.entries().size(); ++i)
            offered.insert(search.filter(i, std::nullopt).text);
        QStringList missing;
        for (auto it = live.value().stats().cbegin(); it != live.value().stats().cend(); ++it) {
            if (it->contains(u"explicit"_s) && !offered.contains(it.key()) && !gameData().findStat(it.key()))
                missing << it.key();
        }
        QCOMPARE(missing, QStringList());
    }
    void speed()
    {
        const Item item = ring();
        QBENCHMARK { QVERIFY(!ModifierSearch(item, gameData()).find(u"cold res"_s, 30).isEmpty()); }
    }
    void freeSlots()
    {
        const QString text = fixture(u"items/rare-ring"_s);
        QCOMPARE(freeModifiers(parse(text)), 1);
        // Without the headers, the game does not tell prefixes from suffixes.
        QString plain = text;
        plain.remove(QRegularExpression(u"\\{ [^\\n]*\\n"_s));
        plain.replace(u"+25(20-30)% to Fire Resistance"_s, u"+25% to Fire Resistance (implicit)"_s);
        QVERIFY(plain != text);
        QCOMPARE(freeModifiers(parse(plain)), 1);
        QCOMPARE(freeModifiers(parse(fixture(u"ee2/unique-item"_s))), 0);
        // These can become rare. A prefix and a suffix leave four of six.
        const Item magic = parse(fixture(u"ee2/magic-item"_s));
        QCOMPARE(freeModifiers(magic), 4);
        QVERIFY(!freeAffixes(magic)); // As a magic item it is full.
        QCOMPARE(freeModifiers(parse(fixture(u"ee2/normal-item"_s))), 6);
        Item charm = magic;
        charm.category = u"Charm"_s; // Never rare.
        QCOMPARE(freeModifiers(charm), 0);
        Item jewel = magic;
        jewel.category = u"Jewel"_s;
        QCOMPARE(freeModifiers(jewel), 2);
        Item corrupted = magic;
        corrupted.corrupted = true;
        QCOMPARE(freeModifiers(corrupted), 0);
    }
};

QTEST_GUILESS_MAIN(TestModifierSearch)
#include "tst_modifiersearch.moc"
