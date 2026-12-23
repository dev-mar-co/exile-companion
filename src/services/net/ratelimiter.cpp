#include "services/net/ratelimiter.h"

#include <algorithm>
#include <chrono>

namespace ec {
namespace {

/// The server counts a call when it arrives there, later than when we sent it.
constexpr qint64 margin = 2'000;

/// `max:seconds:penalty`, or `current:seconds:penalty left` for the state.
struct Triple {
    int count = 0;
    int seconds = 0;
    int penalty = 0;
};

QList<Triple> parse(const QByteArray &text)
{
    QList<Triple> out;
    for (const QByteArray &entry : text.split(',')) {
        const QList<QByteArray> parts = entry.trimmed().split(':');
        if (parts.size() != 3)
            return {};
        bool ok[3];
        const Triple triple{parts[0].toInt(&ok[0]), parts[1].toInt(&ok[1]), parts[2].toInt(&ok[2])};
        if (!ok[0] || !ok[1] || !ok[2] || triple.count < 0 || triple.seconds <= 0)
            return {};
        out << triple;
    }
    return out;
}

} // namespace

RateLimiter::Clock RateLimiter::steadyClock()
{
    return [] {
        using namespace std::chrono;
        return qint64(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
    };
}

RateLimiter::RateLimiter(Clock clock) : m_clock(std::move(clock)) {}

qint64 RateLimiter::waitTime() const
{
    const qint64 now = m_clock();
    qint64 start = std::max(now, m_blockedUntil);
    for (const Rule &rule : m_rules) {
        // With `max` calls counted, the oldest of the last `max` has to go first.
        if (rule.releases.size() >= rule.max)
            start = std::max(start, rule.releases.at(rule.releases.size() - rule.max));
    }
    return start - now;
}

qint64 RateLimiter::reserve()
{
    const qint64 wait = waitTime();
    const qint64 now = m_clock();
    for (Rule &rule : m_rules) {
        rule.releases.removeIf([now](qint64 release) { return release <= now; });
        add(rule, now + wait + rule.window + margin);
    }
    return wait;
}

void RateLimiter::update(const QHash<QByteArray, QByteArray> &headers)
{
    QByteArrayList limits;
    QByteArrayList states;
    for (const QByteArray &name : headers.value("x-rate-limit-rules").split(',')) {
        const QByteArray header = "x-rate-limit-" + name.trimmed().toLower();
        if (const auto it = headers.constFind(header); it != headers.cend()) {
            limits << *it;
            states << headers.value(header + "-state");
        }
    }
    if (!limits.isEmpty())
        update(limits.join(','), states.join(','));
    if (const int seconds = headers.value("retry-after").toInt(); seconds > 0)
        block(seconds * 1'000LL);
}

void RateLimiter::update(const QByteArray &limits, const QByteArray &states)
{
    const QList<Triple> newLimits = parse(limits);
    const QList<Triple> newStates = parse(states);
    if (newLimits.isEmpty())
        return;
    const qint64 now = m_clock();
    QList<Rule> rules;
    for (qsizetype i = 0; i < newLimits.size(); ++i) {
        const Triple &limit = newLimits.at(i);
        if (limit.count == 0)
            continue;
        Rule rule{limit.count, limit.seconds * 1'000LL, {}};
        const auto known = std::ranges::find_if(m_rules, [&](const Rule &old) {
            return old.max == rule.max && old.window == rule.window;
        });
        if (known != m_rules.end())
            rule.releases = known->releases;
        rule.releases.removeIf([now](qint64 release) { return release <= now; });
        if (newStates.size() == newLimits.size()) {
            // When the others were made is unknown, so they count in full.
            while (rule.releases.size() < newStates.at(i).count)
                add(rule, now + rule.window + margin);
            if (newStates.at(i).penalty > 0)
                block(newStates.at(i).penalty * 1'000LL);
        }
        rules << rule;
    }
    if (!rules.isEmpty())
        m_rules = rules;
}

void RateLimiter::block(qint64 milliseconds)
{
    m_blockedUntil = std::max(m_blockedUntil, m_clock() + milliseconds);
}

void RateLimiter::add(Rule &rule, qint64 release)
{
    rule.releases.insert(std::ranges::upper_bound(rule.releases, release), release);
}

} // namespace ec
