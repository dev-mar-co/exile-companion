#pragma once

#include <QByteArray>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>

#include <functional>
#include <optional>

namespace ec {

struct HttpRequest {
    QUrl url;
    /// Sent with POST. Without it the request is a GET.
    std::optional<QByteArray> json = std::nullopt;
};

struct HttpResponse {
    enum class Failure { None, Timeout, Connection };
    /// Whether an answer arrived at all. An error status is an answer too.
    Failure failure = Failure::None;
    QString failureText;
    int status = 0;
    /// By name in lower case.
    QHash<QByteArray, QByteArray> headers;
    QByteArray body;
};

/// Sends requests and gives back whatever happened, without judging it.
class HttpClient : public QObject {
    Q_OBJECT
public:
    using Handler = std::function<void(const HttpResponse &)>;

    /// The user agent names the application only, never the user.
    explicit HttpClient(const QString &userAgent, QObject *parent = nullptr);

    /// Calls `handler` later, unless `context` is gone by then.
    void send(const HttpRequest &request, QObject *context, Handler handler);

    void setTimeout(std::chrono::milliseconds timeout) { m_timeout = timeout; }

private:
    QNetworkAccessManager m_manager;
    QByteArray m_userAgent;
    std::chrono::milliseconds m_timeout{15'000};
};

} // namespace ec
