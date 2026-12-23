#pragma once

#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

#include <functional>

/// A small HTTP server on this machine, so that the tests never go online.
class TestServer : public QObject {
public:
    struct Request {
        QByteArray method;
        /// With the query, as sent.
        QByteArray target;
        /// By name in lower case.
        QHash<QByteArray, QByteArray> headers;
        QByteArray body;
    };
    struct Answer {
        int status = 200;
        QByteArray body = "{}";
        QList<std::pair<QByteArray, QByteArray>> headers = {};
        /// Keeps the client waiting forever.
        bool silent = false;
    };

    TestServer()
    {
        m_server.listen(QHostAddress::LocalHost);
        connect(&m_server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *socket = m_server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }

    [[nodiscard]] QUrl url() const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1").arg(m_server.serverPort()));
    }
    void close() { m_server.close(); }

    std::function<Answer(const Request &)> answer = [](const Request &) { return Answer{}; };
    QList<Request> requests;

private:
    void read(QTcpSocket *socket)
    {
        QByteArray data = socket->property("data").toByteArray() + socket->readAll();
        socket->setProperty("data", data);
        const qsizetype end = data.indexOf("\r\n\r\n");
        if (end < 0)
            return;
        Request request;
        const QList<QByteArray> lines = data.left(end).split('\n');
        const QList<QByteArray> first = lines.first().split(' ');
        request.method = first.at(0);
        request.target = first.at(1);
        for (const QByteArray &line : lines.mid(1)) {
            const qsizetype colon = line.indexOf(':');
            request.headers.insert(line.left(colon).toLower(), line.mid(colon + 1).trimmed());
        }
        request.body = data.mid(end + 4);
        if (request.body.size() < request.headers.value("content-length").toInt())
            return;
        requests << request;
        const Answer reply = answer(request);
        if (reply.silent)
            return;
        socket->write("HTTP/1.1 " + QByteArray::number(reply.status) + " x\r\nConnection: close\r\nContent-Length: "
                      + QByteArray::number(reply.body.size()) + "\r\n");
        for (const auto &[name, value] : reply.headers)
            socket->write(name + ": " + value + "\r\n");
        socket->write("\r\n" + reply.body);
        socket->disconnectFromHost();
    }

    QTcpServer m_server;
};
