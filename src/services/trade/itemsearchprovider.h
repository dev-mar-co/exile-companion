#pragma once

#include "core/common/result.h"
#include "services/trade/listing.h"

#include <QJsonObject>
#include <QObject>

#include <functional>

namespace ec {

/// Where prices come from. The trade site offers no documented interface for
/// this, so everything that depends on it stays behind this one and can be
/// replaced. Each handler is called once, later, unless `context` is gone.
class ItemSearchProvider : public QObject {
    Q_OBJECT
public:
    template<typename T>
    using Handler = std::function<void(const Result<T> &)>;

    /// Most listings that one `fetch` may ask for.
    static constexpr int fetchLimit = 10;

    using QObject::QObject;

    virtual void leagues(QObject *context, Handler<QList<League>> handler) = 0;
    virtual void search(const QString &league, const QJsonObject &query, QObject *context,
                        Handler<SearchResult> handler) = 0;
    virtual void fetch(const QString &searchId, const QStringList &listings, QObject *context,
                       Handler<QList<Listing>> handler) = 0;
    virtual void exchange(const QString &league, const QJsonObject &query, QObject *context,
                          Handler<ExchangeResult> handler) = 0;
    /// A raw list of the site: `stats` or `items`.
    virtual void data(const QString &name, QObject *context, Handler<QByteArray> handler) = 0;

    /// The search on the site, for a browser.
    [[nodiscard]] virtual QUrl searchPage(const QString &league, const QString &searchId) const = 0;
    [[nodiscard]] virtual QUrl searchPage(const QString &league, const QJsonObject &query) const = 0;
    /// Takes what `exchange` takes.
    [[nodiscard]] virtual QUrl exchangePage(const QString &league, const QJsonObject &query) const = 0;
};

} // namespace ec
