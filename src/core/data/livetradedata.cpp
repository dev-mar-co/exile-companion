#include "core/data/livetradedata.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace ec {
namespace {

using L1 = QLatin1StringView;

/// Brings a text of the site to the form that the parser looks for.
QString normalised(QString text)
{
    text = withoutTradeMarkup(std::move(text));
    // The parser takes the sign as part of the number.
    text.replace(QStringLiteral("+#"), QStringLiteral("#"));
    return text;
}

} // namespace

QString withoutTradeMarkup(QString text)
{
    static const QRegularExpression markup(QStringLiteral(R"(\[(?:[^\]|]+\|)?([^\]|]+)\])"));
    text.replace(markup, QStringLiteral("\\1"));
    return text;
}

Result<LiveTradeData> LiveTradeData::fromJson(const QByteArray &stats, const QByteArray &items)
{
    const auto groups = [](const QByteArray &json) {
        return QJsonDocument::fromJson(json).object().value(L1("result")).toArray();
    };
    LiveTradeData data;
    QHash<QString, QHash<QString, QStringList>> localStats;
    const QString localSuffix = QStringLiteral(" (Local)");

    for (const QJsonValueConstRef group : groups(stats)) {
        const QString type = group.toObject().value(L1("id")).toString();
        for (const QJsonValueConstRef value : group.toObject().value(L1("entries")).toArray()) {
            const QString id = value.toObject().value(L1("id")).toString();
            QString text = normalised(value.toObject().value(L1("text")).toString());
            if (id.isEmpty() || text.isEmpty())
                continue;
            const bool local = text.endsWith(localSuffix);
            if (local)
                text.chop(localSuffix.size());
            (local ? localStats : data.m_stats)[text][type].append(id);
        }
    }
    // The game does not tell local stats apart. They only stand in where no
    // other stat has the same text and type, as a wrong id gives a wrong price.
    for (auto it = localStats.cbegin(); it != localStats.cend(); ++it) {
        auto &types = data.m_stats[it.key()];
        for (auto type = it->cbegin(); type != it->cend(); ++type) {
            if (!types.contains(type.key()))
                types.insert(type.key(), type.value());
        }
    }

    for (const QJsonValueConstRef group : groups(items)) {
        for (const QJsonValueConstRef value : group.toObject().value(L1("entries")).toArray()) {
            const QString type = value.toObject().value(L1("type")).toString();
            const QString name = value.toObject().value(L1("name")).toString();
            if (!type.isEmpty())
                data.m_types.insert(type);
            if (!name.isEmpty())
                data.m_uniques.insert({name, type});
        }
    }
    if (data.m_stats.isEmpty() || data.m_types.isEmpty())
        return Error{QStringLiteral("trade.data"), QStringLiteral("no stats or no items in the answer")};
    return data;
}

QHash<QString, QStringList> LiveTradeData::findStat(const QString &text) const
{
    return m_stats.value(text);
}

bool LiveTradeData::hasUnique(const QString &name, const QString &base) const
{
    return m_uniques.contains({name, base});
}

} // namespace ec
