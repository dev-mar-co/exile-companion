#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>

#include <functional>

namespace ec {

/// Keeps one kind of request within the limits that the server states in the
/// headers of each answer. The limits are never written down here, as they may
/// change at any time. Calls through a browser count as well, so the state that
/// the server reports always wins over our own count if it is higher.
class RateLimiter {
public:
    /// Milliseconds that only ever increase.
    using Clock = std::function<qint64()>;
    static Clock steadyClock();

    explicit RateLimiter(Clock clock = steadyClock());

    /// How long until one more call is allowed, in ms.
    [[nodiscard]] qint64 waitTime() const;
    /// Counts a call that will be sent after `waitTime()`, which it returns.
    qint64 reserve();

    /// Adopts limits and state from the headers of an answer, by lower case name.
    void update(const QHash<QByteArray, QByteArray> &headers);

private:
    struct Rule {
        int max = 0;
        qint64 window = 0;
        /// When each counted call stops to count, in ascending order.
        QList<qint64> releases;
    };
    void update(const QByteArray &limits, const QByteArray &states);
    void block(qint64 milliseconds);
    static void add(Rule &rule, qint64 release);

    Clock m_clock;
    /// Until the first answer, one call in 5 s.
    QList<Rule> m_rules{Rule{1, 5'000, {}}};
    qint64 m_blockedUntil = 0;
};

} // namespace ec
