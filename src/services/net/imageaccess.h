#pragma once

#include <QNetworkAccessManager>
#include <QUrl>

namespace ec {

/// Loads pictures from one server and keeps them on disk. The addresses come
/// from answers of the trade site, so anything elsewhere is refused.
class ImageAccess : public QNetworkAccessManager {
    Q_OBJECT
public:
    ImageAccess(const QUrl &server, const QString &userAgent, const QString &cacheDirectory, QObject *parent = nullptr);

protected:
    QNetworkReply *createRequest(Operation operation, const QNetworkRequest &request, QIODevice *data) override;

private:
    QUrl m_server;
    QByteArray m_userAgent;
};

} // namespace ec
