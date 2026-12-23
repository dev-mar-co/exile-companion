#pragma once

#include "core/common/result.h"

#include <QByteArray>
#include <QHash>
#include <QString>

#include <optional>

namespace ec {

/// What currencies are worth, by trade tag. For display only: the order of the
/// listings is that of the trade site.
class ExchangeRates {
public:
    /// Reads the currency overview of poe.ninja.
    static Result<ExchangeRates> fromNinja(const QByteArray &json);

    /// Nothing if one of the currencies is unknown.
    [[nodiscard]] std::optional<double> convert(double amount, const QString &from, const QString &to) const;
    [[nodiscard]] bool isEmpty() const { return m_values.isEmpty(); }
    [[nodiscard]] qsizetype size() const { return m_values.size(); }

private:
    /// In units of a currency that differs between answers.
    QHash<QString, double> m_values;
};

} // namespace ec
