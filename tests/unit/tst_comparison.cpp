#include "testdata.h"

#include "core/item/itemparser.h"
#include "core/pricing/comparison.h"

using namespace Qt::StringLiterals;
using namespace ec;
using Better = ComparisonRow::Better;

class TestComparison : public QObject {
    Q_OBJECT

    static Item parse(const QString &text)
    {
        const auto item = ItemParser(gameData()).parse(text);
        if (!item)
            qFatal("%s", qPrintable(item.error().code));
        return item.value();
    }
    static QList<ComparisonRow> compare(const QString &left, const QString &right)
    {
        return compareItems(parse(left), parse(right), gameData());
    }
    static ComparisonRow row(const QList<ComparisonRow> &rows, const QString &text)
    {
        for (const ComparisonRow &row : rows) {
            if (row.text == text)
                return row;
        }
        qFatal("No row %s", qPrintable(text));
    }

private Q_SLOTS:
    void rings()
    {
        const QString ring = fixture(u"items/rare-ring"_s);
        QString other = ring;
        other.replace(u"+90(85-99) to maximum Life"_s, u"+99(85-99) to maximum Life"_s);
        other.replace(u"+30(26-30)% to Cold Resistance"_s, u"+20(26-30)% to Lightning Resistance"_s);
        const auto rows = compare(ring, other);

        const ComparisonRow life = row(rows, u"# to maximum Life"_s);
        QCOMPARE(life.left, 90.);
        QCOMPARE(life.right, 99.);
        QCOMPARE(life.better, Better::Right);
        // The implicit and the explicit one together.
        const ComparisonRow fire = row(rows, u"#% to Fire Resistance"_s);
        QCOMPARE(fire.left, 60.);
        QCOMPARE(fire.better, Better::Neither);
        const ComparisonRow cold = row(rows, u"#% to Cold Resistance"_s);
        QVERIFY(cold.inLeft && !cold.inRight);
        QCOMPARE(cold.better, Better::Left);
        QCOMPARE(row(rows, u"#% to Lightning Resistance"_s).better, Better::Right);
        const ComparisonRow total = row(rows, u"#% total Elemental Resistance"_s);
        QCOMPARE(total.left, 90.);
        QCOMPARE(total.right, 80.);
        QCOMPARE(total.better, Better::Left);
        // A level is no merit. Values come first, then the total.
        QCOMPARE(rows.at(0).text, u"Item Level: #"_s);
        QCOMPARE(rows.at(0).better, Better::Neither);
        QCOMPARE(rows.at(1).text, total.text);
    }
    void sidesAreSymmetric()
    {
        const QString a = fixture(u"ee2/bow-three-augments"_s);
        const QString b = fixture(u"ee2/rare-item"_s);
        const auto forward = compare(a, b);
        const auto backward = compare(b, a);
        QCOMPARE(forward.size(), backward.size());
        for (const ComparisonRow &one : forward) {
            const ComparisonRow two = row(backward, one.text);
            QCOMPARE(one.left, two.right);
            QCOMPARE(one.right, two.left);
            QCOMPARE(int(one.better == Better::Left), int(two.better == Better::Right));
        }
        QCOMPARE(row(forward, u"Total DPS: #"_s).better, Better::Left);
        // Already part of the damage.
        QVERIFY(std::ranges::none_of(forward, [](const ComparisonRow &r) { return r.text.startsWith(u"Adds # to #"); }));
    }
    void lessCanBeBetter()
    {
        const QString wand = fixture(u"ee2/wand-rare-item"_s);
        QString plain = wand;
        plain.remove(u"20% reduced Attribute Requirements\n"_s);
        const auto rows = compare(wand, plain);
        const ComparisonRow needs = row(rows, u"#% increased Attribute Requirements"_s);
        QCOMPARE(needs.left, -20.);
        QCOMPARE(needs.better, Better::Left);
    }
    void sameItem()
    {
        const QString item = fixture(u"ee2/item-all-the-modifier-types"_s);
        for (const ComparisonRow &row : compare(item, item))
            QCOMPARE(row.better, Better::Neither);
    }
    void itemsWithoutModifiers()
    {
        const QString orb = u"Item Class: Stackable Currency\nRarity: Currency\nRegal Orb\n--------\nStack Size: 7/20\n"_s;
        QVERIFY(compare(orb, orb).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestComparison)
#include "tst_comparison.moc"
