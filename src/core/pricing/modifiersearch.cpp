#include "core/pricing/modifiersearch.h"

#include "core/item/statmatcher.h"

#include <QSet>

#include <algorithm>
#include <tuple>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

const QRegularExpression &number()
{
    static const QRegularExpression expression(uR"([+-]?\d+(?:[.,]\d+)?)"_s);
    return expression;
}

QStringList wordsIn(QString text)
{
    static const QRegularExpression others(uR"([^\p{L}]+)"_s);
    text.remove(number());
    return text.toLower().split(others, Qt::SkipEmptyParts);
}

} // namespace

ModifierSearch::ModifierSearch(const Item &item, const GameData &data, const LiveTradeData *live)
{
    StatMatching::Context context;
    context.category = item.category;
    context.rarity = item.rarity;
    context.itemRef = item.base ? item.base->ref : QString();

    QSet<std::pair<ModifierType, QString>> known;
    const ModifierType own = item.category == "Relic"_L1 ? ModifierType::Sanctum : ModifierType::Explicit;
    for (const ModifierType type : {own, ModifierType::Pseudo}) {
        context.type = type;
        for (const auto &group : data.stats()) {
            for (const StatPtr &candidate : group->stats) {
                if (candidate->option)
                    continue;
                for (const StatMatcher &matcher : candidate->matchers) {
                    // "An additional Arrow" is found with "# additional Arrows".
                    const bool numbered = std::ranges::any_of(candidate->matchers, [](const StatMatcher &m) {
                        return !m.value;
                    });
                    if ((matcher.value && numbered) || known.contains({type, matcher.text}))
                        continue;
                    // The same words can mean one thing on armour and another elsewhere.
                    const StatPtr stat = StatMatching::resolve(*group, matcher.text, context);
                    if (!stat || stat->option || stat->tradeIds.value(tradeName(type)).isEmpty())
                        continue;
                    if (type == ModifierType::Pseudo && !stat->ref.contains(" total "_L1))
                        continue;
                    known.insert({type, matcher.text});
                    m_entries << Entry{stat, matcher, type};
                    m_texts << u' ' + wordsIn(matcher.text).join(u' ');
                }
            }
        }
        if (!live)
            continue;
        const QString typeName = tradeName(type);
        for (auto it = live->stats().cbegin(); it != live->stats().cend(); ++it) {
            const QString &text = it.key();
            const bool wanted = type != ModifierType::Pseudo || text.contains(" total "_L1);
            if (!wanted || !it->contains(typeName) || known.contains({type, text}))
                continue;
            // The pack knows better what these words mean on this item.
            const StatGroup *group = data.findStat(text);
            const StatPtr similar = group ? StatMatching::resolve(*group, text, context) : nullptr;
            if (similar && (similar->option || similar->tradeIds.contains(typeName)))
                continue;
            StatMatcher matcher{.text = text};
            auto stat = similar ? std::make_shared<Stat>(*similar) : std::make_shared<Stat>();
            if (similar) {
                const auto same = std::ranges::find_if(similar->matchers, [&](const StatMatcher &m) {
                    return m.matches(text);
                });
                if (same != similar->matchers.end())
                    matcher.negate = same->negate;
            } else {
                stat->ref = text;
                stat->matchers = {matcher};
            }
            stat->tradeIds.insert(typeName, it->value(typeName));
            known.insert({type, text});
            m_entries << Entry{stat, matcher, type};
            m_texts << u' ' + wordsIn(text).join(u' ');
        }
    }
}

QList<int> ModifierSearch::find(const QString &text, int limit) const
{
    const QStringList words = wordsIn(text);
    if (words.isEmpty())
        return {};
    // Fewer words that only match within another one, then modifiers that rares
    // can have for sure, since those can be fractured, then "increased" before
    // "reduced", then the shortest text.
    using Score = std::tuple<int, bool, bool, qsizetype>;
    QList<std::pair<Score, int>> found;
    for (int i = 0; i < m_texts.size(); ++i) {
        const QString &candidate = m_texts.at(i);
        if (!std::ranges::all_of(words, [&](const QString &word) { return candidate.contains(word); }))
            continue;
        const auto within = std::ranges::count_if(words, [&](const QString &word) {
            return !candidate.contains(u' ' + word);
        });
        const Entry &entry = m_entries.at(i);
        const bool unusual = entry.type == ModifierType::Explicit
            && !entry.stat->tradeIds.contains(tradeName(ModifierType::Fractured));
        found << std::pair{Score{int(within), unusual, entry.matcher.negate, candidate.size()}, i};
    }
    std::ranges::sort(found);
    QList<int> out;
    for (const auto &match : std::as_const(found)) {
        if (out.size() == limit)
            break;
        out << match.second;
    }
    return out;
}

std::optional<double> ModifierSearch::valueIn(const QString &text)
{
    QList<double> values;
    for (const QRegularExpressionMatch &match : number().globalMatch(text))
        values << match.captured().replace(u',', u'.').toDouble();
    if (values.isEmpty())
        return std::nullopt;
    return values.size() == 2 ? (values.at(0) + values.at(1)) / 2 : values.first();
}

StatFilter ModifierSearch::filter(int index, std::optional<double> value) const
{
    const Entry &entry = m_entries.at(index);
    StatFilter filter;
    filter.tradeIds = entry.stat->tradeIds.value(tradeName(entry.type));
    filter.ref = entry.stat->ref;
    filter.text = entry.matcher.text.trimmed(); // Some end with a space.
    filter.tag = entry.type == ModifierType::Pseudo ? StatFilter::Tag::Pseudo
        : entry.type == ModifierType::Sanctum       ? StatFilter::Tag::Sanctum
                                                    : StatFilter::Tag::Explicit;
    filter.enabled = true;
    if (!entry.matcher.text.contains(u'#'))
        return filter;

    FilterRoll roll;
    roll.value = value.value_or(0);
    roll.defaults = {roll.value, roll.value};
    roll.precision = entry.stat->decimal ? FilterRoll::Precision::Automatic : FilterRoll::Precision::Whole;
    roll.inverted = entry.stat->inverted != entry.matcher.negate;
    // "20% reduced" is better than "10% reduced" where less is better.
    const bool lower = (entry.stat->better == Stat::Better::Lower) != entry.matcher.negate;
    (lower && entry.stat->better != Stat::Better::NotComparable ? roll.max : roll.min) = value;
    filter.roll = roll;
    return filter;
}

} // namespace ec
