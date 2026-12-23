#include "core/pricing/pseudostats.h"

#include "core/pricing/statfilters.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

struct Component {
    QString ref;
    double multiplier = 1;
    /// Without this one the total is of no interest.
    bool required = false;
};

struct Rule {
    enum class Group { None, AllElements, OneElement, AllAttributes, OneAttribute };
    QString pseudo;
    QList<Component> components;
    bool enabled = false;
    Group group = Group::None;
};

enum Part { Fire = 1, Cold = 2, Lightning = 4, Chaos = 8, Elements = 7 };
enum Attribute { Strength = 1, Dexterity = 2, Intelligence = 4 };

const QHash<QString, int> &resistances()
{
    static const QHash<QString, int> table{
        {u"#% to All Resistances"_s, Elements | Chaos},
        {u"#% to all Elemental Resistances"_s, Elements},
        {u"#% to Fire Resistance"_s, Fire},
        {u"#% to Cold Resistance"_s, Cold},
        {u"#% to Lightning Resistance"_s, Lightning},
        {u"#% to Fire and Lightning Resistances"_s, Fire | Lightning},
        {u"#% to Fire and Cold Resistances"_s, Fire | Cold},
        {u"#% to Cold and Lightning Resistances"_s, Cold | Lightning},
        {u"#% to Chaos Resistance"_s, Chaos},
        {u"#% to Fire and Chaos Resistances"_s, Fire | Chaos},
        {u"#% to Cold and Chaos Resistances"_s, Cold | Chaos},
        {u"#% to Lightning and Chaos Resistances"_s, Lightning | Chaos},
    };
    return table;
}

const QHash<QString, int> &attributes()
{
    static const QHash<QString, int> table{
        {u"# to all Attributes"_s, Strength | Dexterity | Intelligence},
        {u"# to Strength"_s, Strength},
        {u"# to Dexterity"_s, Dexterity},
        {u"# to Intelligence"_s, Intelligence},
        {u"# to Strength and Intelligence"_s, Strength | Intelligence},
        {u"# to Strength and Dexterity"_s, Strength | Dexterity},
        {u"# to Dexterity and Intelligence"_s, Dexterity | Intelligence},
    };
    return table;
}

QList<Component> having(const QHash<QString, int> &table, int parts, double multiplier = 1)
{
    QList<Component> out;
    for (auto it = table.cbegin(); it != table.cend(); ++it) {
        if (it.value() & parts)
            out << Component{it.key(), multiplier};
    }
    return out;
}

const QList<Rule> &rules()
{
    static const QList<Rule> list = [] {
        using Group = Rule::Group;
        QList<Component> elements = having(resistances(), Elements);
        const QList<Component> anyElement = elements;
        for (Component &component : elements)
            component.multiplier = std::popcount(unsigned(resistances().value(component.ref) & Elements));
        const auto with = [](const QString &required, QList<Component> others) {
            others.prepend({required, 1, true});
            return others;
        };
        return QList<Rule>{
            {u"#% total to all Elemental Resistances"_s, anyElement, false, Group::AllElements},
            {u"#% total Elemental Resistance"_s, elements, true},
            {u"#% total to Fire Resistance"_s, having(resistances(), Fire), false, Group::OneElement},
            {u"#% total to Cold Resistance"_s, having(resistances(), Cold), false, Group::OneElement},
            {u"#% total to Lightning Resistance"_s, having(resistances(), Lightning), false, Group::OneElement},
            {u"#% total to Chaos Resistance"_s, having(resistances(), Chaos), true},
            {u"+# total to all Attributes"_s, {{u"# to all Attributes"_s}}, false, Group::AllAttributes},
            {u"+# total to Strength"_s, having(attributes(), Strength), false, Group::OneAttribute},
            {u"+# total to Dexterity"_s, having(attributes(), Dexterity), false, Group::OneAttribute},
            {u"+# total to Intelligence"_s, having(attributes(), Intelligence), false, Group::OneAttribute},
            // Each point of strength gives 2 life, and of intelligence 2 mana.
            {u"+# total maximum Life"_s, with(u"# to maximum Life"_s, having(attributes(), Strength, 2)), true},
            {u"+# total maximum Mana"_s, with(u"# to maximum Mana"_s, having(attributes(), Intelligence, 2))},
            {u"#% total increased maximum Energy Shield"_s, {{u"#% increased maximum Energy Shield"_s}}},
            {u"+# total maximum Energy Shield"_s, {{u"# to maximum Energy Shield"_s}}},
            {u"#% increased Movement Speed"_s, {{u"#% increased Movement Speed"_s}}, true},
        };
    }();
    return list;
}

/// The uses of a tablet are written in the line that says what it adds.
bool isTabletUse(const Stat &stat) { return stat.ref.endsWith("\n# use remaining"_L1); }

StatPtr pseudoStat(const GameData &data, const QString &ref)
{
    const StatGroup *group = data.findStatByRef(ref);
    if (!group)
        return nullptr;
    const auto it = std::ranges::find_if(group->stats, [&](const StatPtr &stat) {
        return stat->ref == ref && stat->tradeIds.contains(u"pseudo"_s);
    });
    return it == group->stats.end() ? nullptr : *it;
}

StatRoll scaled(StatRoll roll, double factor)
{
    roll.value *= factor;
    roll.min *= factor;
    roll.max *= factor;
    roll.option.reset();
    return roll;
}

/// All sources in `stats` for which `multiplier` gives a number.
QList<StatTotal::Source> collect(const QList<StatTotal> &stats, auto multiplier)
{
    QList<StatTotal::Source> out;
    for (const StatTotal &total : stats) {
        const std::optional<double> factor = multiplier(*total.stat);
        if (!factor)
            continue;
        for (StatTotal::Source source : total.sources) {
            if (!source.roll)
                continue;
            source.roll = scaled(*source.roll, *factor);
            out << source;
        }
    }
    return out;
}

/// What all three elements have in common: what applies to all of them, plus
/// the least of what the single ones add up to.
std::optional<StatRoll> commonResistance(const QList<StatTotal::Source> &sources)
{
    StatRoll all;
    std::array<StatRoll, 3> single;
    const auto add = [](StatRoll &sum, const StatRoll &roll) {
        sum.value += roll.value;
        sum.min += roll.min;
        sum.max += roll.max;
    };
    for (const StatTotal::Source &source : sources) {
        const int parts = resistances().value(source.stat.stat->ref) & Elements;
        if (parts == Elements) {
            add(all, *source.roll);
            continue;
        }
        for (int i = 0; i < 3; ++i) {
            if (parts & (1 << i))
                add(single[size_t(i)], *source.roll);
        }
    }
    add(all, *std::ranges::min_element(single, {}, &StatRoll::value));
    return all.value != 0 ? std::optional(all) : std::nullopt;
}

bool onlyFrom(const QList<StatTotal::Source> &sources, ModifierType type, const Item &item)
{
    return sources.size() == 1 && item.modifiers.at(sources.first().modifier).type == type;
}

/// Of the totals for single elements, only a highest one is worth a filter.
void reduceElements(QList<StatFilter> &single)
{
    std::ranges::stable_sort(single, std::greater{}, [](const StatFilter &f) { return f.roll->value; });
    const bool tie = single.size() > 1 && single.at(0).roll->value == single.at(1).roll->value;
    single.resize(tie ? 0 : std::min<qsizetype>(1, single.size()));
    if (!single.isEmpty())
        single.first().hidden = StatFilter::Hidden::PartOfTotal;
}

/// With all three attributes, either the common total says it all, or the
/// single ones do, of which the smallest hardly matter.
void reduceAttributes(QList<StatFilter> &single, QList<StatFilter> &all)
{
    if (single.size() < 3)
        return;
    std::ranges::stable_sort(single, std::greater{}, [](const StatFilter &f) { return f.roll->value; });
    const auto value = [&](qsizetype i) { return single.at(i).roll->value; };
    if (value(0) == value(2) && !all.isEmpty()) {
        single.clear();
        return;
    }
    all.clear();
    if (value(2) < 0.3 * value(0)) {
        single[2].hidden = StatFilter::Hidden::PartOfTotal;
        if (value(1) == value(2))
            single[1].hidden = StatFilter::Hidden::PartOfTotal;
    }
}

} // namespace

void addPseudoFilters(QList<StatFilter> &filters, QList<StatTotal> &stats, const Item &item,
                      const GameData &data, double tolerance)
{
    using Group = Rule::Group;
    struct Entry {
        Group group;
        StatFilter filter;
    };
    QList<Entry> entries;

    for (const Rule &rule : rules()) {
        auto sources = collect(stats, [&](const Stat &stat) -> std::optional<double> {
            const auto it = std::ranges::find(rule.components, stat.ref, &Component::ref);
            return it == rule.components.end() ? std::nullopt : std::optional(it->multiplier);
        });
        const bool complete = std::ranges::all_of(rule.components, [&](const Component &component) {
            return !component.required || std::ranges::any_of(sources, [&](const StatTotal::Source &source) {
                return source.stat.stat->ref == component.ref;
            });
        });
        const StatPtr stat = pseudoStat(data, rule.pseudo);
        if (sources.isEmpty() || !complete || !stat)
            continue;
        if (rule.group == Group::AllElements) {
            const auto common = commonResistance(sources);
            if (!common)
                continue;
            // One source with the common part stands for them all.
            sources = {{sources.first().modifier, {stat, stat->matchers.first(), common}, common}};
        }
        StatFilter filter = makeStatFilter({stat, ModifierType::Pseudo, sources}, item, tolerance);
        filter.enabled = rule.enabled;
        if (rule.group == Group::AllElements)
            filter.hidden = StatFilter::Hidden::PartOfTotal;
        if (rule.pseudo == "#% total to Chaos Resistance"_L1 && onlyFrom(sources, ModifierType::Augment, item)) {
            filter.hidden = StatFilter::Hidden::AugmentOnly;
            filter.enabled = false;
        }
        if (rule.pseudo == "#% increased Movement Speed"_L1 && onlyFrom(sources, ModifierType::Implicit, item))
            filter.enabled = false;
        entries.append({rule.group, filter});
    }

    const auto inGroup = [&](Group group) {
        QList<StatFilter> out;
        for (const Entry &entry : std::as_const(entries)) {
            if (entry.group == group)
                out << entry.filter;
        }
        return out;
    };
    QList<StatFilter> oneElement = inGroup(Group::OneElement);
    QList<StatFilter> oneAttribute = inGroup(Group::OneAttribute);
    QList<StatFilter> allAttributes = inGroup(Group::AllAttributes);
    reduceElements(oneElement);
    reduceAttributes(oneAttribute, allAttributes);

    // Keeps the order of the rules.
    for (const Entry &entry : std::as_const(entries)) {
        const QList<StatFilter> *kept = entry.group == Group::OneElement ? &oneElement
            : entry.group == Group::OneAttribute                         ? &oneAttribute
            : entry.group == Group::AllAttributes                        ? &allAttributes
                                                                         : nullptr;
        if (!kept) {
            filters << entry.filter;
            continue;
        }
        const auto it = std::ranges::find(*kept, entry.filter.ref, &StatFilter::ref);
        if (it != kept->end())
            filters << *it;
    }

    const auto uses = collect(stats, [](const Stat &stat) {
        return isTabletUse(stat) ? std::optional(1.) : std::nullopt;
    });
    if (const StatPtr stat = pseudoStat(data, u"# uses remaining"_s); stat && !uses.isEmpty()) {
        StatFilter filter = makeStatFilter({stat, ModifierType::Pseudo, uses}, item, tolerance);
        filter.text = u"# uses remaining"_s;
        filter.enabled = true;
        filters << filter;
    }

    stats.removeIf([](const StatTotal &total) {
        const Stat &stat = *total.stat;
        return isTabletUse(stat) || std::ranges::any_of(rules(), [&](const Rule &rule) {
            return std::ranges::find(rule.components, stat.ref, &Component::ref) != rule.components.end();
        });
    });
}

} // namespace ec
