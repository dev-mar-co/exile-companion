#include "core/item/statmatcher.h"
#include "testdata.h"

using namespace Qt::StringLiterals;
using ec::ModifierType;

class TestStatMatcher : public QObject {
    Q_OBJECT

    static std::optional<ec::ItemStat> match(const QString &text, ModifierType type = ModifierType::Explicit,
                                             const QString &category = {}, const ec::LiveTradeData *live = nullptr)
    {
        return ec::StatMatching(gameData(), live)
            .matchOne(text, {type, category, ec::Rarity::Rare, {}});
    }

private Q_SLOTS:
    void rolls_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("ref");
        QTest::addColumn<double>("value");
        QTest::addColumn<double>("min");
        QTest::addColumn<double>("max");
        QTest::addColumn<bool>("legacy");
        const QString physical = u"#% increased Physical Damage"_s;
        QTest::newRow("range") << u"180(170-190)% increased Physical Damage"_s << physical << 180. << 170. << 190. << false;
        QTest::newRow("no range") << u"180% increased Physical Damage"_s << physical << 180. << 180. << 180. << false;
        QTest::newRow("opposite") << u"20(10-30)% reduced Physical Damage"_s << physical << -20. << -30. << -10. << false;
        QTest::newRow("legacy") << u"220(170-190)% increased Physical Damage"_s << physical << 220. << 170. << 220. << true;
        QTest::newRow("decimal") << u"+4.95(4.41-5)% to Critical Hit Chance"_s << u"#% to Critical Hit Chance"_s << 4.95 << 4.41 << 5. << false;
        QTest::newRow("average") << u"Adds 10(1-16) to 273(239-300) Lightning Damage"_s << u"Adds # to # Lightning Damage"_s << 141.5 << 120. << 158. << false;
    }
    void rolls()
    {
        QFETCH(QString, text);
        const auto stat = match(text, ModifierType::Explicit, u"Bow"_s);
        QVERIFY(stat);
        QTEST(stat->stat->ref, "ref");
        QVERIFY(stat->roll);
        QTEST(stat->roll->value, "value");
        QTEST(stat->roll->min, "min");
        QTEST(stat->roll->max, "max");
        QTEST(stat->roll->legacy, "legacy");
    }
    void negativeRange()
    {
        const auto stat = match(u"-12(-15--10)% to Fire Resistance"_s);
        QVERIFY(stat);
        QCOMPARE(stat->roll->value, -12.);
        QCOMPARE(stat->roll->min, -15.);
        QCOMPARE(stat->roll->max, -10.);
    }
    void unscalable()
    {
        const auto stat = match(u"Blood Magic — Unscalable Value"_s, ModifierType::Explicit, u"Helmet"_s);
        QVERIFY(stat);
        QCOMPARE(stat->stat->ref, u"Blood Magic"_s);
        QVERIFY(!stat->roll);
    }
    void option()
    {
        const auto stat = match(u"Upgrades Radius to Large"_s, ModifierType::Explicit, u"Jewel"_s);
        QVERIFY(stat);
        QVERIFY(stat->stat->option);
        QCOMPARE(stat->roll->option, 2.);
    }
    void unknown()
    {
        QVERIFY(!match(u"12% increased Nonsense"_s));
        // Known text, but the site has no such modifier of this type.
        QVERIFY(!match(u"180% increased Physical Damage"_s, ModifierType::Sanctum));
    }
    void multipleLinesAndReminders()
    {
        const ec::StatMatching matching(gameData(), nullptr);
        const auto result = matching.match({u"Adds a Mirror of Delirium to a Map"_s, u"17 uses remaining"_s,
                                            u"(Reminder that goes"_s, u"over two lines)"_s, u"Mystery"_s},
                                           {ModifierType::Implicit, u"TowerAugment"_s, ec::Rarity::Rare, {}});
        QCOMPARE(result.stats.size(), 1);
        QCOMPARE(result.unknownLines, QStringList{u"Mystery"_s});
        QCOMPARE(result.stats.first().roll->value, 17.);
    }
    void liveFallback()
    {
        const auto live = ec::LiveTradeData::fromJson(
            R"({"result":[{"id":"explicit","entries":[{"id":"explicit.new","text":"#% increased Nonsense"}]}]})",
            R"({"result":[{"entries":[{"type":"X"}]}]})");
        QVERIFY(live);
        const auto stat = match(u"+12(10-15)% increased Nonsense"_s, ModifierType::Explicit, {}, &live.value());
        QVERIFY(stat);
        QVERIFY(stat->live);
        QCOMPARE(stat->stat->tradeIds.value(u"explicit"_s), QStringList{u"explicit.new"_s});
        QCOMPARE(stat->roll->value, 12.);
        // The pack goes first.
        QVERIFY(!match(u"5% increased Physical Damage"_s, ModifierType::Explicit, u"Bow"_s, &live.value())->live);
    }
    void totals()
    {
        const auto modifier = [](const QString &line, ModifierType type, std::optional<double> increase = {}) {
            ec::Modifier m;
            m.type = type;
            m.increase = increase;
            m.stats = {*match(line, type, u"Ring"_s)};
            return m;
        };
        const auto totals = ec::totalStats({
            modifier(u"+20(10-25)% to Fire Resistance"_s, ModifierType::Explicit, 20),
            modifier(u"+7% to Fire Resistance"_s, ModifierType::Implicit),
            modifier(u"+11% to Fire Resistance"_s, ModifierType::Fractured),
        });
        QCOMPARE(totals.size(), 2);
        QCOMPARE(totals.at(0).type, ModifierType::Fractured);
        QCOMPARE(totals.at(0).total()->value, 35.); // 20 raised to 24, and 11.
        QCOMPARE(totals.at(0).total()->max, 41.);
        QCOMPARE(totals.at(1).type, ModifierType::Implicit);
        QCOMPARE(totals.at(1).total()->value, 7.);
    }
};

QTEST_APPLESS_MAIN(TestStatMatcher)
#include "tst_statmatcher.moc"
