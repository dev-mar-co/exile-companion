#include "services/trade/tradeanswers.h"

#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ec::tradeanswers {
namespace {

Error badAnswer(const QString &detail) { return {u"trade.badAnswer"_s, detail}; }

QDateTime time(const QJsonValue &value) { return QDateTime::fromString(value.toString(), Qt::ISODate); }

Seller seller(const QJsonObject &account)
{
    Seller out;
    out.account = account.value("name"_L1).toString();
    const QJsonValue online = account.value("online"_L1);
    if (online.isObject()) {
        out.status = online.toObject().value("status"_L1) == "afk"_L1 ? Seller::Status::Away
                                                                     : Seller::Status::Online;
    }
    return out;
}

} // namespace

Result<QJsonObject> read(const HttpResponse &response)
{
    if (response.failure == HttpResponse::Failure::Timeout)
        return Error{u"network.timeout"_s, response.failureText};
    if (response.failure != HttpResponse::Failure::None)
        return Error{u"network.failed"_s, response.failureText};

    const QString status = u"HTTP %1"_s.arg(response.status);
    if (response.status == 429) {
        Error error{u"trade.rateLimited"_s, status};
        error.retryAfter = response.headers.value("retry-after").toInt();
        return error;
    }
    const bool html = response.headers.value("content-type").startsWith("text/html");
    if (response.headers.contains("cf-mitigated") || (response.status == 403 && html))
        return Error{u"trade.blocked"_s, status};
    if (response.status >= 500)
        return Error{u"trade.unavailable"_s, status};

    const QJsonDocument document = QJsonDocument::fromJson(response.body);
    const QJsonObject answer = document.object();
    if (const QJsonValue error = answer.value("error"_L1); error.isObject()) {
        const QString message = error.toObject().value("message"_L1).toString();
        const bool complex = message.contains("too complex"_L1, Qt::CaseInsensitive);
        return Error{complex ? u"trade.tooComplex"_s : u"trade.refused"_s, message};
    }
    if (response.status != 200)
        return Error{u"trade.refused"_s, status};
    if (!document.isObject())
        return badAnswer(u"no JSON object"_s);
    return answer;
}

Result<QList<League>> leagues(const QJsonObject &answer)
{
    QList<League> out;
    for (const QJsonValueConstRef entry : answer.value("result"_L1).toArray()) {
        const QJsonObject league = entry.toObject();
        const QString id = league.value("id"_L1).toString();
        // The same list once held leagues of the first game.
        if (id.isEmpty() || league.value("realm"_L1).toString(u"poe2"_s) != "poe2"_L1)
            continue;
        out << League{id, league.value("text"_L1).toString(id)};
    }
    if (out.isEmpty())
        return badAnswer(u"no leagues"_s);
    return out;
}

Result<SearchResult> search(const QJsonObject &answer)
{
    SearchResult out;
    out.id = answer.value("id"_L1).toString();
    const QJsonValue result = answer.value("result"_L1);
    if (out.id.isEmpty() || !result.isArray())
        return badAnswer(u"search without id or result"_s);
    for (const QJsonValueConstRef id : result.toArray())
        out.listings << id.toString();
    out.total = std::max(answer.value("total"_L1).toInt(), int(out.listings.size()));
    return out;
}

Result<QList<Listing>> listings(const QJsonObject &answer)
{
    const QJsonValue result = answer.value("result"_L1);
    if (!result.isArray())
        return badAnswer(u"listings without result"_s);
    QList<Listing> out;
    for (const QJsonValueConstRef entry : result.toArray()) {
        // Null or gone: sold since the search.
        const QJsonObject json = entry.toObject();
        if (json.isEmpty() || json.value("gone"_L1).toBool())
            continue;
        const QJsonObject data = json.value("listing"_L1).toObject();
        Listing listing;
        listing.id = json.value("id"_L1).toString();
        listing.listed = time(data.value("indexed"_L1));
        listing.seller = seller(data.value("account"_L1).toObject());
        listing.fee = data.value("fee"_L1).toInt();
        const QJsonObject price = data.value("price"_L1).toObject();
        const Money money{price.value("amount"_L1).toDouble(), price.value("currency"_L1).toString()};
        if (money.amount > 0 && !money.currency.isEmpty())
            listing.price = money;
        listing.item = listedItem(json.value("item"_L1).toObject());
        out << listing;
    }
    return out;
}

Result<ExchangeResult> exchange(const QJsonObject &answer)
{
    ExchangeResult out;
    out.id = answer.value("id"_L1).toString();
    out.total = answer.value("total"_L1).toInt();
    const QJsonValue result = answer.value("result"_L1);
    // An object by id, which becomes an array when there is nothing in it.
    if (out.id.isEmpty() || !(result.isObject() || result.isArray()))
        return badAnswer(u"exchange without id or result"_s);
    const QJsonObject entries = result.toObject();
    for (const QJsonValueConstRef entry : entries) {
        const QJsonObject data = entry.toObject().value("listing"_L1).toObject();
        const QJsonArray offers = data.value("offers"_L1).toArray();
        // Several offers in one listing are a choice, which has no single price.
        if (offers.size() != 1)
            continue;
        const QJsonObject pay = offers.first().toObject().value("exchange"_L1).toObject();
        const QJsonObject get = offers.first().toObject().value("item"_L1).toObject();
        ExchangeOffer offer;
        offer.id = entry.toObject().value("id"_L1).toString();
        offer.listed = time(data.value("indexed"_L1));
        offer.seller = seller(data.value("account"_L1).toObject());
        offer.pay = {pay.value("amount"_L1).toDouble(), pay.value("currency"_L1).toString()};
        offer.amount = get.value("amount"_L1).toDouble();
        offer.stock = get.value("stock"_L1).toInt();
        if (offer.amount > 0 && offer.pay.amount > 0)
            out.offers << offer;
    }
    std::ranges::stable_sort(out.offers, {}, &ExchangeOffer::unitPrice);
    return out;
}

} // namespace ec::tradeanswers
