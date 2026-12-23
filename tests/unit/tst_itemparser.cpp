// The texts and expected values come from the tests of Exiled Exchange 2 (MIT,
// see data/NOTICE). Where its values were never checked there and contradict the
// item text, the text decides: the wand and the shield grant a skill, the shield
// has item level 54, and 381-705 damage is 543 on average.

#include "core/item/category.h"
#include "core/item/itemparser.h"
#include "testdata.h"

#include <algorithm>

using namespace Qt::StringLiterals;
using Generation = ec::Modifier::Generation;
using ec::ModifierType;

class TestItemParser : public QObject {
    Q_OBJECT

    static ec::Result<ec::Item> parseText(const QString &text) { return ec::ItemParser(gameData()).parse(text); }

    static ec::Item parse(const QString &name)
    {
        const auto item = parseText(fixture(name));
        if (!item)
            qFatal("%s: %s %s", qPrintable(name), qPrintable(item.error().code), qPrintable(item.error().detail));
        return item.value();
    }
    static int count(const ec::Item &item, auto predicate)
    {
        return int(std::ranges::count_if(item.modifiers, predicate));
    }
    static int count(const ec::Item &item, Generation generation)
    {
        return count(item, [=](const ec::Modifier &m) { return m.generation == generation; });
    }
    static int count(const ec::Item &item, ModifierType type)
    {
        return count(item, [=](const ec::Modifier &m) { return m.type == type; });
    }

private Q_SLOTS:
    void bases_data()
    {
        QTest::addColumn<QString>("base");
        QTest::addColumn<QString>("category");
        QTest::addColumn<int>("itemLevel");
        QTest::addColumn<int>("quality");
        QTest::addColumn<QList<int>>("requirements"); // level, str, dex, int
        QTest::addColumn<QList<int>>("modifiers");    // prefix, suffix, implicit, enchant, skill

        const auto row = [](const char *name, const char *base, const char *category, int level, int quality,
                            const QList<int> &requirements, const QList<int> &modifiers) {
            QTest::newRow(name) << QString::fromUtf8(base) << QString::fromUtf8(category) << level << quality
                                << requirements << modifiers;
        };
        row("normal-item", "Divine Crown", "Helmet", 81, 9, {75, 67, 0, 67}, {0, 0, 0, 0, 0});
        row("magic-item", "Temple Maul", "Two Hand Mace", 32, 0, {28, 57, 0, 0}, {1, 1, 0, 0, 0});
        row("rare-item", "Rider Bow", "Bow", 80, 0, {51, 0, 103, 0}, {3, 1, 0, 0, 0});
        row("unique-item", "The Eternal Spark", "Focus", 81, 0, {26, 0, 0, 43}, {0, 0, 0, 0, 0});
        row("rare-with-implicit", "Prismatic Ring", "Ring", 79, 0, {45, 0, 0, 0}, {1, 3, 1, 0, 0});
        row("high-damage-rare-item", "Siege Crossbow", "Crossbow", 82, 29, {79, 89, 89, 0}, {3, 3, 1, 0, 0});
        row("armour-high-value-rare-item", "Soldier Cuirass", "Body Armour", 80, 20, {65, 121, 0, 0}, {3, 3, 0, 0, 0});
        row("wand-rare-item", "Withered Wand", "Wand", 82, 0, {90, 0, 0, 125}, {2, 2, 0, 0, 1});
        row("normal-shield", "Polished Targe", "Targe", 54, 0, {54, 42, 42, 0}, {0, 0, 0, 0, 1});
        row("two-implicit-item", "Ornate Belt", "Belt", 80, 0, {59, 0, 0, 0}, {2, 3, 2, 0, 0});
        row("fractured-item", "Obliterator Bow", "Bow", 81, 25, {78, 0, 163, 0}, {3, 3, 1, 0, 0});
        row("fractured-item-no-mod-marked", "Obliterator Bow", "Bow", 81, 25, {78, 0, 163, 0}, {3, 3, 1, 0, 0});
        row("requires-one-attribute", "Dunerunner Sandals", "Boots", 68, 0, {0, 0, 0, 78}, {0, 0, 0, 0, 0});
        row("new-explicit-type-definitions", "Gold Amulet", "Amulet", 81, 0, {60, 0, 0, 0}, {3, 3, 1, 1, 0});
        row("item-all-the-modifier-types", "Gemini Crossbow", "Crossbow", 80, 20, {78, 89, 89, 0}, {3, 3, 1, 1, 1});
        row("spectre-inc-spirit", "Shrine Sceptre", "Sceptre", 79, 0, {72, 39, 0, 98}, {3, 3, 0, 0, 1});
        row("unidentified-base", "Volatile Wand", "Wand", 69, 0, {0, 0, 0, 113}, {0, 0, 0, 0, 1});
        row("bow-three-augments", "Obliterator Bow", "Bow", 80, 20, {78, 0, 163, 0}, {3, 3, 1, 0, 0});
        row("high-crit-weapon", "Spiny Talisman", "Talisman", 81, 0, {67, 258, 0, 195}, {1, 1, 0, 0, 0});
        row("blood-magic-helmet", "Mask of the Sanguimancer", "Helmet", 82, 0, {30, 0, 10, 10}, {0, 0, 0, 0, 0});
    }
    void bases()
    {
        const QString name = QString::fromUtf8(QTest::currentDataTag());
        const ec::Item item = parse(u"ee2/"_s + name);
        QTEST(item.base->ref, "base");
        QTEST(item.category, "category");
        QVERIFY(item.baseKnown);
        QTEST(item.itemLevel.value_or(0), "itemLevel");
        QTEST(item.quality.value_or(0), "quality");
        QList<int> requirements;
        if (const auto &r = item.requirements)
            requirements = {r->level, r->strength, r->dexterity, r->intelligence};
        QTEST(requirements, "requirements");
        const QList<int> modifiers{count(item, Generation::Prefix), count(item, Generation::Suffix),
                                   count(item, ModifierType::Implicit), count(item, ModifierType::Enchant),
                                   count(item, ModifierType::Skill)};
        QTEST(modifiers, "modifiers");
        QStringList unknown;
        for (const auto &line : item.unknownLines)
            unknown << line.text;
        QCOMPARE(unknown, QStringList());
    }

    void weapons_data()
    {
        QTest::addColumn<double>("physical");
        QTest::addColumn<double>("elemental");
        QTest::addColumn<double>("crit");
        QTest::addColumn<double>("speed");
        QTest::addColumn<double>("reload");
        QTest::newRow("magic-item") << 53.5 << 25.5 << 5. << 1.2 << 0.;
        QTest::newRow("rare-item") << 48.5 << 86. << 5. << 1.2 << 0.;
        QTest::newRow("high-damage-rare-item") << 728.5 << 0. << 5. << 2.07 << 0.6;
        QTest::newRow("fractured-item") << 543. << 0. << 9.4 << 1.15 << 0.;
        QTest::newRow("item-all-the-modifier-types") << 152.5 << 141.5 << 5. << 1.89 << 0.93;
        QTest::newRow("bow-three-augments") << 411. << 69.5 << 8.45 << 1.27 << 0.;
        QTest::newRow("high-crit-weapon") << 79.5 << 0. << 15.95 << 1.25 << 0.;
    }
    void weapons()
    {
        const ec::Item item = parse(u"ee2/"_s + QString::fromUtf8(QTest::currentDataTag()));
        QTEST(item.weapon.physical.value_or(0), "physical");
        QTEST(item.weapon.elemental(), "elemental");
        QTEST(item.weapon.critChance.value_or(0), "crit");
        QTEST(item.weapon.attacksPerSecond.value_or(0), "speed");
        QTEST(item.weapon.reloadTime.value_or(0), "reload");
    }

    void defences()
    {
        const ec::Item crown = parse(u"ee2/normal-item"_s);
        QCOMPARE(crown.defences.armour, 174);
        QCOMPARE(crown.defences.energyShield, 60);
        QVERIFY(!crown.defences.evasion);
        const ec::Item shield = parse(u"ee2/normal-shield"_s);
        QCOMPARE(shield.defences.armour, 71);
        QCOMPARE(shield.defences.evasion, 64);
        QCOMPARE(shield.defences.block, 25);
        QCOMPARE(parse(u"ee2/armour-high-value-rare-item"_s).defences.armour, 3075);
        QCOMPARE(parse(u"ee2/spectre-inc-spirit"_s).spirit, 152);
    }
    void sockets()
    {
        const auto sockets = parse(u"ee2/bow-three-augments"_s).sockets;
        QVERIFY(sockets);
        QCOMPARE(sockets->current, 3);
        QCOMPARE(sockets->usual, 2);
        // Without a socket line, a base that can have sockets has none yet.
        QCOMPARE(parse(u"ee2/rare-item"_s).sockets->current, 0);
        QVERIFY(!parse(u"ee2/rare-with-implicit"_s).sockets);
    }
    void states()
    {
        const ec::Item crossbow = parse(u"ee2/item-all-the-modifier-types"_s);
        QVERIFY(crossbow.corrupted && crossbow.fractured && !crossbow.isModifiable());
        const ec::Item ring = parse(u"ee2/unidentified-tier"_s);
        QVERIFY(ring.unidentified);
        QCOMPARE(ring.unidentifiedTier, 4);
        QCOMPARE(ring.category, u"Ring"_s);
        QVERIFY(parse(u"ee2/unidentified-base"_s).unidentified);
        QCOMPARE(parse(u"ee2/wand-rare-item"_s).note, u"~b/o 5 exalted"_s);
        QCOMPARE(parse(u"ee2/rare-item"_s).title, u"Oblivion Strike"_s);
    }
    void modifierHeaders()
    {
        const ec::Item item = parse(u"ee2/item-all-the-modifier-types"_s);
        const auto fractured = std::ranges::find(item.modifiers, ModifierType::Fractured, &ec::Modifier::type);
        QVERIFY(fractured != item.modifiers.end());
        QCOMPARE(fractured->name, u"Electrocuting"_s);
        QCOMPARE(fractured->tier, 2);
        QCOMPARE(fractured->generation, Generation::Prefix);
        QCOMPARE(fractured->tags, (QStringList{u"Damage"_s, u"Elemental"_s, u"Lightning"_s, u"Attack"_s}));
        QCOMPARE(count(item, ModifierType::Desecrated), 1);
        QCOMPARE(count(item, ModifierType::Augment), 1);
        QCOMPARE(count(parse(u"ee2/bow-three-augments"_s), ModifierType::Crafted), 1);
    }
    void ambiguousStat()
    {
        const ec::Item item = parse(u"ee2/blood-magic-helmet"_s);
        const auto stat = std::ranges::find_if(
            item.stats, [](const ec::StatTotal &total) { return total.stat->ref == "Blood Magic"_L1; });
        QVERIFY(stat != item.stats.end());
        QCOMPARE(stat->stat->tradeIds, (QHash<QString, QStringList>{{u"explicit"_s, {u"explicit.stat_2801937280"_s}}}));
    }
    void waystones()
    {
        const auto map = parse(u"ee2/rare-map"_s).waystone;
        QVERIFY(map);
        QCOMPARE(map->tier, 14);
        QCOMPARE(map->revives, 2);
        QCOMPARE(map->packSize, 34);
        QCOMPARE(map->rareMonsters, 28);
        QCOMPARE(map->dropChance, 75);
        const auto full = parse(u"ee2/rare-map-fake-all-props"_s).waystone;
        QCOMPARE(full->tier, 16);
        QCOMPARE(full->revives, 0);
        QCOMPARE(full->magicMonsters, 30);
        QCOMPARE(full->itemRarity, 17);
        QCOMPARE(full->monsterRarity, 32);
        QCOMPARE(full->effectiveness, 45);
    }
    void gems()
    {
        // The pack no longer has this gem, the trade site did.
        QCOMPARE(parseText(fixture(u"ee2/meta-skill-gem"_s)).error().code, u"item.unknown"_s);
        const auto live = ec::LiveTradeData::fromJson(
            R"({"result":[{"id":"explicit","entries":[{"id":"explicit.x","text":"x"}]}]})",
            R"({"result":[{"entries":[{"type":"Mirage Archer"}]}]})");
        const ec::Item gem =
            ec::ItemParser(gameData(), &live.value()).parse(fixture(u"ee2/meta-skill-gem"_s)).value();
        QCOMPARE(gem.base->ref, u"Mirage Archer"_s);
        QCOMPARE(gem.category, u"Gem"_s);
        QCOMPARE(gem.gemLevel, 14);
        QCOMPARE(gem.gemSockets, 4);
        QVERIFY(gem.stats.isEmpty() && !gem.rarity);
        QCOMPARE(parse(u"ee2/uncut-skill-gem"_s).base->ref, u"Uncut Skill Gem (Level 19)"_s);
        QCOMPARE(parse(u"ee2/uncut-spirit-gem"_s).base->ref, u"Uncut Spirit Gem (Level 16)"_s);
        QCOMPARE(parse(u"ee2/uncut-support-gem"_s).base->ref, u"Uncut Support Gem (Level 5)"_s);
    }

    /// The pack does not know "increased Charges" (seen in the EE2 data of v0.16.5).
    void gapInThePack()
    {
        const QString text = fixture(u"ee2/charm-quality"_s);
        const ec::Item offline = parse(u"ee2/charm-quality"_s);
        QCOMPARE(offline.base->ref, u"Silver Charm"_s);
        QCOMPARE(offline.quality, 14);
        QCOMPARE(offline.unknownLines.size(), 1);
        const auto live = ec::LiveTradeData::fromJson(
            R"({"result":[{"id":"explicit","entries":[
                {"id":"explicit.stat_1366840608","text":"#% increased Charges"}]}]})",
            R"({"result":[{"entries":[{"type":"Silver Charm"}]}]})");
        const ec::Item item = ec::ItemParser(gameData(), &live.value()).parse(text).value();
        QVERIFY(item.unknownLines.isEmpty());
        QCOMPARE(item.stats.size(), 3);
        QCOMPARE(item.stats.last().total()->value, 51.);
    }
    /// The game renamed this base. The category still follows from the item class.
    void renamedBase()
    {
        const ec::Item tablet = parse(u"ee2/two-line-one-implicit-item"_s);
        QVERIFY(!tablet.baseKnown);
        QCOMPARE(tablet.category, u"TowerAugment"_s);
        QVERIFY(tablet.corrupted);
        QVERIFY(tablet.unknownLines.isEmpty());
        QCOMPARE(tablet.stats.size(), 5);
    }

    // --- Our own cases

    void currencyStack()
    {
        const auto item = parseText(u"Item Class: Stackable Currency\nRarity: Currency\nDivine Orb\n--------\n"
                                    "Stack Size: 1,250/10\n--------\nRandomises values"_s);
        QVERIFY(item);
        QCOMPARE(item.value().base->tradeTag, u"divine"_s);
        QCOMPARE(item.value().stack->count, 1250);
        QCOMPARE(item.value().stack->max, 10);
    }
    void unusableItem()
    {
        const auto item = parseText(u"Item Class: Helmets\nRarity: Normal\nYou cannot use this item. Its stats will be "
                                    "ignored\n--------\nDivine Crown\n--------\nArmour: 174\n--------\nItem Level: 81"_s);
        QVERIFY(item);
        QCOMPARE(item.value().base->ref, u"Divine Crown"_s);
        QCOMPARE(item.value().defences.armour, 174);
    }
    void withoutDetailedDescriptions()
    {
        const auto item = parseText(u"Item Class: Rings\nRarity: Rare\nDoom Loop\nRuby Ring\n--------\nItem Level: 80\n"
                                    "--------\n+25% to Fire Resistance (implicit)\n--------\n+30 to maximum Life\n"
                                    "+12% to Cold Resistance\nMystery power"_s);
        QVERIFY(item);
        QCOMPARE(item.value().stats.size(), 3);
        QCOMPARE(count(item.value(), ModifierType::Implicit), 1);
        QCOMPARE(item.value().unknownLines.size(), 1);
    }
    void unknownModifierIsReported()
    {
        QString text = fixture(u"ee2/rare-item"_s);
        text.replace(u"15% increased Light Radius"_s, u"15% increased Mystery"_s);
        const auto item = parseText(text);
        QVERIFY(item);
        QCOMPARE(item.value().unknownLines.size(), 1);
        QCOMPARE(item.value().unknownLines.first().text, u"15% increased Mystery"_s);
    }
    void itemsNewerThanThePack()
    {
        QString text = fixture(u"ee2/rare-item"_s);
        text.replace(u"Rider Bow"_s, u"Brand New Bow"_s);
        const auto offline = parseText(text);
        QVERIFY(offline);
        QVERIFY(!offline.value().baseKnown);
        QCOMPARE(offline.value().category, u"Bow"_s);

        const auto live = ec::LiveTradeData::fromJson(
            R"({"result":[{"id":"explicit","entries":[{"id":"explicit.x","text":"x"}]}]})",
            R"({"result":[{"entries":[{"type":"Brand New Bow"},{"type":"New Shard"}]}]})");
        const ec::ItemParser parser(gameData(), &live.value());
        QVERIFY(parser.parse(text).value().baseKnown);

        const QString currency = u"Item Class: Stackable Currency\nRarity: Currency\nNew Shard\n--------\nStack Size: 2/20"_s;
        QCOMPARE(parseText(currency).error().code, u"item.unknown"_s);
        QCOMPARE(parser.parse(currency).value().stack->count, 2);
    }
    void notAnItem_data()
    {
        QTest::addColumn<QString>("text");
        QTest::newRow("empty") << QString();
        QTest::newRow("prose") << u"hello\nworld"_s;
        QTest::newRow("class only") << u"Item Class: Rings"_s;
        QTest::newRow("no name") << u"Item Class: Rings\nRarity: Rare"_s;
        QTest::newRow("separators") << u"--------\n--------\n"_s;
        QTest::newRow("cannot use only")
            << u"Item Class: Rings\nRarity: Rare\nYou cannot use this item. Its stats will be ignored"_s;
    }
    void notAnItem()
    {
        QFETCH(QString, text);
        QVERIFY(!parseText(text));
    }
    /// Any prefix of a real text must give an item or an error, never a crash.
    void truncatedTexts()
    {
        const QString text = fixture(u"ee2/item-all-the-modifier-types"_s);
        int items = 0;
        for (qsizetype length = 0; length <= text.size(); ++length)
            items += parseText(text.first(length)) ? 1 : 0;
        QVERIFY(items > 0);
    }
};

QTEST_APPLESS_MAIN(TestItemParser)
#include "tst_itemparser.moc"
