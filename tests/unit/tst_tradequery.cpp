#include "core/item/itemparser.h"
#include "core/pricing/presets.h"
#include "core/pricing/tradequery.h"
#include "testdata.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace ec;

class TestTradeQuery : public QObject {
    Q_OBJECT

    static Item item(const QString &name)
    {
        const auto item = ItemParser(gameData()).parse(fixture(name));
        if (!item)
            qFatal("%s", qPrintable(item.error().detail));
        return item.value();
    }
    static QJsonObject query(const Preset &preset, const ListingOptions &options = {})
    {
        return makeSearchQuery(preset, options, gameData()).value("query"_L1).toObject();
    }
    static QJsonObject query(const QString &name, qsizetype preset = 0)
    {
        return query(makePresets(item(name), gameData(), {}).at(preset));
    }
    static QJsonValue at(QJsonValue json, const QString &path)
    {
        for (const QString &key : path.split(u'.'))
            json = json.toObject().value(key);
        return json;
    }
    static QJsonArray types(const QJsonObject &query)
    {
        QJsonArray out;
        for (const QJsonValueConstRef group : query.value("stats"_L1).toArray())
            out << group.toObject().value("type"_L1);
        return out;
    }

private Q_SLOTS:
    /// The trade site accepted this very search.
    void documentedSearch()
    {
        QFile file(QStringLiteral(EC_FIXTURES "/queries/rare-ring-pseudo.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto expected = QJsonDocument::fromJson(file.readAll());
        const auto presets = makePresets(item(u"items/rare-ring"_s), gameData(), {});
        const auto actual = QJsonDocument(makeSearchQuery(presets.first(), {}, gameData()));
        QCOMPARE(QString::fromUtf8(actual.toJson()), QString::fromUtf8(expected.toJson()));
    }
    void baseItem()
    {
        const auto json = query(u"items/rare-ring"_s, 1);
        QCOMPARE(json.value("type"_L1), u"Ruby Ring"_s);
        QCOMPARE(at(json, u"filters.type_filters.filters.ilvl.min"_s), 80);
        QVERIFY(at(json, u"filters.type_filters.filters.category"_s).isUndefined());
        QCOMPARE(at(json, u"filters.misc_filters.filters.fractured_item.option"_s), u"false"_s);
    }
    void unique()
    {
        const auto json = query(u"ee2/unique-item"_s);
        QCOMPARE(json.value("name"_L1), u"The Eternal Spark"_s);
        QCOMPARE(json.value("type"_L1), u"Crystal Focus"_s);
        QCOMPARE(at(json, u"filters.type_filters.filters.rarity.option"_s), u"unique"_s);
    }
    void weapon()
    {
        Preset preset = makePresets(item(u"ee2/rare-item"_s), gameData(), {}).first();
        auto json = query(preset);
        QCOMPARE(at(json, u"filters.type_filters.filters.category.option"_s), u"weapon.bow"_s);
        QVERIFY(at(json, u"filters.equipment_filters.filters.edps.min"_s).toDouble() > 0);
        QVERIFY(at(json, u"filters.equipment_filters.filters.pdps"_s).isUndefined()); // Disabled.
        QVERIFY(!types(json).contains(u"not"_s));

        const auto edps = std::ranges::find(preset.stats, StatFilter::Property::ElementalDps, &StatFilter::property);
        QVERIFY(edps != preset.stats.end());
        edps->element = StatFilter::Element::Fire;
        json = query(preset);
        QVERIFY(types(json).contains(u"not"_s));
        const QByteArray text = QJsonDocument(json).toJson();
        const auto ids = [](const QString &ref) {
            return gameData().findStatByRef(ref)->stats.front()->tradeIds.value(u"explicit"_s).first().toUtf8();
        };
        QVERIFY(text.contains(ids(u"Adds # to # Cold Damage"_s)));
        QVERIFY(!text.contains(ids(u"Adds # to # Fire Damage"_s)));
    }
    void valuesWithTheOppositeSign()
    {
        // "20% reduced Attribute Requirements" is -20% increased on the site, where less is better.
        const auto json = query(u"ee2/wand-rare-item"_s);
        QJsonObject found;
        for (const QJsonValueConstRef entry : at(json.value("stats"_L1).toArray().first(), u"filters"_s).toArray()) {
            if (at(entry, u"id"_s) == u"explicit.stat_3639275092"_s)
                found = entry.toObject();
        }
        QCOMPARE(found.value("value"_L1), (QJsonObject{{"max"_L1, -20}}));
        QCOMPARE(found.value("disabled"_L1), true);
    }
    void waystone()
    {
        const auto json = query(u"ee2/rare-map"_s);
        QCOMPARE(at(json, u"filters.map_filters.filters.map_tier"_s), (QJsonObject{{"min"_L1, 14}, {"max"_L1, 14}}));
        QCOMPARE(at(json, u"filters.type_filters.filters.category.option"_s), u"map"_s);
        QVERIFY(at(json, u"filters.map_filters.filters.map_packsize"_s).isUndefined());
    }
    void severalIdsMeanAnyOfThem()
    {
        Preset preset;
        StatFilter filter;
        filter.tradeIds = {u"explicit.a"_s, u"explicit.b"_s};
        filter.enabled = true;
        filter.option = 7;
        preset.stats = {filter};
        const QJsonObject group = query(preset).value("stats"_L1).toArray().at(1).toObject();
        QCOMPARE(group.value("type"_L1), u"count"_s);
        QCOMPARE(at(group, u"value.min"_s), 1);
        QCOMPARE(at(group.value("filters"_L1).toArray().at(1), u"id"_s), u"explicit.b|7"_s);
    }
    void listingOptions()
    {
        const auto json = query(Preset{}, {.status = u"online"_s, .currency = u"divine"_s, .listed = u"1day"_s, .collapse = false});
        QCOMPARE(at(json, u"status.option"_s), u"online"_s);
        QCOMPARE(at(json, u"filters.trade_filters.filters.price.option"_s), u"divine"_s);
        QCOMPARE(at(json, u"filters.trade_filters.filters.indexed.option"_s), u"1day"_s);
        QVERIFY(at(json, u"filters.trade_filters.filters.collapse"_s).isUndefined());
    }
    void exchange()
    {
        const auto json = makeExchangeQuery(u"divine"_s, {u"exalted"_s, u"chaos"_s}, u"online"_s);
        QCOMPARE(at(json, u"query.want"_s), QJsonArray{u"divine"_s});
        QCOMPARE(at(json, u"query.have"_s), (QJsonArray{u"exalted"_s, u"chaos"_s}));
        QVERIFY(at(json, u"query.minimum"_s).isUndefined());
        QCOMPARE(at(makeExchangeQuery(u"divine"_s, {}, u"online"_s, 20), u"query.minimum"_s), 20);
    }
    /// Every id that we send has to be one of the data pack, never an empty one.
    void everyFixtureGivesAValidSearch()
    {
        for (const QString &file : QDir(QStringLiteral(EC_FIXTURES "/ee2")).entryList({u"*.txt"_s})) {
            if (file.startsWith("meta-"_L1))
                continue; // Not in the pack.
            const Item parsed = item(u"ee2/"_s + QFileInfo(file).baseName());
            const auto presets = makePresets(parsed, gameData(), {});
            QVERIFY(!presets.isEmpty());
            for (const Preset &preset : presets) {
                for (const StatFilter &filter : preset.stats) {
                    QVERIFY2(filter.property != StatFilter::Property::None || !filter.tradeIds.isEmpty(),
                             qPrintable(file + u": "_s + filter.ref));
                    QVERIFY(!filter.roll || !filter.roll->min || !filter.roll->max
                            || *filter.roll->min <= *filter.roll->max);
                }
                const QJsonObject json = query(preset);
                QVERIFY(!json.value("type"_L1).toString().isEmpty() || preset.item.useCategory);
            }
        }
    }
};

QTEST_APPLESS_MAIN(TestTradeQuery)
#include "tst_tradequery.moc"
