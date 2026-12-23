#include "core/pricing/comparison.h"

#include "core/pricing/properties.h"
#include "core/pricing/pseudostats.h"
#include "core/pricing/statfilters.h"

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

using Property = StatFilter::Property;

struct Entry {
    enum class Kind { Value, Total, Modifier };
    Kind kind = Kind::Modifier;
    QString text;
    std::optional<double> number;
    Stat::Better better = Stat::Better::NotComparable;
    /// Not having it is as good as having it with 0.
    bool zeroIfMissing = true;
};

/// What is good about a waystone is a matter of taste, as is an item level.
Stat::Better betterOf(Property property)
{
    switch (property) {
    case Property::Armour:
    case Property::Evasion:
    case Property::EnergyShield:
    case Property::RunicWard:
    case Property::Block:
    case Property::TotalDps:
    case Property::PhysicalDps:
    case Property::ElementalDps:
    case Property::CritChance:
    case Property::AttacksPerSecond:
    case Property::Spirit: return Stat::Better::Higher;
    case Property::ReloadTime: return Stat::Better::Lower;
    default: return Stat::Better::NotComparable;
    }
}

QList<Entry> entriesOf(const Item &item, const GameData &data)
{
    QList<Entry> entries;
    if (item.itemLevel)
        entries << Entry{Entry::Kind::Value, u"Item Level: #"_s, double(*item.itemLevel), Stat::Better::NotComparable, false};

    QList<StatFilter> properties;
    QList<StatTotal> stats = item.stats; // Without those that a property contains, from here on.
    addPropertyFilters(properties, stats, item, 0);
    for (const StatFilter &filter : std::as_const(properties)) {
        entries << Entry{Entry::Kind::Value, filter.text,
                         filter.roll ? std::optional(filter.roll->value) : std::nullopt, betterOf(filter.property),
                         filter.property != Property::ReloadTime};
    }

    // Resistances differ in their element, so their sum helps to judge them.
    QList<StatFilter> totals;
    QList<StatTotal> unused = stats;
    addPseudoFilters(totals, unused, item, data, 0);
    for (const StatFilter &filter : std::as_const(totals)) {
        if (filter.ref == "#% total Elemental Resistance"_L1 && filter.roll)
            entries << Entry{Entry::Kind::Total, filter.ref, filter.roll->value, Stat::Better::Higher, true};
    }

    for (const StatTotal &total : std::as_const(stats)) {
        const auto roll = total.total();
        Entry entry;
        entry.better = total.stat->better;
        if (roll && roll->option) { // The number stands for a word.
            entry.text = makeStatFilter(total, item, 0).text;
            entry.better = Stat::Better::NotComparable;
        } else {
            entry.text = total.stat->ref;
            if (roll && total.stat->ref.contains(u'#'))
                entry.number = roll->value;
        }
        const auto same = std::ranges::find_if(entries, [&](const Entry &other) {
            return other.kind == Entry::Kind::Modifier && other.text == entry.text;
        });
        if (same == entries.end())
            entries << entry;
        else if (same->number && entry.number)
            *same->number += *entry.number;
    }
    return entries;
}

ComparisonRow::Better judge(const ComparisonRow &row, const Entry &entry)
{
    if (entry.better == Stat::Better::NotComparable || (!row.left && !row.right))
        return ComparisonRow::Better::Neither;
    if ((!row.left || !row.right) && !entry.zeroIfMissing)
        return ComparisonRow::Better::Neither;
    const double difference = (row.left.value_or(0) - row.right.value_or(0))
        * (entry.better == Stat::Better::Higher ? 1 : -1);
    if (std::abs(difference) < 1e-9)
        return ComparisonRow::Better::Neither;
    return difference > 0 ? ComparisonRow::Better::Left : ComparisonRow::Better::Right;
}

} // namespace

QList<ComparisonRow> compareItems(const Item &left, const Item &right, const GameData &data)
{
    const QList<Entry> ofLeft = entriesOf(left, data);
    const QList<Entry> ofRight = entriesOf(right, data);
    const auto matching = [](const QList<Entry> &entries, const Entry &wanted) -> const Entry * {
        const auto it = std::ranges::find_if(entries, [&](const Entry &entry) {
            return entry.kind == wanted.kind && entry.text == wanted.text;
        });
        return it == entries.end() ? nullptr : &*it;
    };

    QList<Entry> all = ofLeft;
    for (const Entry &entry : ofRight) {
        if (!matching(ofLeft, entry))
            all << entry;
    }
    std::ranges::stable_sort(all, {}, &Entry::kind);

    QList<ComparisonRow> rows;
    for (const Entry &entry : std::as_const(all)) {
        const Entry *inLeft = matching(ofLeft, entry);
        const Entry *inRight = matching(ofRight, entry);
        ComparisonRow row;
        row.text = entry.text;
        row.inLeft = inLeft;
        row.inRight = inRight;
        row.left = inLeft ? inLeft->number : std::nullopt;
        row.right = inRight ? inRight->number : std::nullopt;
        row.better = judge(row, entry);
        rows << row;
    }
    return rows;
}

} // namespace ec
