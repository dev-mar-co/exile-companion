#include "services/net/imageaccess.h"

#include <QNetworkDiskCache>
#include <QNetworkRequest>

namespace ec {

ImageAccess::ImageAccess(const QUrl &server, const QString &userAgent, const QString &cacheDirectory, QObject *parent)
    : QNetworkAccessManager(parent), m_server(server), m_userAgent(userAgent.toUtf8())
{
    auto *cache = new QNetworkDiskCache(this);
    cache->setCacheDirectory(cacheDirectory);
    cache->setMaximumCacheSize(30 * 1024 * 1024);
    setCache(cache);
}

QNetworkReply *ImageAccess::createRequest(Operation operation, const QNetworkRequest &request, QIODevice *data)
{
    const QUrl url = request.url();
    const bool allowed = operation == GetOperation && url.scheme() == m_server.scheme() && url.host() == m_server.host()
        && url.port() == m_server.port();
    if (!allowed) // An empty address fails without any connection.
        return QNetworkAccessManager::createRequest(GetOperation, QNetworkRequest(), nullptr);

    QNetworkRequest message(url);
    message.setHeader(QNetworkRequest::UserAgentHeader, m_userAgent);
    message.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    // The address of a picture changes with the picture.
    message.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
    message.setTransferTimeout(std::chrono::seconds(15));
    return QNetworkAccessManager::createRequest(operation, message, data);
}

} // namespace ec
