#include "core/data/livetradedata.h"
#include "services/data/datalocation.h"
#include "testdata.h"

#include <QDir>
#include <QTemporaryDir>

using namespace Qt::StringLiterals;
using Namespace = ec::BaseItem::Namespace;

class TestGameData : public QObject {
    Q_OBJECT

    static void copyPack(const QString &target)
    {
        for (const QString &name : QDir(QStringLiteral(EC_DATA)).entryList(QDir::Files))
            QVERIFY(QFile::copy(QStringLiteral(EC_DATA "/") + name, target + u'/' + name));
    }

private Q_SLOTS:
    void findsItems()
    {
        const auto found = gameData().findItem(Namespace::Item, u"Divine Crown"_s);
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.first()->category, u"Helmet"_s);
        QVERIFY(found.first()->armour);
        QVERIFY(gameData().findItem(Namespace::Gem, u"Divine Crown"_s).isEmpty());
        QCOMPARE(gameData().findItem(Namespace::Item, u"Waystone (Tier 14)"_s).value(0)->mapTier, 14);
        QCOMPARE(gameData().findItem(Namespace::Item, u"Divine Orb"_s).value(0)->tradeTag, u"divine"_s);
    }
    void findsStats()
    {
        const auto *group = gameData().findStat(u"#% reduced Physical Damage"_s);
        QVERIFY(group);
        QVERIFY(gameData().findStatByRef(u"#% increased Physical Damage"_s));
        QVERIFY(!gameData().findStat(u"no such stat"_s));
    }
    void refusesAlteredPack()
    {
        QTemporaryDir dir;
        copyPack(dir.path());
        QVERIFY(ec::GameData::load(dir.path()));
        QFile items(dir.filePath(u"items.json"_s));
        QVERIFY(items.open(QIODevice::Append));
        items.write("\n");
        items.close();
        const auto data = ec::GameData::load(dir.path());
        QVERIFY(!data);
        QCOMPARE(data.error().code, u"data.checksum"_s);
    }
    void refusesOtherFormatAndMissingPack()
    {
        QTemporaryDir dir;
        QCOMPARE(ec::GameData::load(dir.path()).error().code, u"data.read"_s);
        QFile manifest(dir.filePath(u"manifest.json"_s));
        QVERIFY(manifest.open(QIODevice::WriteOnly));
        manifest.write(R"({"format": 99})");
        manifest.close();
        QCOMPARE(ec::GameData::load(dir.path()).error().code, u"data.format"_s);
    }
    void locatesPack()
    {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath(u"bin"_s));
        const QString bin = dir.filePath(u"bin"_s);
        QVERIFY(ec::datalocation::find(bin, u"en"_s).isEmpty());
        const QString pack = dir.filePath(u"share/exile-companion/data/en"_s);
        QVERIFY(QDir().mkpath(pack));
        copyPack(pack);
        QCOMPARE(ec::datalocation::find(bin, u"en"_s), pack);
    }
    void readsLiveData()
    {
        const QByteArray stats = R"json({"result":[{"id":"explicit","entries":[
            {"id":"explicit.a","text":"+# to [Spirit]"},
            {"id":"explicit.b","text":"#% increased [ItemRarity|Rarity] of Items"},
            {"id":"explicit.local","text":"# to Armour (Local)"},
            {"id":"explicit.global","text":"# to Armour"},
            {"id":"explicit.only","text":"#% increased Block (Local)"}]}]})json";
        const QByteArray items = R"({"result":[{"id":"weapon","entries":[
            {"type":"New Bow"},{"type":"Old Bow","name":"Some Unique","text":"Some Unique Old Bow"}]}]})";
        const auto live = ec::LiveTradeData::fromJson(stats, items);
        QVERIFY(live);
        const auto ids = [&](const QString &text) { return live.value().findStat(text).value(u"explicit"_s); };
        QCOMPARE(ids(u"# to Spirit"_s), QStringList{u"explicit.a"_s});
        QCOMPARE(ids(u"#% increased Rarity of Items"_s), QStringList{u"explicit.b"_s});
        QCOMPARE(ids(u"# to Armour"_s), QStringList{u"explicit.global"_s});
        QCOMPARE(ids(u"#% increased Block"_s), QStringList{u"explicit.only"_s});
        QVERIFY(live.value().hasItemType(u"New Bow"_s));
        QVERIFY(live.value().hasUnique(u"Some Unique"_s, u"Old Bow"_s));
        QVERIFY(!live.value().hasUnique(u"Some Unique"_s, u"New Bow"_s));
        QCOMPARE(ec::LiveTradeData::fromJson("<html>", "").error().code, u"trade.data"_s);
    }
};

QTEST_APPLESS_MAIN(TestGameData)
#include "tst_gamedata.moc"
