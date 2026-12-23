#pragma once

#include <QString>

#include <utility>
#include <variant>

namespace ec {

/// A failure the caller is expected to handle. `code` is stable and meant for
/// program logic and translation; `detail` is diagnostic text for the log.
struct Error {
    QString code;
    QString detail;
    /// Seconds until another attempt makes sense, or 0 if unknown.
    int retryAfter = 0;
};

/// Either a value or an Error. Used instead of exceptions for expected failures.
template<typename T>
class [[nodiscard]] Result {
public:
    Result(T value) : m_state(std::move(value)) {}
    Result(Error error) : m_state(std::move(error)) {}

    [[nodiscard]] bool ok() const { return std::holds_alternative<T>(m_state); }
    explicit operator bool() const { return ok(); }

    [[nodiscard]] const T &value() const & { return std::get<T>(m_state); }
    [[nodiscard]] T &&value() && { return std::get<T>(std::move(m_state)); }
    [[nodiscard]] const Error &error() const { return std::get<Error>(m_state); }

private:
    std::variant<T, Error> m_state;
};

using Status = Result<std::monostate>;
inline Status success() { return Status(std::monostate{}); }

} // namespace ec
