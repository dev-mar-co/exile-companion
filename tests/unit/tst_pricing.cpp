// Cases marked EE2 come from the tests of Exiled Exchange 2 (MIT, see data/NOTICE).

#include "core/item/itemparser.h"
#include "core/item/statmatcher.h"
#include "core/pricing/itemfilters.h"
#include "core/pricing/presets.h"
#include "core/pricing/properties.h"
#include "core/pricing/pseudostats.h"
#include "core/pricing/statfilters.h"
#include "testdata.h"

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace ec;
using Hidden = StatFilter::Hidden;
using Property = StatFilter::Property;
using Precision = FilterRoll::Precision;
using Kind = Preset::Kind;

class TestPricing : public QObject {
    Q_OBJECT

    static Item parseText(const QString &text)
    {
        const auto item = ItemParser(gameData()).parse(text);
        if (!item)
            qFatal("%s %s", qPrintable(item.error().code), qPrintable(item.error().detail));
        return item.value();
    }
    static Item item(const QString &name) { return parseText(fixture(name)); }
    static QList<Preset> presets(const Item &item, const FilterOptions &options = {})
    {
        return makePresets(item, gameData(), options);
    }
    static const StatFilter *find(const QList<StatFilter> &filters, const QString &ref,
                                  std::optional<StatFilter::Tag> tag = {})
    {
        const auto it = std::ranges::find_if(
            filters, [&](const StatFilter &f) { return f.ref == ref && (!tag || f.tag == *tag); });
        return it == filters.end() ? nullptr : &*it;
    }
    /// A ring with one modifier line each, all of them explicit.
    static QList<StatFilter> pseudos(const QStringList &lines, ModifierType type = ModifierType::Explicit,
                                     QList<StatTotal> *rest = nullptr)
    {
        Item ring = item(u"items/rare-ring"_s);
        ring.modifiers.clear();
        const StatMatching matching(gameData(), nullptr);
        for (const QString &line : lines) {
            Modifier modifier;
            modifier.type = type;
            modifier.stats = matching.match({line}, {type, ring.category, ring.rarity, ring.base->ref}).stats;
            ring.modifiers << modifier;
        }
        ring.stats = totalStats(ring.modifiers);
        QList<StatTotal> stats = ring.stats;
        QList<StatFilter> filters;
        addPseudoFilters(filters, stats, ring, gameData(), 0);
        if (rest)
            *rest = stats;
        return filters;
    }

private Q_SLOTS:
    void rounding()
    {
        QCOMPARE(roundRoll(80.999999999999, Precision::Whole, Rounding::Down), 81.);
        QCOMPARE(roundRoll(81.000000000001, Precision::Whole, Rounding::Up), 81.);
        QCOMPARE(roundRoll(15.95, Precision::Hundredths, Rounding::TowardsZero), 15.95); // EE2
        QCOMPARE(roundRoll(1.359, Precision::Automatic, Rounding::Down), 1.35);
        QCOMPARE(roundRoll(7.59, Precision::Automatic, Rounding::Down), 7.5);
        QCOMPARE(roundRoll(12.7, Precision::Automatic, Rounding::Up), 13.);
        QCOMPARE(roundRoll(-3.2, Precision::Whole, Rounding::TowardsZero), -3.);
    }

    // --- Tolerance

    void toleranceOfRares()
    {
        const auto filters = presets(item(u"items/rare-ring"_s)).first().stats;
        const auto *rarity = find(filters, u"#% increased Rarity of Items found"_s);
        QVERIFY(rarity);
        QCOMPARE(rarity->roll->min, 9.);
        QVERIFY(!rarity->roll->max);
        QCOMPARE(rarity->roll->defaults.max, 11.);
        // 10% less would be 117, but no such item gives less than 119.
        QCOMPARE(find(filters, u"+# total maximum Life"_s)->roll->min, 119.);
    }
    void toleranceOfUniques()
    {
        const auto filters = presets(item(u"ee2/unique-item"_s)).first().stats;
        const auto *total = find(filters, u"#% to Lightning Resistance"_s);
        QVERIFY(total);
        QCOMPARE(total->roll->min, 25.); // 26 of 20 to 30, less 1.
        QCOMPARE(total->roll->bounds->max, 30.);
        QCOMPARE(total->hidden, Hidden::No);
        const auto *constant = find(filters, u"#% to Maximum Lightning Resistance"_s);
        QVERIFY(constant);
        QCOMPARE(constant->hidden, Hidden::ConstantRoll);
        QVERIFY(!constant->roll->min);
    }
    void reducedValuesAreShownPositive()
    {
        const auto filters = presets(item(u"ee2/wand-rare-item"_s)).first().stats;
        const auto it = std::ranges::find_if(
            filters, [](const StatFilter &f) { return f.text == "#% reduced Attribute Requirements"_L1; });
        QVERIFY(it != filters.end());
        QCOMPARE(it->roll->value, 20.);
        QVERIFY(it->roll->inverted);
    }

    // --- Presets

    void presetKinds_data()
    {
        QTest::addColumn<QList<Kind>>("kinds");
        const QList<Kind> exact{Kind::Exact}, pseudo{Kind::Pseudo}, both{Kind::Pseudo, Kind::BaseItem};
        QTest::newRow("ee2/normal-item") << exact;
        QTest::newRow("ee2/requires-one-attribute") << exact; // Unidentified.
        QTest::newRow("ee2/two-line-one-implicit-item") << exact;
        QTest::newRow("ee2/uncut-skill-gem") << exact;
        QTest::newRow("ee2/unique-item") << pseudo;
        QTest::newRow("ee2/item-all-the-modifier-types") << pseudo; // Corrupted.
        QTest::newRow("ee2/armour-high-value-rare-item") << pseudo; // 20% quality.
        QTest::newRow("ee2/magic-item") << pseudo;                  // Low level.
        QTest::newRow("ee2/fractured-item") << both;
        QTest::newRow("items/rare-ring") << both;
    }
    void presetKinds()
    {
        QList<Kind> kinds;
        for (const Preset &preset : presets(item(QString::fromUtf8(QTest::currentDataTag()))))
            kinds << preset.kind;
        QTEST(kinds, "kinds");
    }
    void baseItemKeepsOnlyWhatIsFractured()
    {
        const auto all = presets(item(u"ee2/fractured-item"_s));
        const auto &filters = all.last().stats;
        const auto *fractured = find(filters, u"Adds # to # Physical Damage"_s);
        QVERIFY(fractured);
        QCOMPARE(fractured->tag, StatFilter::Tag::Fractured);
        QVERIFY(fractured->enabled);
        QVERIFY(!find(filters, u"#% increased Physical Damage"_s));
        QVERIFY(!all.last().item.fractured); // Does not exclude fractured items.
        QVERIFY(all.last().item.itemLevel->enabled);
        QVERIFY(!all.last().item.useCategory);
    }
    void enableAllLeavesHiddenFiltersAlone()
    {
        const auto all = presets(item(u"items/rare-ring"_s), {.tolerance = 10, .enableAll = true});
        for (const StatFilter &filter : all.first().stats)
            QCOMPARE(filter.enabled, filter.hidden == Hidden::No);
    }
    void craftedModifiersAreOfferedOnTheirOwn()
    {
        // Counted as explicit in DPS, and kept as a hidden filter.
        const auto filters = presets(item(u"ee2/fractured-item"_s)).first().stats;
        const auto *fractured = find(filters, u"Adds # to # Physical Damage"_s);
        QVERIFY(fractured);
        QCOMPARE(fractured->hidden, Hidden::Crafting);
        QVERIFY(!fractured->enabled);
        QCOMPARE(fractured->roll->value, 45.); // 32 to 59 is 45.5 on average.
    }

    // --- Totals

    void pseudo_data() // EE2
    {
        QTest::addColumn<QStringList>("lines");
        QTest::addColumn<QList<std::pair<QString, double>>>("expected");
        using List = QList<std::pair<QString, double>>;
        const QString elements = u"#% total Elemental Resistance"_s;
        QTest::newRow("one") << QStringList{u"+25% to Fire Resistance"_s}
                             << List{{elements, 25}, {u"#% total to Fire Resistance"_s, 25}};
        QTest::newRow("same twice") << QStringList{u"+25% to Fire Resistance"_s, u"+25% to Fire Resistance"_s}
                                    << List{{elements, 50}, {u"#% total to Fire Resistance"_s, 50}};
        QTest::newRow("highest element") << QStringList{u"+25% to Fire Resistance"_s, u"+50% to Cold Resistance"_s}
                                         << List{{elements, 75}, {u"#% total to Cold Resistance"_s, 50}};
        QTest::newRow("life and strength") << QStringList{u"+25 to maximum Life"_s, u"+25 to Strength"_s}
                                           << List{{u"+# total to Strength"_s, 25}, {u"+# total maximum Life"_s, 75}};
        QTest::newRow("strength alone") << QStringList{u"+25 to Strength"_s} << List{{u"+# total to Strength"_s, 25}};
        // Our own.
        QTest::newRow("tie") << QStringList{u"+25% to Fire Resistance"_s, u"+25% to Cold Resistance"_s}
                             << List{{elements, 50}};
        QTest::newRow("all elements")
            << QStringList{u"+10% to all Elemental Resistances"_s, u"+25% to Fire Resistance"_s}
            << List{{u"#% total to all Elemental Resistances"_s, 10}, {elements, 55}, {u"#% total to Fire Resistance"_s, 35}};
        QTest::newRow("chaos counts apart") << QStringList{u"+17% to Fire and Chaos Resistances"_s}
                                            << List{{elements, 17}, {u"#% total to Fire Resistance"_s, 17},
                                                    {u"#% total to Chaos Resistance"_s, 17}};
        QTest::newRow("all attributes") << QStringList{u"+12 to all Attributes"_s}
                                        << List{{u"+# total to all Attributes"_s, 12}};
    }
    void pseudo()
    {
        QFETCH(QStringList, lines);
        QList<StatTotal> rest;
        QList<std::pair<QString, double>> actual;
        for (const StatFilter &filter : pseudos(lines, ModifierType::Explicit, &rest)) {
            QVERIFY(filter.roll);
            QCOMPARE(filter.tradeIds.size(), 1);
            actual.append({filter.ref, filter.roll->value});
        }
        QTEST(actual, "expected");
        QVERIFY(rest.isEmpty()); // Nothing is asked for twice.
    }
    void pseudoDefaults()
    {
        QVERIFY(find(pseudos({u"+10% to Chaos Resistance"_s}), u"#% total to Chaos Resistance"_s)->enabled);
        const auto augment = pseudos({u"+10% to Chaos Resistance"_s}, ModifierType::Augment);
        QVERIFY(!augment.first().enabled);
        QCOMPARE(augment.first().hidden, Hidden::AugmentOnly);
        QVERIFY(pseudos({u"30% increased Movement Speed"_s}).first().enabled);
        QVERIFY(!pseudos({u"30% increased Movement Speed"_s}, ModifierType::Implicit).first().enabled);
    }
    void tabletUses()
    {
        const auto filters = presets(item(u"ee2/two-line-one-implicit-item"_s)).first().stats;
        const auto *uses = find(filters, u"# uses remaining"_s);
        QVERIFY(uses && uses->enabled);
        QCOMPARE(uses->roll->min, 17.);
        QCOMPARE(uses->tradeIds, QStringList{u"pseudo.pseudo_number_of_uses_remaining"_s});
    }

    // --- Values of the item

    void fullQuality()
    {
        Item weapon = item(u"ee2/fractured-item"_s); // 543 at 25%, modifiable.
        const PropertyStats stats{{u"Adds # to # Physical Damage"_s}, {u"#% increased Physical Damage"_s}};
        QCOMPARE(atFullQuality(543, stats, weapon).value, 543.);
        weapon.quality = std::nullopt;
        QCOMPARE(atFullQuality(543, stats, weapon).value, 543 * 1.2);
        weapon.quality = 10;
        QCOMPARE(atFullQuality(550, stats, weapon).value, 600.);
        weapon.corrupted = true;
        QCOMPARE(atFullQuality(550, stats, weapon).value, 550.);
    }
    void boundsFollowTheRolls()
    {
        Item boots = item(u"ee2/requires-one-attribute"_s);
        const StatMatching matching(gameData(), nullptr);
        Modifier modifier;
        modifier.stats = matching.match({u"50(40-60)% increased Energy Shield"_s}, {modifier.type, boots.category, boots.rarity, {}}).stats;
        QCOMPARE(modifier.stats.size(), 1);
        boots.modifiers = {modifier};
        boots.stats = totalStats(boots.modifiers);
        const auto roll = atFullQuality(150, {{}, {u"#% increased Energy Shield"_s}}, boots);
        QCOMPARE(roll.value, 180.);
        QCOMPARE(roll.min, 168.);
        QCOMPARE(roll.max, 192.);
    }
    void weaponDamage()
    {
        // 48.5 physical at no quality, 86 elemental, 1.2 attacks per second.
        const auto filters = presets(item(u"ee2/rare-item"_s)).first().stats;
        const auto dps = [&](const QString &ref) { return find(filters, ref)->roll->value; };
        QCOMPARE(dps(u"Physical DPS: #"_s), 69.);  // 48.5 * 1.2 * 1.2 = 69.84
        QCOMPARE(dps(u"Elemental DPS: #"_s), 103.); // 103.2
        QCOMPARE(dps(u"Total DPS: #"_s), 173.);     // 173.04
        QVERIFY(!find(filters, u"Physical DPS: #"_s)->enabled);
        QVERIFY(find(filters, u"Elemental DPS: #"_s)->enabled);
        QCOMPARE(find(filters, u"Elemental DPS: #"_s)->elements.size(), 4);
        QVERIFY(!find(filters, u"Adds # to # Fire Damage"_s));
        QVERIFY(find(filters, u"# to Accuracy Rating"_s));
    }
    void physicalWeapon()
    {
        const auto filters = presets(item(u"ee2/high-damage-rare-item"_s)).first().stats;
        QVERIFY(find(filters, u"Physical DPS: #"_s)->enabled);
        QVERIFY(!find(filters, u"Total DPS: #"_s));
        const auto *reload = find(filters, u"Reload Time: #"_s);
        QCOMPARE(reload->roll->value, 0.6);
        QVERIFY(reload->roll->max && !reload->roll->min); // Less is better.
    }
    void critKeepsItsDecimals() // EE2
    {
        const auto filters = presets(item(u"ee2/high-crit-weapon"_s)).first().stats;
        const auto *crit = find(filters, u"Critical Hit Chance: #%"_s);
        QCOMPARE(crit->roll->value, 15.95);
        QCOMPARE(crit->roll->defaults.min, 15.89); // 4.95 of 4.41 to 5: 10% of the 0.59.
    }
    void armour()
    {
        const auto filters = presets(item(u"ee2/blood-magic-helmet"_s)).first().stats;
        QVERIFY(find(filters, u"Evasion Rating: #"_s));
        QVERIFY(!find(filters, u"# to Evasion Rating"_s));
    }

    // --- Free modifiers

    void freeModifiers_data()
    {
        QTest::addColumn<int>("prefixes");
        QTest::addColumn<int>("suffixes");
        QTest::newRow("ee2/rare-item") << 0 << 2;
        QTest::newRow("ee2/wand-rare-item") << 1 << 1;
        QTest::newRow("ee2/fractured-item") << -1 << -1;             // Full.
        QTest::newRow("ee2/item-all-the-modifier-types") << -1 << -1; // Corrupted.
        QTest::newRow("ee2/normal-item") << -1 << -1;
        QTest::newRow("items/rare-ring") << 1 << 0;
    }
    void freeModifiers()
    {
        const auto free = freeAffixes(item(QString::fromUtf8(QTest::currentDataTag())));
        QTEST(free ? free->prefixes : -1, "prefixes");
        QTEST(free ? free->suffixes : -1, "suffixes");
    }
    void limitsCanBeRaised() // EE2
    {
        Item ring = item(u"items/rare-ring"_s);
        const auto stats = StatMatching(gameData(), nullptr)
                               .match({u"+2 Prefix Modifiers allowed"_s, u"-1 Suffix Modifiers allowed"_s},
                                      {ModifierType::Implicit, ring.category, ring.rarity, {}})
                               .stats;
        QCOMPARE(stats.size(), 2);
        Modifier modifier;
        modifier.type = ModifierType::Implicit;
        modifier.stats = stats;
        ring.modifiers << modifier;
        ring.stats = totalStats(ring.modifiers);
        const auto free = freeAffixes(ring);
        QVERIFY(free);
        QCOMPARE(free->prefixes, 3); // 5 allowed, 2 used.
        QCOMPARE(free->suffixes, 0);
    }

    // --- Filters of the item

    void itemStates()
    {
        const auto clean = makeItemFilters(item(u"items/rare-ring"_s), false);
        QCOMPARE(clean.corrupted, false);
        QCOMPARE(clean.mirrored, false);
        QCOMPARE(clean.sanctified, false);
        QVERIFY(!clean.fractured);
        QVERIFY(clean.useCategory);
        const auto corrupted = makeItemFilters(item(u"ee2/item-all-the-modifier-types"_s), false);
        QVERIFY(!corrupted.corrupted);
        QCOMPARE(corrupted.twiceCorrupted, false);
        QVERIFY(!corrupted.sanctified);
        QVERIFY(corrupted.augmentSockets->enabled);
    }
    void unidentified() // EE2
    {
        Item ring = item(u"ee2/unidentified-tier"_s);
        QCOMPARE(makeItemFilters(ring, true).unidentifiedTier->value, 4.);
        QVERIFY(!makeItemFilters(ring, true).unidentifiedTier->enabled);
        ring.unidentifiedTier = 5;
        QVERIFY(makeItemFilters(ring, true).unidentifiedTier->enabled);
        ring.unidentifiedTier.reset();
        ring.rarity = Rarity::Unique;
        const auto unique = makeItemFilters(ring, true);
        QCOMPARE(unique.identified, false);
        QCOMPARE(unique.rarity, u"unique"_s);
        QVERIFY(unique.name.isEmpty());
        QVERIFY(!unique.useCategory);
    }
    void unknownBaseFallsBackToTheCategory()
    {
        QString text = fixture(u"ee2/normal-item"_s);
        text.replace(u"Divine Crown"_s, u"Brand New Crown"_s);
        const auto filters = makeItemFilters(parseText(text), true);
        QVERIFY(filters.useCategory);
        QCOMPARE(filters.category, u"Helmet"_s);
    }
    void trialPoints_data() // EE2
    {
        QTest::addColumn<QString>("base");
        QTest::addColumn<int>("level");
        QTest::addColumn<int>("points");
        const QString ultimatum = u"Inscribed Ultimatum"_s;
        const QString barya = u"Djinn Barya"_s;
        const auto row = [](const QString &base, int level, int points) {
            QTest::addRow("%s %d", qPrintable(base), level) << base << level << points;
        };
        for (const auto &[level, points] : {std::pair{1, 1}, {55, 1}, {70, 2}, {78, 3}, {100, 3}})
            row(ultimatum, level, points);
        for (const auto &[level, points] : {std::pair{1, 1}, {42, 1}, {48, 2}, {70, 3}, {78, 4}, {100, 4}})
            row(barya, level, points);
        row(u"Ruby Ring"_s, 80, 0);
    }
    void trialPoints()
    {
        QFETCH(QString, base);
        QFETCH(int, level);
        QTEST(ascendancyPoints(base, level), "points");
        QCOMPARE(areaLevelForPoints(u"Djinn Barya"_s, 3), 60);
        QCOMPARE(areaLevelForPoints(u"Djinn Barya"_s, 9), 75);
        QCOMPARE(areaLevelForPoints(u"Djinn Barya"_s, 0), 1);
    }
    void api()
    {
        const auto apiFor = [](const Item &item) { return tradeApi(item, presets(item).first()); };
        QCOMPARE(apiFor(item(u"ee2/uncut-skill-gem"_s)), TradeApi::Exchange);
        QCOMPARE(apiFor(item(u"items/rare-ring"_s)), TradeApi::Search);
        QCOMPARE(apiFor(item(u"ee2/normal-item"_s)), TradeApi::Search);
    }
};

QTEST_APPLESS_MAIN(TestPricing)
#include "tst_pricing.moc"
