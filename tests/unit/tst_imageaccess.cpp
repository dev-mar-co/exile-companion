#include "services/net/imageaccess.h"
#include "testserver.h"

#include <QNetworkReply>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ec;

class TestImageAccess : public QObject {
    Q_OBJECT

    static std::pair<QNetworkReply::NetworkError, QByteArray> get(ImageAccess &access, const QUrl &url)
    {
        const std::unique_ptr<QNetworkReply> reply(access.get(QNetworkRequest(url)));
        if (!reply->isFinished())
            QSignalSpy(reply.get(), &QNetworkReply::finished).wait();
        return {reply->error(), reply->readAll()};
    }

private Q_SLOTS:
    void keepsPictures()
    {
        TestServer server;
        server.answer = [](const TestServer::Request &) {
            return TestServer::Answer{.body = "picture", .headers = {{"Cache-Control", "public, max-age=86400"}}};
        };
        QTemporaryDir cache;
        for (int i = 0; i < 2; ++i) { // As in two runs of the application.
            ImageAccess access(server.url(), u"ExileCompanion/1"_s, cache.path());
            QCOMPARE(get(access, server.url().resolved(QUrl(u"/gen/a.png"_s))).second, QByteArray("picture"));
        }
        QCOMPARE(server.requests.size(), 1);
        QCOMPARE(server.requests.first().headers.value("user-agent"), QByteArray("ExileCompanion/1"));
    }
    void refusesOtherServers()
    {
        TestServer server;
        TestServer other;
        server.answer = [&](const TestServer::Request &) {
            return TestServer::Answer{.status = 302, .headers = {{"Location", other.url().toEncoded() + "/b.png"}}};
        };
        QTemporaryDir cache;
        ImageAccess access(server.url(), u"ExileCompanion/1"_s, cache.path());
        QVERIFY(get(access, other.url()).first != QNetworkReply::NoError);
        QVERIFY(get(access, server.url()).first != QNetworkReply::NoError); // It points elsewhere.
        QCOMPARE(server.requests.size(), 1);
        QCOMPARE(other.requests.size(), 0);
    }
};

QTEST_GUILESS_MAIN(TestImageAccess)
#include "tst_imageaccess.moc"
