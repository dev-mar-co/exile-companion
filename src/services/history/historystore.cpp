#include "services/history/historystore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QSaveFile>
#include <QUuid>

#include <algorithm>

Q_LOGGING_CATEGORY(lcHistory, "ec.history")

using namespace Qt::StringLiterals;

namespace ec {
namespace {

QJsonObject toJson(const HistoryEntry &entry)
{
    QJsonObject json{{u"id"_s, entry.id},         {u"time"_s, entry.time.toUTC().toString(Qt::ISODate)},
                     {u"text"_s, entry.text},     {u"name"_s, entry.name},
                     {u"base"_s, entry.base},     {u"rarity"_s, entry.rarity},
                     {u"league"_s, entry.league}, {u"total"_s, entry.total}};
    if (entry.price)
        json.insert(u"price"_s, QJsonObject{{u"amount"_s, entry.price->amount}, {u"currency"_s, entry.price->currency}});
    return json;
}

std::optional<HistoryEntry> fromJson(const QJsonObject &json)
{
    HistoryEntry entry;
    entry.id = json.value("id"_L1).toString();
    entry.time = QDateTime::fromString(json.value("time"_L1).toString(), Qt::ISODate);
    entry.text = json.value("text"_L1).toString();
    entry.name = json.value("name"_L1).toString();
    entry.base = json.value("base"_L1).toString();
    entry.rarity = json.value("rarity"_L1).toString();
    entry.league = json.value("league"_L1).toString();
    entry.total = json.value("total"_L1).toInt(-1);
    const QJsonObject price = json.value("price"_L1).toObject();
    if (!price.isEmpty())
        entry.price = Money{price.value("amount"_L1).toDouble(), price.value("currency"_L1).toString()};
    const bool usable = !entry.id.isEmpty() && entry.time.isValid() && !entry.text.isEmpty();
    return usable ? std::optional(entry) : std::nullopt;
}

} // namespace

HistoryStore::HistoryStore(QString filePath, QObject *parent) : QObject(parent), m_filePath(std::move(filePath))
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(1'000);
    connect(&m_saveTimer, &QTimer::timeout, this, [this] { (void)save(); });
}

HistoryStore::~HistoryStore()
{
    if (m_saveTimer.isActive())
        (void)save();
}

Status HistoryStore::load()
{
    QFile file(m_filePath);
    if (!file.exists())
        return success();
    if (!file.open(QIODevice::ReadOnly))
        return Error{u"history.read"_s, file.errorString()};
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    if (root.value("version"_L1).toInt() != currentVersion) {
        const QString backup = m_filePath + u".invalid"_s;
        QFile::remove(backup);
        QFile::copy(m_filePath, backup);
        qCWarning(lcHistory).noquote() << "History ignored, copy kept at" << backup;
        return Error{u"history.invalid"_s, m_filePath};
    }
    m_entries.clear();
    for (const QJsonValueConstRef value : root.value("entries"_L1).toArray()) {
        if (const auto entry = fromJson(value.toObject()); entry && m_entries.size() < limit)
            m_entries << *entry;
    }
    Q_EMIT changed();
    return success();
}

Status HistoryStore::save()
{
    m_saveTimer.stop();
    QJsonArray entries;
    for (const HistoryEntry &entry : std::as_const(m_entries))
        entries << toJson(entry);
    const QJsonObject root{{u"version"_s, currentVersion}, {u"entries"_s, entries}};

    QDir().mkpath(QFileInfo(m_filePath).absolutePath());
    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(root).toJson(QJsonDocument::Compact)) < 0
        || !file.commit()) {
        qCWarning(lcHistory).noquote() << "Could not save the history:" << file.errorString();
        return Error{u"history.write"_s, file.errorString()};
    }
    return success();
}

const HistoryEntry *HistoryStore::find(const QString &id) const
{
    const auto it = std::ranges::find(m_entries, id, &HistoryEntry::id);
    return it == m_entries.end() ? nullptr : &*it;
}

void HistoryStore::touch()
{
    m_saveTimer.start();
    Q_EMIT changed();
}

QString HistoryStore::record(HistoryEntry entry)
{
    const auto former = std::ranges::find_if(m_entries, [&](const HistoryEntry &other) {
        // An item read before a league was chosen belongs to the chosen one.
        return other.text == entry.text && (other.league == entry.league || other.league.isEmpty())
            && std::abs(other.time.secsTo(entry.time)) < sameCheckSeconds;
    });
    if (former != m_entries.end()) {
        entry.id = former->id;
        // What is known about the price stays until there is something newer.
        entry.price = former->price;
        entry.total = former->total;
        m_entries.erase(former);
    } else {
        entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    m_entries.prepend(entry);
    if (m_entries.size() > limit)
        m_entries.resize(limit);
    touch();
    return entry.id;
}

void HistoryStore::setResult(const QString &id, const std::optional<Money> &price, int total)
{
    const auto entry = std::ranges::find(m_entries, id, &HistoryEntry::id);
    if (entry == m_entries.end())
        return;
    entry->price = price;
    entry->total = total;
    touch();
}

void HistoryStore::remove(const QString &id)
{
    if (m_entries.removeIf([&](const HistoryEntry &entry) { return entry.id == id; }) > 0)
        touch();
}

void HistoryStore::clear()
{
    m_entries.clear();
    touch();
    (void)save(); // Whoever wants it gone does not want to wait.
}

} // namespace ec
