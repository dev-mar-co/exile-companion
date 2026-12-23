#pragma once

#include "testserver.h"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

/// Answers like the trade site and poe.ninja, with invented sellers and prices.
class FakeTrade {
public:
    int total = 34;
    int status = 200;
    QByteArray currency = "exalted";
    /// Items offered in bulk, by the currency they are offered for.
    QHash<QString, int> offers{{QStringLiteral("divine"), 3}, {QStringLiteral("exalted"), 12}};
    int offerTotal = 15;
    int retryAfter = 0;
    /// The picture of every item, as a PNG.
    QByteArray picture;

    FakeTrade()
    {
        server.answer = [this](const TestServer::Request &request) { return answer(request); };
    }

    [[nodiscard]] QUrl url() const { return server.url(); }
    [[nodiscard]] QList<TestServer::Request> to(const QByteArray &path) const
    {
        QList<TestServer::Request> found;
        for (const TestServer::Request &request : server.requests) {
            if (request.target.startsWith("/api/trade2/" + path))
                found << request;
        }
        return found;
    }
    [[nodiscard]] QJsonObject lastQuery(const QByteArray &path) const
    {
        const auto all = to(path);
        return all.isEmpty() ? QJsonObject() : QJsonDocument::fromJson(all.last().body).object()[u"query"].toObject();
    }

    TestServer server;

    /// Magic crossbows among rings, each as one of the two ways the site has
    /// described modifiers.
    [[nodiscard]] static QByteArray item(int n)
    {
        if (n % 5 == 2) {
            return R"({"name":"","typeLine":"Frosted Makeshift Crossbow of Success","rarity":"Magic","ilvl":3,"identified":true,)"
                   R"("properties":[{"name":"[Crossbow]","values":[],"displayMode":0},)"
                   R"({"name":"[Physical] Damage","values":[["6-11",0]],"displayMode":0},)"
                   R"({"name":"Cold Damage","values":[["3-4",5]],"displayMode":0},)"
                   R"({"name":"[Critical|Critical Hit] Chance","values":[["5.00%",0]],"displayMode":0},)"
                   R"({"name":"Attacks per Second","values":[["1.60",0]],"displayMode":0},)"
                   R"({"name":"Reload Time","values":[["0.80",0]],"displayMode":0}],)"
                   R"("explicitMods":["Adds 3 to 4 [Cold|Cold] Damage","Gain 5 Life per enemy killed"],)"
                   R"("extended":{"mods":{"explicit":[)"
                   R"({"name":"of Success","tier":"S8","magnitudes":[{"hash":"explicit.b","min":"4","max":"6"}]},)"
                   R"({"name":"Frosted","tier":"P10","magnitudes":[{"hash":"explicit.a","min":"2","max":"3"},{"hash":"explicit.a","min":"4","max":"6"}]}]},)"
                   R"("hashes":{"explicit":[["explicit.a",[1]],["explicit.b",[0]]]}}})";
        }
        return R"({"name":"Invented Loop","typeLine":"Ruby Ring",)"
               R"("rarity":"Rare","ilvl":)" + QByteArray::number(70 + n % 12)
            + R"(,"identified":true,"corrupted":true,"properties":[{"name":"Ring","values":[],"displayMode":0},{"name":"[Quality]","values":[["+20%",1]],"displayMode":0}],)"
              R"("requirements":[{"name":"Level","values":[["56",0]],"displayMode":0}],"implicitMods":["+24% to [Resistances|Fire Resistance]"],)"
              R"("explicitMods":[{"description":"+31% to [Resistances|Fire Resistance]","hash":"stat.explicit.stat_1","mods":[{"tier":"S3","magnitudes":[{"min":"31","max":"35"}]}]},)"
              R"({"description":"+68 to maximum Life","hash":"stat.fractured.stat_2","mods":[{"tier":"P5","magnitudes":[{"min":"55","max":"69"}]}]},)"
              R"({"description":"12% increased [Rarity|Rarity of Items] found","hash":"stat.desecrated.stat_3","mods":[{"tier":"S4","magnitudes":[{"min":"11","max":"14"}]}]}]})";
    }

private:
    static QByteArray file(const char *name)
    {
        QFile file(QStringLiteral(EC_FIXTURES "/answers/") + QString::fromLatin1(name));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

    TestServer::Answer answer(const TestServer::Request &request)
    {
        if (request.target.startsWith("/poe2/api/economy"))
            return {.body = file("ninja-currency.json")};
        if (request.target.endsWith("data/leagues"))
            return {.body = file("leagues.json")};
        if (request.target.endsWith("data/stats"))
            return {.body = R"({"result":[{"id":"explicit","entries":[{"id":"explicit.stat_1","text":"# to Example"}]}]})"};
        if (request.target.endsWith("data/items"))
            return {.body = R"({"result":[{"id":"weapon","entries":[{"type":"Example Bow"}]}]})"};

        if (request.target.startsWith("/gen/"))
            return {.status = picture.isEmpty() ? 404 : 200, .body = picture};

        TestServer::Answer reply;
        reply.status = status;
        reply.headers = {{"X-Rate-Limit-Rules", "Ip"}, {"X-Rate-Limit-Ip", "1000:1:1"}, {"X-Rate-Limit-Ip-State", "1:1:0"}};
        if (retryAfter > 0)
            reply.headers << std::pair<QByteArray, QByteArray>{"Retry-After", QByteArray::number(retryAfter)};
        if (status != 200)
            reply.body = R"({"error":{"code":1,"message":"Made up"}})";
        else if (request.target.contains("/search/"))
            reply.body = searchAnswer();
        else if (request.target.contains("/fetch/"))
            reply.body = listings(request.target);
        else
            reply.body = exchangeAnswer(request.body);
        return reply;
    }
    [[nodiscard]] QByteArray searchAnswer() const
    {
        QJsonArray ids;
        for (int i = 0; i < qMin(total, 100); ++i)
            ids << QString::fromLatin1(currency) + QLatin1Char('.') + QString::number(i);
        return QJsonDocument(QJsonObject{{QStringLiteral("id"), QStringLiteral("Found1")},
                                         {QStringLiteral("total"), total},
                                         {QStringLiteral("result"), ids}}).toJson();
    }
    [[nodiscard]] QByteArray listings(const QByteArray &target) const
    {
        static constexpr const char *names[] = {"Aurel", "Brisa", "Caio", "Dalva", "Elmo", "Flora", "Guto"};
        QByteArray out = R"({"result":[)";
        const QByteArray ids = target.sliced(target.lastIndexOf('/') + 1).split('?').first();
        for (const QByteArray &id : ids.split(',')) {
            const int n = id.sliced(id.lastIndexOf('.') + 1).toInt();
            const int who = n == 1 ? 0 : n; // The first seller has two.
            const QByteArray seller = QByteArray(names[who % 7]) + '#' + QByteArray::number(1000 + who);
            const bool divines = n % 10 > 6 && currency == "exalted";
            const QByteArray price = QByteArray::number(divines ? 1 + n / 10 : 20 + 7 * n);
            if (!out.endsWith('['))
                out += ',';
            out += R"({"id":")" + id + R"(","listing":{"indexed":")"
                + QDateTime::currentDateTimeUtc().addSecs(-900 * (1 + n * n)).toString(Qt::ISODate).toLatin1()
                + R"(","price":{"type":"~b/o","amount":)" + price + R"(,"currency":")" + (divines ? "divine" : currency)
                + R"("},"account":{"name":")" + seller + R"(","online":)"
                + (n % 3 == 0 ? "null" : R"({"league":"Standard"})") + R"(}},"item":)" + item(n).replace(0, 1, R"({"icon":")" + url().toEncoded() + "/gen/" + QByteArray::number(n % 5) + R"(.png",)") + "}";
        }
        return out + "]}";
    }
    [[nodiscard]] QByteArray exchangeAnswer(const QByteArray &body) const
    {
        QJsonObject result;
        const QJsonArray have = QJsonDocument::fromJson(body).object()[u"query"][u"have"].toArray();
        for (const QJsonValueConstRef entry : have) {
            const QString pay = entry.toString();
            for (int i = 0; i < offers.value(pay); ++i) {
                const QString id = pay + QString::number(i);
                const QByteArray json = R"({"indexed":"2026-06-18T17:00:00Z","account":{"name":"Seller#)" + QByteArray::number(i)
                    + R"(","online":{"league":"Standard"}},"offers":[{"exchange":{"currency":")" + pay.toLatin1()
                    + R"(","amount":)" + QByteArray::number(190 + i) + R"(},"item":{"currency":"x","amount":)"
                    + QByteArray::number(1 + i % 2) + R"(,"stock":)" + QByteArray::number(i * 5) + "}}]}";
                result.insert(id, QJsonObject{{QStringLiteral("id"), id},
                                              {QStringLiteral("listing"), QJsonDocument::fromJson(json).object()}});
            }
        }
        const int all = have.size() == 1 ? offers.value(have.first().toString()) : offerTotal;
        return QJsonDocument(QJsonObject{{QStringLiteral("id"), QStringLiteral("Bulk1")},
                                         {QStringLiteral("total"), all},
                                         {QStringLiteral("result"), result}}).toJson();
    }
};
