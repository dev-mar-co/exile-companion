#include "services/trade/livedatastore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QSaveFile>

Q_LOGGING_CATEGORY(lcLiveData, "ec.livedata")

using namespace Qt::StringLiterals;

namespace ec {

LiveDataStore::LiveDataStore(ItemSearchProvider &provider, QString directory, QObject *parent)
    : QObject(parent), m_provider(provider), m_directory(std::move(directory))
{
}

void LiveDataStore::load()
{
    const QDir directory(m_directory);
    QFile stats(directory.filePath(u"stats.json"_s));
    QFile items(directory.filePath(u"items.json"_s));
    if (!stats.open(QIODevice::ReadOnly) || !items.open(QIODevice::ReadOnly))
        return;
    auto data = LiveTradeData::fromJson(stats.readAll(), items.readAll());
    if (!data) {
        qCWarning(lcLiveData).noquote() << "Saved lists ignored:" << data.error().detail;
        return;
    }
    m_data = std::make_shared<const LiveTradeData>(std::move(data).value());
    m_updated = std::min(QFileInfo(stats).lastModified(), QFileInfo(items).lastModified());
    Q_EMIT changed();
}

void LiveDataStore::refresh(bool force)
{
    const bool current = m_data && m_updated.addSecs(maxAgeHours * 3'600) > QDateTime::currentDateTime();
    if (m_loading || (current && !force))
        return;
    m_loading = true;
    m_provider.data(u"stats"_s, this, [this](const Result<QByteArray> &stats) {
        if (!stats) {
            finish(stats.error());
            return;
        }
        m_provider.data(u"items"_s, this, [this, stats = stats.value()](const Result<QByteArray> &items) {
            if (!items) {
                finish(items.error());
                return;
            }
            auto data = LiveTradeData::fromJson(stats, items.value());
            if (!data) {
                finish(data.error());
                return;
            }
            m_data = std::make_shared<const LiveTradeData>(std::move(data).value());
            m_updated = QDateTime::currentDateTime();
            const Status saved = save(stats, items.value());
            finish(saved ? std::nullopt : std::optional(saved.error()));
        });
    });
}

Status LiveDataStore::save(const QByteArray &stats, const QByteArray &items)
{
    const QDir directory(m_directory);
    if (!directory.mkpath(u"."_s))
        return Error{u"livedata.write"_s, m_directory};
    const std::pair<QString, const QByteArray &> files[] = {{u"stats.json"_s, stats}, {u"items.json"_s, items}};
    for (const auto &[name, content] : files) {
        QSaveFile file(directory.filePath(name));
        if (!file.open(QIODevice::WriteOnly) || file.write(content) < 0 || !file.commit())
            return Error{u"livedata.write"_s, file.errorString()};
    }
    return success();
}

void LiveDataStore::finish(const std::optional<Error> &error)
{
    m_loading = false;
    m_error = error;
    if (error)
        qCWarning(lcLiveData).noquote() << error->code << error->detail;
    Q_EMIT changed();
}

} // namespace ec
