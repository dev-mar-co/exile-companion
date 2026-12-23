#pragma once

#include "services/net/ratelimiter.h"

#include <QHash>

#include <optional>

namespace ec {

/// Keeps answers for a while, so that the same question is not asked twice.
template<typename T>
class TimedCache {
public:
    explicit TimedCache(qint64 lifetime, RateLimiter::Clock clock = RateLimiter::steadyClock())
        : m_lifetime(lifetime), m_clock(std::move(clock)) {}

    [[nodiscard]] std::optional<T> find(const QByteArray &key) const
    {
        const auto it = m_entries.constFind(key);
        if (it == m_entries.cend() || it->expires <= m_clock())
            return std::nullopt;
        return it->value;
    }
    void insert(const QByteArray &key, const T &value)
    {
        const qint64 now = m_clock();
        m_entries.removeIf([now](const auto &entry) { return entry.value().expires <= now; });
        m_entries.insert(key, {now + m_lifetime, value});
    }
    [[nodiscard]] qsizetype size() const { return m_entries.size(); }

private:
    struct Entry {
        qint64 expires = 0;
        T value;
    };
    qint64 m_lifetime;
    RateLimiter::Clock m_clock;
    QHash<QByteArray, Entry> m_entries;
};

} // namespace ec
