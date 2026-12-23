#include "core/item/statmatcher.h"

#include "core/item/category.h"

#include <algorithm>
#include <bit>
#include <functional>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

struct Number {
    QString text;
    double value = 0;
    bool decimal = false;
    std::optional<std::pair<double, double>> range;
};

/// A reading of a line: some numbers are values, others belong to the text.
struct Candidate {
    QString text;
    QList<Number> values;
};

struct Found {
    StatPtr stat;
    StatMatcher matcher;
};

/// All readings of a line, the most literal one first. Some stats have fixed
/// numbers in their text, so "#" in place of every number is not always right.
QList<Candidate> candidates(const QString &line)
{
    // A number that is not glued to another one, then its range in parentheses:
    // 12   +12(10-15)   -10(-15--5)   5.5(5-6)
    static const QRegularExpression number(
        uR"re((?<!\d|\))([+-]?\d+(?:\.\d+)?)(?:\((.[^)-]*)(?:-([^)]+))?\))?)re"_s);

    QString clean = line;
    clean.remove("()"_L1);    // The game left out the description of a range.
    clean.remove("(...)"_L1); // The range is described with words.

    QList<Number> numbers;
    QStringList pieces; // The text around and between the numbers.
    QString carried; // Words in parentheses after a number, which stay in the text.
    qsizetype end = 0;
    for (auto it = number.globalMatch(clean); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        Number entry;
        entry.text = match.captured(1);
        entry.value = entry.text.toDouble();
        QString suffix;
        if (match.hasCaptured(2)) {
            const QString min = match.captured(2);
            const QString max = match.hasCaptured(3) ? match.captured(3) : min;
            bool minOk = false;
            bool maxOk = false;
            const std::pair range{min.toDouble(&minOk), max.toDouble(&maxOk)};
            if (minOk && maxOk)
                entry.range = range;
            else
                suffix = u"(%1-%2)"_s.arg(min, max);
            entry.decimal = min.contains(u'.') || max.contains(u'.');
        }
        entry.decimal |= entry.text.contains(u'.');
        pieces << carried + clean.sliced(end, match.capturedStart() - end);
        carried = suffix;
        end = match.capturedEnd();
        numbers << entry;
    }
    pieces << carried + clean.sliced(end);

    QList<Candidate> result;
    constexpr qsizetype maxNumbers = 4; // 16 readings. More are not worth it.
    if (numbers.size() <= maxNumbers) {
        std::vector<unsigned> literalSets;
        for (unsigned set = 0; set < (1u << numbers.size()); ++set)
            literalSets.push_back(set);
        std::ranges::stable_sort(literalSets, std::greater{},
                                 [](unsigned set) { return std::popcount(set); });
        for (const unsigned set : literalSets) {
            Candidate candidate{pieces.first(), {}};
            for (qsizetype i = 0; i < numbers.size(); ++i) {
                const bool literal = (set >> i) & 1u;
                candidate.text += literal ? numbers.at(i).text : u"#"_s;
                candidate.text += pieces.at(i + 1);
                if (!literal)
                    candidate.values << numbers.at(i);
            }
            result << candidate;
        }
    }
    result << Candidate{line, {}};
    return result;
}

bool categoryFits(const QString &category, const QString &expected)
{
    if (category.isEmpty())
        return false;
    if (expected == "WEAPON"_L1)
        return category::isWeapon(category);
    if (expected == "ARMOUR"_L1)
        return category::isArmour(category);
    // The pack names this category in two ways.
    return expected == category || (expected == "Sanctum Relic"_L1 && category == "Relic"_L1);
}

QString rarityName(Rarity rarity)
{
    switch (rarity) {
    case Rarity::Normal: return u"Normal"_s;
    case Rarity::Magic: return u"Magic"_s;
    case Rarity::Rare: return u"Rare"_s;
    case Rarity::Unique: return u"Unique"_s;
    }
    Q_UNREACHABLE_RETURN({});
}

bool hasText(const Stat &stat, const QString &text)
{
    return std::ranges::any_of(stat.matchers, [&](const StatMatcher &m) { return m.matches(text); });
}

StatPtr merged(const std::vector<StatPtr> &stats, const QString &text)
{
    std::shared_ptr<Stat> result;
    for (const StatPtr &stat : stats) {
        if (!hasText(*stat, text))
            continue;
        if (!result) {
            result = std::make_shared<Stat>(*stat);
            continue;
        }
        for (auto it = stat->tradeIds.cbegin(); it != stat->tradeIds.cend(); ++it) {
            QStringList &ids = result->tradeIds[it.key()];
            for (const QString &id : it.value()) {
                if (!ids.contains(id))
                    ids << id;
            }
        }
    }
    return result;
}

/// Picks the stat that a text means on this item.
StatPtr pick(const StatGroup &group, const QString &text, const StatMatching::Context &context)
{
    if (group.rule == StatGroup::Rule::Single)
        return group.stats.front();

    const QString type = tradeName(context.type);
    std::vector<StatPtr> stats;
    QStringList tests;
    QList<QHash<QString, QString>> typeTests;
    for (size_t i = 0; i < group.stats.size(); ++i) {
        if (!group.stats[i]->tradeIds.contains(type))
            continue;
        stats.push_back(group.stats[i]);
        if (group.rule == StatGroup::Rule::OnlyType)
            typeTests << group.typeTests.at(qsizetype(i));
        else if (group.rule != StatGroup::Rule::Merge)
            tests << group.tests.at(qsizetype(i));
    }
    if (stats.empty())
        return nullptr;
    if (stats.size() == 1)
        return stats.front();

    const auto firstWhere = [&](const auto &tests_, auto predicate) -> StatPtr {
        const auto it = std::ranges::find_if(tests_, predicate);
        return it == tests_.end() ? nullptr : stats[size_t(it - tests_.begin())];
    };
    const auto anything = [](const QString &test) { return test.isNull(); };
    const auto fits = [&](const QString &test) {
        return !test.isNull() && categoryFits(context.category, test);
    };

    switch (group.rule) {
    case StatGroup::Rule::Select: {
        if (StatPtr stat = firstWhere(tests, fits))
            return stat;
        if (context.rarity) {
            const QString rarity = rarityName(*context.rarity);
            if (StatPtr stat = firstWhere(tests, [&](const QString &test) { return test == rarity; }))
                return stat;
        }
        return firstWhere(tests, anything);
    }
    case StatGroup::Rule::WithRef:
        if (StatPtr stat = firstWhere(tests, [&](const QString &test) {
                return !test.isNull() && test == context.itemRef;
            }))
            return stat;
        return firstWhere(tests, anything);
    case StatGroup::Rule::OnlyType:
        if (StatPtr stat = firstWhere(typeTests, [&](const QHash<QString, QString> &test) {
                return test.contains(type) && categoryFits(context.category, test.value(type));
            }))
            return stat;
        return firstWhere(typeTests, [](const QHash<QString, QString> &test) { return test.isEmpty(); });
    case StatGroup::Rule::Filter: {
        const bool byCategory = std::ranges::any_of(tests, fits);
        for (size_t i = 0; i < stats.size(); ++i) {
            const QString &test = tests.at(qsizetype(i));
            if ((byCategory ? fits(test) : anything(test)) && hasText(*stats[i], text))
                return stats[i];
        }
        return nullptr;
    }
    case StatGroup::Rule::Merge:
        return merged(stats, text);
    case StatGroup::Rule::Single:
        break;
    }
    return nullptr;
}

std::optional<Found> findInPack(const GameData &data, const QString &text,
                                const StatMatching::Context &context)
{
    const StatGroup *group = data.findStat(text);
    if (!group)
        return std::nullopt;
    const StatPtr stat = pick(*group, text, context);
    if (!stat)
        return std::nullopt;
    for (const StatMatcher &matcher : stat->matchers) {
        if (matcher.matches(text))
            return Found{stat, matcher};
    }
    return std::nullopt;
}

/// "Adds 10 to 20" is worth its average, as on the trade site.
double average(const QList<double> &values)
{
    if (values.size() != 2 && values.size() != 4)
        return values.first();
    double sum = 0;
    for (const double value : values)
        sum += value;
    return sum / double(values.size());
}

std::optional<StatRoll> rollOf(const Found &found, QList<Number> numbers, bool unscalable)
{
    StatRoll roll;
    roll.unscalable = unscalable;
    roll.option = found.matcher.value;
    roll.decimal = found.stat->decimal;

    if (numbers.isEmpty()) {
        if (!found.matcher.value)
            return std::nullopt;
        roll.value = roll.min = roll.max = *found.matcher.value;
        return roll;
    }

    QList<double> values, minima, maxima;
    for (Number &number : numbers) {
        roll.decimal |= number.decimal;
        double value = number.value;
        double min = number.range ? number.range->first : value;
        double max = number.range ? number.range->second : value;
        if (found.matcher.negate) {
            value = -value;
            min = -min;
            max = -max;
        }
        if (found.stat->ref == "# uses remaining"_L1)
            min = 1;
        if (min > max)
            std::swap(min, max);
        roll.legacy |= value < min || value > max;
        values << value;
        minima << std::min(min, value);
        maxima << std::max(max, value);
    }
    roll.value = average(values);
    roll.min = average(minima);
    roll.max = average(maxima);
    return roll;
}

} // namespace

StatPtr StatMatching::resolve(const StatGroup &group, const QString &text, const Context &context)
{
    return pick(group, text, context);
}

std::optional<ItemStat> StatMatching::matchOne(const QString &line, const Context &context) const
{
    QString text = line;
    const QString unscalableSuffix = m_data.strings().unscalableValue;
    const bool unscalable = text.endsWith(unscalableSuffix);
    if (unscalable)
        text.chop(unscalableSuffix.size());

    const QString type = tradeName(context.type);
    std::optional<ItemStat> fallback;
    for (const Candidate &candidate : candidates(text)) {
        const auto found = findInPack(m_data, candidate.text, context);
        if (found
            && (found->stat->tradeIds.contains(type)
                || found->stat->ref.startsWith(m_data.strings().grantsSkill)))
            return ItemStat{found->stat, found->matcher, rollOf(*found, candidate.values, unscalable)};

        if (fallback || !m_live)
            continue;
        // Newer than the pack. If the pack at least knows the text from another
        // modifier type, its knowledge of signs and of what is better still holds.
        auto ids = m_live->findStat(candidate.text);
        if (!ids.contains(type) && found)
            ids = m_live->findStat(found->stat->ref);
        if (!ids.contains(type))
            continue;
        auto stat = found ? std::make_shared<Stat>(*found->stat) : std::make_shared<Stat>();
        Found live{nullptr, found ? found->matcher : StatMatcher{.text = candidate.text}};
        if (!found) {
            stat->ref = candidate.text;
            stat->matchers = {live.matcher};
        }
        stat->tradeIds.insert(type, ids.value(type));
        live.stat = stat;
        fallback = ItemStat{stat, live.matcher, rollOf(live, candidate.values, unscalable), true};
    }
    return fallback;
}

StatMatching::Result StatMatching::match(const QStringList &lines, const Context &context) const
{
    Result result;
    bool inReminder = false;
    for (qsizetype start = 0; start < lines.size(); ++start) {
        const QString trimmed = lines.at(start).trimmed();
        if (trimmed.isEmpty())
            continue;
        inReminder = inReminder || trimmed.startsWith(u'(');
        if (inReminder) {
            inReminder = !trimmed.endsWith(u')');
            continue;
        }

        QString text;
        bool matched = false;
        for (qsizetype end = start; end < lines.size() && !matched; ++end) {
            if (end > start)
                text += u'\n';
            text += lines.at(end);
            if (auto stat = matchOne(text, context)) {
                result.stats << *std::move(stat);
                start = end;
                matched = true;
            }
        }
        if (!matched)
            result.unknownLines << lines.at(start);
    }
    return result;
}

} // namespace ec
