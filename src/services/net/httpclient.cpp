#include "services/net/httpclient.h"

#include <QLoggingCategory>
#include <QNetworkReply>
#include <QPointer>

Q_LOGGING_CATEGORY(lcHttp, "ec.http")

namespace ec {

HttpClient::HttpClient(const QString &userAgent, QObject *parent)
    : QObject(parent), m_userAgent(userAgent.toUtf8())
{
}

void HttpClient::send(const HttpRequest &request, QObject *context, Handler handler)
{
    QNetworkRequest message(request.url);
    message.setHeader(QNetworkRequest::UserAgentHeader, m_userAgent);
    message.setRawHeader("Accept", "application/json");
    message.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    message.setTransferTimeout(m_timeout);
    if (request.json)
        message.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));

    QNetworkReply *reply = request.json ? m_manager.post(message, *request.json) : m_manager.get(message);
    connect(reply, &QNetworkReply::finished, this,
            [reply, context = QPointer(context), handler = std::move(handler)] {
                reply->deleteLater();
                HttpResponse response;
                response.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                // A connection that breaks within the body leaves half an answer.
                const bool complete = response.status != 0
                    && (reply->error() == QNetworkReply::NoError
                        || reply->error() >= QNetworkReply::ContentAccessDenied);
                if (!complete) {
                    response.failure = reply->error() == QNetworkReply::OperationCanceledError
                            || reply->error() == QNetworkReply::TimeoutError
                        ? HttpResponse::Failure::Timeout
                        : HttpResponse::Failure::Connection;
                    response.failureText = reply->errorString();
                }
                for (const auto &[name, value] : reply->rawHeaderPairs())
                    response.headers.insert(name.toLower(), value);
                response.body = reply->readAll();
                qCInfo(lcHttp).noquote() << reply->url().host() + reply->url().path().left(60)
                                         << response.status << response.body.size() << "bytes"
                                         << response.failureText;
                if (context)
                    handler(response);
            });
}

} // namespace ec
