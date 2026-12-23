#include "services/rates/exchangerates.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

using namespace Qt::StringLiterals;

namespace ec {

Result<ExchangeRates> ExchangeRates::fromNinja(const QByteArray &json)
{
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QJsonObject core = root.value("core"_L1).toObject();
    const QString primary = core.value("primary"_L1).toString();
    if (primary.isEmpty())
        return Error{u"rates.badAnswer"_s, u"no primary currency"_s};

    ExchangeRates out;
    for (const QJsonValueConstRef line : root.value("lines"_L1).toArray()) {
        const QString id = line.toObject().value("id"_L1).toString();
        const double value = line.toObject().value("primaryValue"_L1).toDouble();
        if (!id.isEmpty() && value > 0)
            out.m_values.insert(id, value);
    }
    // "1 divine = 195 exalted", with more digits than the lines have.
    const QJsonObject rates = core.value("rates"_L1).toObject();
    for (auto it = rates.begin(); it != rates.end(); ++it) {
        if (it->toDouble() > 0)
            out.m_values.insert(it.key(), 1 / it->toDouble());
    }
    if (out.m_values.isEmpty())
        return Error{u"rates.badAnswer"_s, u"no rates"_s};
    out.m_values.insert(primary, 1);
    return out;
}

std::optional<double> ExchangeRates::convert(double amount, const QString &from, const QString &to) const
{
    if (from == to)
        return amount;
    const double source = m_values.value(from);
    const double target = m_values.value(to);
    if (source <= 0 || target <= 0)
        return std::nullopt;
    return amount * source / target;
}

} // namespace ec
