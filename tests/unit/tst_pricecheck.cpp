#include "faketrade.h"
#include "testdata.h"

#include "app/price/pricecheck.h"
#include "services/trade/tradesite.h"

#include <QAbstractItemModelTester>
#include <QDesktopServices>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrlQuery>

using namespace Qt::StringLiterals;
using namespace ec;

class Browser : public QObject {
    Q_OBJECT
public:
    QList<QUrl> opened;
public Q_SLOTS:
    void open(const QUrl &url) { opened << url; }
};

class TestPriceCheck : public QObject {
    Q_OBJECT

    struct World {
        QTemporaryDir directory;
        FakeTrade trade;
        Settings settings{directory.filePath(u"settings.json"_s)};
        HttpClient http{u"Test"_s};
        TradeSite site{http, trade.url()};
        NinjaRates rates{http, trade.url()};
        PriceCheck check;

        World()
            : check(std::shared_ptr<const GameData>(std::shared_ptr<void>(), &gameData()), site, rates, settings,
                    directory.filePath(u"live"_s))
        {
            settings.setLeague(u"Standard"_s);
        }
        template<typename Row>
        QList<Row> rows(QAbstractItemModel *model)
        {
            QList<Row> out;
            for (int i = 0; i < model->rowCount(); ++i)
                out << model->data(model->index(i, 0), Qt::UserRole).value<Row>();
            return out;
        }
        QList<StatRow> lessUseful() { return rows<StatRow>(check.lessUsefulFilters()); }
        /// Both lists.
        QList<StatRow> stats() { return rows<StatRow>(check.statFilters()) + lessUseful(); }
        int suggestion(const QString &text, int changing = -1)
        {
            const auto found = check.findModifiers(text, changing);
            return found.isEmpty() ? -1 : found.first().id;
        }
        /// The filter for a stat in the last search that was sent, or an empty one.
        QJsonObject sent(const QString &id)
        {
            for (const QJsonValue &filter : trade.lastQuery("search")[u"stats"][0][u"filters"].toArray()) {
                if (filter[u"id"].toString() == id)
                    return filter.toObject();
            }
            return {};
        }
        QList<ListingRow> listings() { return rows<ListingRow>(check.listings()); }
        StatRow stat(const QString &text)
        {
            for (const StatRow &row : stats()) {
                if (row.text == text)
                    return row;
            }
            for (const StatRow &row : stats())
                qWarning().noquote() << row.text;
            qFatal("No filter %s", qPrintable(text));
        }
        ItemFilterRow itemFilter(const QString &key)
        {
            for (const ItemFilterRow &row : rows<ItemFilterRow>(check.itemFilters())) {
                if (row.key == key)
                    return row;
            }
            return {};
        }
        [[nodiscard]] qsizetype searches() const { return trade.to("search").size(); }
    };
    std::unique_ptr<World> m_world;
    Browser m_browser;

    static QString ring() { return fixture(u"items/rare-ring"_s); }
    static QString regal(int count = 7)
    {
        return u"Item Class: Stackable Currency\nRarity: Currency\nRegal Orb\n--------\nStack Size: %1/20\n"_s.arg(count);
    }

private Q_SLOTS:
    void initTestCase() { QDesktopServices::setUrlHandler(u"http"_s, &m_browser, "open"); }
    void init()
    {
        m_world = std::make_unique<World>();
        m_browser.opened.clear();
        for (QAbstractItemModel *model : {m_world->check.statFilters(), m_world->check.lessUsefulFilters(), m_world->check.itemFilters(),
                                          m_world->check.listings(), m_world->check.offers()})
            new QAbstractItemModelTester(model, QAbstractItemModelTester::FailureReportingMode::QtTest, model);
    }
    void cleanup() { m_world.reset(); }

    void rareItemWaitsForTheUser()
    {
        World &w = *m_world;
        w.check.check(ring());
        QCOMPARE(w.check.item().name, u"Dread Loop"_s);
        QCOMPARE(w.check.item().base, u"Ruby Ring"_s);
        QCOMPARE(w.check.item().rarity, u"rare"_s);
        QVERIFY(w.check.canSearch());
        QTest::qWait(100);
        QCOMPARE(w.searches(), 0);

        w.check.search();
        QVERIFY(w.check.isRunning());
        QTRY_VERIFY(!w.check.isRunning());
        QCOMPARE(w.searches(), 1);
        QCOMPARE(w.check.total(), 34);
        QCOMPARE(w.check.error(), QString());
        const ListingRow first = w.listings().first();
        QCOMPARE(first.amount, u"20"_s);
        QCOMPARE(first.currency, u"exalted"_s);
        QCOMPARE(first.listings, 2);
        QCOMPARE(first.item.name, u"Invented Loop"_s);
        QCOMPARE(first.item.modifiers.size(), 3);
    }
    void itemForSaleAsTheGameShowsIt()
    {
        const auto text = [](const QList<TextPart> &parts) {
            QString out;
            for (const TextPart &part : parts)
                out += part.text;
            return out;
        };
        const auto card = [](int n) {
            return itemCard(listedItem(QJsonDocument::fromJson(FakeTrade::item(n)).object()));
        };
        const ItemCard bow = card(2);
        QCOMPARE(bow.name, u"Frosted Makeshift Crossbow of Success"_s);
        QCOMPARE(bow.base, QString());
        QCOMPARE(bow.rarity, u"magic"_s);
        QCOMPARE(bow.itemClass, u"Crossbow"_s);
        QCOMPARE(text(bow.properties.at(0).parts), u"Physical Damage: 6-11"_s);
        QCOMPARE(bow.properties.at(1).parts.last(), (TextPart{u"3-4"_s, u"cold"_s}));
        QCOMPARE(text(bow.modifiers.at(0).parts), u"Adds 3(2-3) to 4(4-6) Cold Damage"_s);
        QCOMPARE(bow.modifiers.at(0).affix, u"prefix"_s);
        QCOMPARE(bow.modifiers.at(0).tier, u"T10"_s);
        QCOMPARE(text(bow.modifiers.at(1).parts), u"Gain 5(4-6) Life per enemy killed"_s);
        QCOMPARE(bow.modifiers.at(1).tier, u"T8"_s);

        const ItemCard loop = card(0);
        QCOMPARE(loop.base, u"Ruby Ring"_s);
        QCOMPARE(loop.states, QStringList{u"corrupted"_s});
        QCOMPARE(text(loop.fixedModifiers.first().parts), u"+24% to Fire Resistance"_s);
        // Prefixes first, whatever the order of the site.
        QCOMPARE(text(loop.modifiers.at(0).parts), u"+68(55-69) to maximum Life"_s);
        QCOMPARE(loop.modifiers.at(0).group, u"fractured"_s);
        QCOMPARE(loop.modifiers.at(2).affix, u"suffix"_s);

        ListedItem odd;
        using Layout = ListedProperty::Layout;
        odd.properties = {{u"Charm"_s, {}, Layout::NameFirst},
                          {u"Recovers {0} Life over {1} Seconds"_s, {{u"90"_s, 1}, {u"4"_s, 0}}, Layout::Inserted}};
        odd.requirements = {{u"Str"_s, {{u"68"_s, 0}}, Layout::ValueFirst}};
        odd.modifiers = {{u"explicit"_s, u"9% more"_s, {u"P2"_s, u"P5"_s}, {}},
                         {u"crafted"_s, u"+3 to Level"_s, {u"S0"_s}, {{u"3"_s, u"3"_s}}},
                         {u"veiled"_s, {}, {u"P"_s}, {}}};
        const ItemCard strange = itemCard(odd);
        QCOMPARE(text(strange.properties.first().parts), u"Recovers 90 Life over 4 Seconds"_s);
        QCOMPARE(text(strange.requirements.first().parts), u"68 Str"_s);
        QCOMPARE(strange.modifiers.at(0).tier, u"T2+T5"_s);
        QVERIFY(strange.modifiers.at(1).parts.isEmpty());
        QCOMPARE(strange.modifiers.at(2).tier, QString());
        QCOMPARE(text(strange.modifiers.at(2).parts), u"+3 to Level"_s);
    }
    void pricesAreConvertedForDisplay()
    {
        World &w = *m_world;
        w.trade.currency = "chaos";
        w.check.check(ring());
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        QTRY_COMPARE(w.listings().first().converted, u"118"_s); // 20 / 32.98 * 195
        QCOMPARE(w.listings().first().convertedCurrency, u"exalted"_s);
        QCOMPARE(w.listings().at(2).converted, u"1.2"_s);
        QCOMPARE(w.listings().at(2).convertedCurrency, u"divine"_s);
    }
    void uniqueSearchesAtOnce()
    {
        m_world->check.check(fixture(u"ee2/unique-item"_s));
        QVERIFY(m_world->check.isRunning());
        QTRY_VERIFY(!m_world->check.isRunning());
        QCOMPARE(m_world->trade.lastQuery("search")[u"name"].toString(), u"The Eternal Spark"_s);
    }
    void nothingIsSearchedWithoutALeague()
    {
        World &w = *m_world;
        w.settings.setLeague({});
        w.check.check(fixture(u"ee2/unique-item"_s));
        QVERIFY(w.check.needsLeague());
        QVERIFY(!w.check.canSearch());
        QTRY_COMPARE(w.check.leagues().size(), 4);
        QCOMPARE(w.searches(), 0);
        w.settings.setLeague(u"Hardcore"_s); // Now the unique can be searched.
        QTRY_COMPARE(w.searches(), 1);
        QVERIFY(w.trade.to("search").first().target.endsWith("/Hardcore"));
    }
    void anotherLeagueClearsTheResults()
    {
        World &w = *m_world;
        w.check.check(ring());
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        w.settings.setLeague(u"Hardcore"_s);
        QVERIFY(!w.check.isSearched());
        QVERIFY(w.listings().isEmpty());
        QTest::qWait(50);
        QCOMPARE(w.searches(), 1);
    }

    void editedFiltersReachTheSearch()
    {
        World &w = *m_world;
        w.check.check(ring());
        const StatRow life = w.stat(u"+130 total maximum Life"_s);
        QVERIFY(life.hasRoll);
        QVERIFY(!life.max.isValid());
        w.check.setStatEnabled(life.index, false);
        QVERIFY(!w.stat(life.text).enabled);
        w.check.setStatMax(life.index, 140); // A limit turns the filter on.
        QVERIFY(w.stat(life.text).enabled);
        w.check.setStatMin(life.index, 110);
        w.check.toggleItemFilter(u"corrupted"_s);
        QCOMPARE(w.itemFilter(u"corrupted"_s).state, u"any"_s);
        w.check.setItemFilter(u"itemLevel"_s, 75);
        w.check.setStatus(u"online"_s);
        w.check.setCurrency(u"divine"_s);
        w.check.search();
        QTRY_COMPARE(w.searches(), 1);

        const QJsonObject query = w.trade.lastQuery("search");
        QCOMPARE(query[u"status"][u"option"].toString(), u"online"_s);
        QCOMPARE(query[u"filters"][u"trade_filters"][u"filters"][u"price"][u"option"].toString(), u"divine"_s);
        QCOMPARE(query[u"filters"][u"type_filters"][u"filters"][u"ilvl"][u"min"].toInt(), 75);
        QVERIFY(query[u"filters"][u"misc_filters"][u"filters"][u"corrupted"].isUndefined());
        QJsonObject found;
        for (const QJsonValueConstRef filter : query[u"stats"][0][u"filters"].toArray()) {
            if (filter[u"value"][u"max"].toInt() == 140)
                found = filter.toObject();
        }
        QCOMPARE(found[u"value"][u"min"].toInt(), 110);
        QCOMPARE(found[u"disabled"].toBool(true), false);

        w.check.setStatMin(life.index, {});
        QVERIFY(!w.stat(life.text).min.isValid());
    }
    void settingsAreWhereItStarts()
    {
        World &w = *m_world;
        w.settings.setTolerance(0);
        w.settings.setSellers(u"any"_s);
        w.check.check(ring());
        QCOMPARE(w.stat(u"+130 total maximum Life"_s).min.toDouble(), 130);
        QCOMPARE(w.check.status(), u"any"_s);
        w.check.check(regal());
        QCOMPARE(w.check.status(), u"any"_s);
        w.settings.setSellers(u"securable"_s);
        w.check.check(regal());
        QCOMPARE(w.check.status(), u"online"_s);
    }
    void changesMakeResultsOutdated()
    {
        World &w = *m_world;
        w.check.check(ring());
        w.check.setStatEnabled(0, !w.stats().first().enabled);
        QVERIFY(!w.check.isOutdated()); // There is nothing yet.
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        w.check.setStatEnabled(0, !w.stats().first().enabled);
        QVERIFY(w.check.isOutdated());
        QVERIFY(!w.listings().isEmpty());
        w.check.search();
        QVERIFY(!w.listings().isEmpty()); // Until the new ones arrive.
        QTRY_VERIFY(!w.check.isRunning());
        QVERIFY(!w.check.isOutdated());
        QCOMPARE(w.searches(), 2);
    }
    void editWhileRunning()
    {
        World &w = *m_world;
        w.check.check(ring());
        w.check.search();
        w.check.setStatEnabled(0, !w.stats().first().enabled);
        QVERIFY(!w.check.isRunning());
        QTest::qWait(100);
        QVERIFY(w.listings().isEmpty());
        QVERIFY(!w.check.isSearched());
    }
    void presets()
    {
        World &w = *m_world;
        w.check.check(ring());
        QCOMPARE(w.check.presets(), (QStringList{u"pseudo"_s, u"baseItem"_s}));
        QCOMPARE(w.itemFilter(u"base"_s).state, u"any"_s);
        w.check.setStatEnabled(0, !w.stats().first().enabled);
        const QList<StatRow> edited = w.stats();
        w.check.setPreset(1);
        QCOMPARE(w.itemFilter(u"base"_s).state, u"yes"_s);
        QVERIFY(w.stats() != edited);
        w.check.setPreset(0);
        QCOMPARE(w.stats(), edited); // Each keeps its changes.
    }
    void hiddenFilters()
    {
        World &w = *m_world;
        w.check.check(fixture(u"ee2/high-damage-rare-item"_s));
        QVERIFY(w.check.hiddenFilters() > 0);
        const auto few = w.stats().size();
        w.check.setShowHidden(true);
        QVERIFY(w.stats().size() > few);
        // Apart from the others, and all of them in that place.
        QCOMPARE(w.lessUseful().size(), w.check.hiddenFilters());
        for (const StatRow &row : w.lessUseful())
            QVERIFY(!row.hidden.isEmpty());
        for (const StatRow &row : w.rows<StatRow>(w.check.statFilters()))
            QVERIFY(row.hidden.isEmpty());
        // One that is in use stays in view.
        w.check.setStatEnabled(w.lessUseful().first().index, true);
        w.check.setShowHidden(false);
        QCOMPARE(w.lessUseful().size(), 1);
    }
    void addModifiers()
    {
        World &w = *m_world;
        QString text = ring(); // Five of six, so make it four.
        text.remove(QRegularExpression(u"\\{ Suffix Modifier[^\n]*\n\\+20[^\n]*Strength\n"_s));
        w.check.check(text);
        QCOMPARE(w.check.freeModifiers(), 2);
        const auto before = w.stats().size();

        w.check.addModifier(w.suggestion(u"35 lightning res"_s), u"35 lightning res"_s);
        QCOMPARE(w.check.freeModifiers(), 1);
        const StatRow added = w.stat(u"#% to Lightning Resistance"_s);
        QVERIFY(added.added && added.enabled && added.changeable);
        QCOMPARE(added.min.toDouble(), 35);
        QVERIFY(!added.max.isValid());
        w.check.addModifier(w.suggestion(u"intelligence"_s), u"intelligence"_s);
        QVERIFY(!w.stat(u"# to Intelligence"_s).min.isValid()); // Any value will do.
        QCOMPARE(w.check.freeModifiers(), 0);
        w.check.addModifier(w.suggestion(u"dexterity"_s), u"dexterity"_s); // No room.
        QCOMPARE(w.stats().size(), before + 2);

        QSignalSpy priced(&w.check, &PriceCheck::priced);
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        const QJsonObject filter = w.sent(u"explicit.stat_1671376347"_s);
        QCOMPARE(filter[u"value"][u"min"].toDouble(), 35);
        QCOMPARE(filter[u"disabled"].toBool(), false);
        QCOMPARE(priced.count(), 0); // Not the price of this item.

        w.check.resetModifier(added.index);
        QVERIFY(w.check.isOutdated());
        QCOMPARE(w.check.freeModifiers(), 1);
        w.check.resetModifier(w.stat(u"# to Intelligence"_s).index);
        QCOMPARE(w.stats().size(), before);
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        QCOMPARE(priced.count(), 1);
    }
    void addingToMagicAndNormalItems()
    {
        World &w = *m_world;
        w.check.check(fixture(u"ee2/magic-item"_s));
        QCOMPARE(w.check.freeModifiers(), 4);
        // A normal item with a modifier is no normal item.
        w.check.check(fixture(u"ee2/normal-item"_s));
        QCOMPARE(w.check.freeModifiers(), 6);
        QCOMPARE(w.itemFilter(u"rarity"_s).state, u"yes"_s);
        w.check.addModifier(w.suggestion(u"maximum life"_s), u"maximum life 50"_s);
        QCOMPARE(w.itemFilter(u"rarity"_s).state, u"any"_s);
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        QCOMPARE(w.trade.lastQuery("search")[u"filters"][u"type_filters"][u"filters"][u"rarity"][u"option"].toString(),
                 u"nonunique"_s);
        w.check.resetModifier(w.stat(u"# to maximum Life"_s).index);
        QCOMPARE(w.itemFilter(u"rarity"_s).state, u"yes"_s);
    }
    void addedModifierTakesAFreeSlot()
    {
        World &w = *m_world;
        w.check.check(ring());
        w.check.setPreset(1);
        const StatRow empty = w.stat(u"1 Empty Modifier"_s);
        QVERIFY(empty.enabled && !empty.changeable);
        w.check.addModifier(w.suggestion(u"lightning resistance"_s), {});
        QVERIFY(!w.stat(u"1 Empty Modifier"_s).enabled);
        w.check.setPreset(0); // Each way to search has its own.
        QCOMPARE(w.check.freeModifiers(), 1);
    }
    void changeModifier()
    {
        World &w = *m_world;
        w.check.check(ring());
        const QList<StatRow> before = w.stats();
        const StatRow life = w.stat(u"+130 total maximum Life"_s);
        QVERIFY(life.changeable);
        const int mana = w.suggestion(u"total maximum mana"_s, life.index);
        w.check.changeModifier(life.index, mana, u"total maximum mana 80"_s);
        const StatRow row = w.stat(u"+# total maximum Mana"_s);
        QCOMPARE(row.index, life.index); // In its place.
        QCOMPARE(row.replaced, life.text);
        QCOMPARE(row.min.toDouble(), 80);
        QCOMPARE(w.stats().size(), before.size());
        QCOMPARE(w.check.freeModifiers(), 1);

        // Changed twice, it still tells what the item has.
        w.check.changeModifier(life.index, w.suggestion(u"spirit"_s, life.index), {});
        QCOMPARE(w.stats().at(0).replaced.isEmpty() && w.stats().at(1).replaced.isEmpty(), life.index > 1);
        QVERIFY(std::ranges::any_of(w.stats(), [&](const StatRow &r) { return r.replaced == life.text; }));
        w.check.resetModifier(life.index);
        QCOMPARE(w.stats(), before);
    }
    void suggestionsTellWhatIsThere()
    {
        World &w = *m_world;
        w.check.check(ring());
        const StatRow life = w.stat(u"+130 total maximum Life"_s);
        const auto present = [&](int changing) {
            for (const ModifierSuggestion &entry : w.check.findModifiers(u"total maximum life"_s, changing)) {
                if (entry.text == "+# total maximum Life"_L1)
                    return entry.present;
            }
            qFatal("Not found");
        };
        QVERIFY(present(-1));
        QVERIFY(!present(life.index));
        QVERIFY(w.check.findModifiers(u"  "_s, -1).isEmpty());
    }
    void nothingToAddTo()
    {
        World &w = *m_world;
        QVERIFY(w.check.findModifiers(u"life"_s, -1).isEmpty()); // No item at all.
        w.check.addModifier(0, {});
        w.check.check(ring() + u"--------\nCorrupted\n"_s);
        QCOMPARE(w.check.freeModifiers(), 0);
        w.check.check(regal());
        QCOMPARE(w.check.freeModifiers(), 0);
    }
    void elements()
    {
        World &w = *m_world;
        w.check.check(fixture(u"ee2/rare-item"_s));
        w.check.setShowHidden(true);
        const auto rows = w.stats();
        const auto dps = std::ranges::find_if(rows, [](const StatRow &row) { return row.choices.contains(u"fire"_s); });
        QVERIFY(dps != rows.end());
        QCOMPARE(dps->choices, (QStringList{u"any"_s, u"fire"_s, u"cold"_s, u"lightning"_s}));
        w.check.chooseVariant(dps->index, u"lightning"_s);
        const StatRow now = w.stats().at(dps - rows.begin());
        QCOMPARE(now.choice, u"lightning"_s);
        QVERIFY(now.enabled);
        QVERIFY(now.min.toDouble() < dps->min.toDouble());
    }
    void freeModifiers()
    {
        World &w = *m_world;
        w.check.check(ring()); // Two prefixes and three suffixes.
        w.check.setShowHidden(true);
        const auto rows = w.stats();
        const auto empty = std::ranges::find_if(rows, [](const StatRow &row) { return row.hidden == u"emptyModifier"; });
        QVERIFY(empty != rows.end());
        QCOMPARE(empty->choices, QStringList{u"prefix"_s});
        QCOMPARE(empty->min.toInt(), 1);
    }

    void bulk()
    {
        World &w = *m_world;
        w.check.check(regal());
        QVERIFY(w.check.isBulk());
        QVERIFY(w.check.hasBulkResults()); // Nothing to review.
        QCOMPARE(w.itemFilter(u"stackSize"_s).value, 7);
        QTRY_VERIFY(!w.check.isRunning());
        QCOMPARE(w.searches(), 0);
        QVERIFY(!w.trade.lastQuery("exchange").contains(u"minimum"));
        QCOMPARE(w.check.bulkCurrency(), u"exalted"_s); // Most offers.
        auto offers = w.rows<OfferRow>(w.check.offers());
        QCOMPARE(offers.size(), 8);
        QCOMPARE(offers.first().unitPrice, u"95.5"_s); // 191 for 2.
        QCOMPARE(offers.first().trades, 2);             // 5 in stock.
        w.check.setBulkCurrency(u"divine"_s);
        QCOMPARE(w.check.offers()->rowCount(), 3);

        w.check.setItemFilter(u"stackSize"_s, 20);
        QVERIFY(w.check.isOutdated());
        w.check.search();
        QTRY_COMPARE(w.trade.to("exchange").size(), 2);
        QCOMPARE(w.trade.lastQuery("exchange")[u"minimum"].toInt(), 20);
    }
    void switchingBetweenKindsKeepsNothing()
    {
        World &w = *m_world;
        w.check.check(regal());
        QTRY_VERIFY(!w.check.isRunning());
        w.check.check(ring());
        QVERIFY(!w.check.hasBulkResults());
        QCOMPARE(w.check.offers()->rowCount(), 0);
        QVERIFY(w.check.bulkCurrencies().isEmpty());
    }

    void limitsAreCountedDown()
    {
        World &w = *m_world;
        w.trade.status = 429;
        w.trade.retryAfter = 2;
        w.check.check(ring());
        w.check.search();
        QTRY_COMPARE(w.check.error(), u"trade.rateLimited"_s);
        QVERIFY(w.check.retryAfter() > 0);
        QVERIFY(!w.check.canSearch());
        w.check.search();
        QVERIFY(!w.check.isRunning());
        QTRY_VERIFY_WITH_TIMEOUT(w.check.canSearch(), 6000);
    }
    void closingStopsTheSearch()
    {
        World &w = *m_world;
        const auto answer = w.trade.server.answer;
        w.trade.server.answer = [&](const TestServer::Request &request) {
            if (request.target.contains("/search/"))
                w.check.abandon();
            return answer(request);
        };
        w.check.check(fixture(u"ee2/unique-item"_s));
        QTRY_COMPARE(w.searches(), 1);
        QVERIFY(!w.check.isRunning());
        QTest::qWait(100);
        QCOMPARE(w.trade.to("fetch").size(), 0);
    }
    void notAnItem()
    {
        World &w = *m_world;
        w.check.check(u"Just some text"_s);
        QCOMPARE(w.check.problem(), u"item.notAnItem"_s);
        QVERIFY(!w.check.canSearch());
        w.check.search();
        w.check.openOnSite();
        w.check.setStatEnabled(0, true);
        w.check.toggleItemFilter(u"corrupted"_s);
        w.check.setPreset(1);
        QVERIFY(m_browser.opened.isEmpty());
        w.check.check(ring());
        QCOMPARE(w.check.problem(), QString());
    }
    void unknownLinesAreTold()
    {
        World &w = *m_world;
        QString text = ring();
        text.replace(u"+20(17-20) to Strength"_s, u"20% increased Invented Nonsense"_s);
        w.check.check(text);
        QCOMPARE(w.check.unknownLines(), QStringList{u"20% increased Invented Nonsense"_s});
    }
    void noDataPack()
    {
        World &w = *m_world;
        PriceCheck check(nullptr, w.site, w.rates, w.settings, w.directory.filePath(u"none"_s));
        check.check(ring());
        QCOMPARE(check.problem(), u"data.missing"_s);
        QVERIFY(!check.canSearch());
    }
    void pagesOnTheSite()
    {
        World &w = *m_world;
        w.check.check(ring());
        w.check.openOnSite(); // Not searched yet: the filters themselves.
        w.check.search();
        QTRY_VERIFY(!w.check.isRunning());
        w.check.openOnSite();
        w.check.setCurrency(u"divine"_s);
        w.check.openOnSite();
        w.check.check(regal());
        QTRY_VERIFY(!w.check.isRunning());
        w.check.openOnSite();
        QCOMPARE(m_browser.opened.size(), 4);
        QVERIFY(m_browser.opened.at(0).query().startsWith(u"q="));
        QCOMPARE(m_browser.opened.at(1).path(), u"/trade2/search/poe2/Standard/Found1"_s);
        QVERIFY(m_browser.opened.at(2).query(QUrl::FullyDecoded).contains(u"\"divine\""));
        QVERIFY(m_browser.opened.at(3).query(QUrl::FullyDecoded).startsWith(u"q={\"exchange\":{\"have\":[\"exalted\"]"));
    }
    void listsAreLoadedOnce()
    {
        World &w = *m_world;
        w.check.prepare();
        w.check.check(ring());
        w.check.check(ring());
        QTRY_COMPARE(w.trade.to("data/items").size(), 1);
        QTest::qWait(50);
        QCOMPARE(w.trade.to("data/leagues").size(), 1);
        QCOMPARE(w.trade.to("data/stats").size(), 1);
    }
};

QTEST_MAIN(TestPriceCheck)
#include "tst_pricecheck.moc"
