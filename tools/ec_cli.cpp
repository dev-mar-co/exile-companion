// Reads an item text and prints what the parser makes of it, or the search that
// would be sent to the trade site, as JSON. Only --search and --leagues go online.

#include "core/item/itemparser.h"
#include "core/pricing/presets.h"
#include "core/pricing/tradequery.h"
#include "services/data/datalocation.h"
#include "services/trade/bulksearch.h"
#include "services/trade/listingsearch.h"
#include "services/trade/tradesite.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

#include <cstdio>

using namespace Qt::StringLiterals;

namespace {

int fail(const QString &message)
{
    QTextStream(stderr) << message << Qt::endl;
    return 1;
}

int fail(const ec::Error &error) { return fail(error.code + u": "_s + error.detail); }

std::optional<QByteArray> read(const QString &path)
{
    QFile file(path);
    const bool open = path == "-"_L1 ? file.open(stdin, QIODevice::ReadOnly) : file.open(QIODevice::ReadOnly);
    return open ? std::optional(file.readAll()) : std::nullopt;
}

template<typename T>
void put(QJsonObject &json, const QString &key, const std::optional<T> &value)
{
    if (value)
        json.insert(key, *value);
}

QString rarityText(ec::Rarity rarity)
{
    switch (rarity) {
    case ec::Rarity::Normal: return u"normal"_s;
    case ec::Rarity::Magic: return u"magic"_s;
    case ec::Rarity::Rare: return u"rare"_s;
    case ec::Rarity::Unique: return u"unique"_s;
    }
    Q_UNREACHABLE_RETURN({});
}

QJsonObject toJson(const ec::Item &item)
{
    QJsonObject json{{u"base"_s, item.base->ref}, {u"baseKnown"_s, item.baseKnown}, {u"category"_s, item.category}};
    if (item.rarity)
        json.insert(u"rarity"_s, rarityText(*item.rarity));
    if (!item.title.isEmpty())
        json.insert(u"title"_s, item.title);
    put(json, u"itemLevel"_s, item.itemLevel);
    put(json, u"quality"_s, item.quality);
    put(json, u"gemLevel"_s, item.gemLevel);
    put(json, u"areaLevel"_s, item.areaLevel);
    put(json, u"spirit"_s, item.spirit);
    put(json, u"physical"_s, item.weapon.physical);
    put(json, u"fire"_s, item.weapon.fire);
    put(json, u"cold"_s, item.weapon.cold);
    put(json, u"lightning"_s, item.weapon.lightning);
    put(json, u"critChance"_s, item.weapon.critChance);
    put(json, u"attacksPerSecond"_s, item.weapon.attacksPerSecond);
    put(json, u"armour"_s, item.defences.armour);
    put(json, u"evasion"_s, item.defences.evasion);
    put(json, u"energyShield"_s, item.defences.energyShield);
    put(json, u"runicWard"_s, item.defences.runicWard);
    put(json, u"block"_s, item.defences.block);
    if (item.sockets)
        json.insert(u"sockets"_s, item.sockets->current);
    if (item.stack)
        json.insert(u"stack"_s, item.stack->count);
    if (item.waystone)
        json.insert(u"waystoneTier"_s, item.waystone->tier);
    if (!item.note.isEmpty())
        json.insert(u"note"_s, item.note);
    const std::pair<QString, bool> flags[] = {
        {u"unidentified"_s, item.unidentified}, {u"corrupted"_s, item.corrupted},
        {u"mirrored"_s, item.mirrored},         {u"sanctified"_s, item.sanctified},
        {u"fractured"_s, item.fractured},       {u"veiled"_s, item.veiled},
    };
    for (const auto &[name, set] : flags) {
        if (set)
            json.insert(name, true);
    }

    QJsonArray stats;
    for (const ec::StatTotal &total : item.stats) {
        const QString type = ec::tradeName(total.type);
        QJsonObject stat{{u"ref"_s, total.stat->ref}, {u"type"_s, type},
                         {u"ids"_s, QJsonArray::fromStringList(total.stat->tradeIds.value(type))}};
        if (const auto roll = total.total()) {
            stat.insert(u"value"_s, roll->value);
            stat.insert(u"range"_s, QJsonArray{roll->min, roll->max});
        }
        if (total.sources.first().stat.live)
            stat.insert(u"live"_s, true);
        stats << stat;
    }
    json.insert(u"stats"_s, stats);

    QJsonArray unknown;
    for (const auto &line : item.unknownLines)
        unknown << line.text;
    json.insert(u"unknown"_s, unknown);
    return json;
}

QString priceText(const std::optional<ec::Money> &price)
{
    return price ? u"%1 %2"_s.arg(price->amount).arg(price->currency) : u"no price"_s;
}

/// Searches with the most fitting preset and prints what comes back.
int search(const ec::Item &item, const ec::GameData &data, ec::TradeSite &site, const QString &league)
{
    QTextStream out(stdout);
    QEventLoop loop;
    const ec::Preset preset = ec::makePresets(item, data, {}).first();
    if (ec::tradeApi(item, preset) == ec::TradeApi::Exchange) {
        const QStringList payWith = ec::BulkSearch::payWith(item.base->tradeTag);
        int status = 0;
        site.exchange(league, ec::makeExchangeQuery(item.base->tradeTag, payWith, u"online"_s), &loop,
                      [&](const ec::Result<ec::ExchangeResult> &result) {
            loop.quit();
            if (!result) {
                status = fail(result.error());
                return;
            }
            out << result.value().total << " offers" << Qt::endl;
            for (const QString &currency : payWith) {
                for (const auto &offer : ec::offersFor(result.value(), currency, 8))
                    out << offer.unitPrice() << ' ' << currency << "  stock " << offer.stock << Qt::endl;
            }
        });
        loop.exec();
        return status;
    }
    ec::ListingSearch search(site);
    QObject::connect(&search, &ec::ListingSearch::changed, &loop, [&] {
        if (!search.isRunning())
            loop.quit();
    });
    search.start(league, ec::makeSearchQuery(preset, {}, data));
    loop.exec();
    out << search.result().total << " listings" << Qt::endl;
    for (const ec::ListingGroup &group : search.groups()) {
        out << priceText(group.listing.price) << "  x" << group.listings << "  ilvl " << group.listing.item.itemLevel
            << "  " << group.listing.listed.toString(Qt::ISODate) << Qt::endl;
    }
    if (!search.result().id.isEmpty())
        out << site.searchPage(league, search.result().id).toString(QUrl::FullyEncoded) << Qt::endl;
    return search.error() ? fail(*search.error()) : 0;
}

int printLeagues(ec::TradeSite &site)
{
    QEventLoop loop;
    int status = 0;
    site.leagues(&loop, [&](const ec::Result<QList<ec::League>> &result) {
        loop.quit();
        if (!result) {
            status = fail(result.error());
            return;
        }
        for (const ec::League &league : result.value())
            QTextStream(stdout) << league.id << Qt::endl;
    });
    loop.exec();
    return status;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCommandLineParser options;
    options.setApplicationDescription(u"Shows how Exile Companion reads an item."_s);
    options.addHelpOption();
    const QCommandLineOption dataOption(u"data"_s, u"Directory of the data pack."_s, u"directory"_s);
    const QCommandLineOption statsOption(u"live-stats"_s, u"Saved answer of data/stats."_s, u"file"_s);
    const QCommandLineOption itemsOption(u"live-items"_s, u"Saved answer of data/items."_s, u"file"_s);
    const QCommandLineOption timeOption(u"time"_s, u"Print how long loading and parsing took."_s);
    const QCommandLineOption queryOption(u"query"_s, u"Print the search of each preset instead."_s);
    options.addOption(queryOption);
    const QCommandLineOption searchOption(u"search"_s, u"Go online and search in this league."_s, u"league"_s);
    const QCommandLineOption leaguesOption(u"leagues"_s, u"Go online and print the leagues."_s);
    const QCommandLineOption serverOption(u"server"_s, u"Use this server instead of the trade site."_s, u"url"_s,
                                          u"https://www.pathofexile.com"_s);
    options.addOptions({searchOption, leaguesOption, serverOption});
    options.addOptions({dataOption, statsOption, itemsOption, timeOption});
    options.addPositionalArgument(u"files"_s, u"Item texts, or - for the standard input."_s, u"[files...]"_s);
    options.process(app);

    ec::HttpClient http(QStringLiteral("ExileCompanion/" EC_VERSION));
    ec::TradeSite site(http, QUrl(options.value(serverOption)));
    if (options.isSet(leaguesOption))
        return printLeagues(site);

    const QString directory = options.isSet(dataOption)
        ? options.value(dataOption)
        : ec::datalocation::find(QCoreApplication::applicationDirPath(), u"en"_s);
    if (directory.isEmpty())
        return fail(u"No data pack found. Use --data."_s);

    QElapsedTimer timer;
    timer.start();
    const auto data = ec::GameData::load(directory);
    if (!data)
        return fail(data.error());
    if (options.isSet(timeOption))
        QTextStream(stderr) << "load: " << timer.elapsed() << " ms" << Qt::endl;

    std::optional<ec::LiveTradeData> live;
    if (options.isSet(statsOption) && options.isSet(itemsOption)) {
        const auto stats = read(options.value(statsOption));
        const auto items = read(options.value(itemsOption));
        if (!stats || !items)
            return fail(u"Cannot read the saved answers."_s);
        const auto parsed = ec::LiveTradeData::fromJson(*stats, *items);
        if (!parsed)
            return fail(parsed.error());
        live = parsed.value();
    }

    const ec::ItemParser parser(*data.value(), live ? &*live : nullptr);
    QStringList files = options.positionalArguments();
    if (files.isEmpty())
        files << u"-"_s;
    int status = 0;
    for (const QString &path : std::as_const(files)) {
        const auto text = read(path);
        if (!text)
            return fail(u"Cannot read "_s + path);
        timer.restart();
        const auto item = parser.parse(QString::fromUtf8(*text));
        const auto elapsed = timer.nsecsElapsed() / 1000;
        if (options.isSet(timeOption))
            QTextStream(stderr) << path << ": " << elapsed << " us" << Qt::endl;
        if (!item) {
            status = fail(item.error());
            continue;
        }
        if (options.isSet(searchOption)) {
            status |= search(item.value(), *data.value(), site, options.value(searchOption));
            continue;
        }
        if (!options.isSet(queryOption)) {
            QTextStream(stdout) << QJsonDocument(toJson(item.value())).toJson();
            continue;
        }
        for (const ec::Preset &preset : ec::makePresets(item.value(), *data.value(), {})) {
            const bool bulk = ec::tradeApi(item.value(), preset) == ec::TradeApi::Exchange;
            const QJsonObject query = bulk
                ? ec::makeExchangeQuery(item.value().base->tradeTag,
                                        ec::BulkSearch::payWith(item.value().base->tradeTag), u"online"_s)
                : ec::makeSearchQuery(preset, {}, *data.value());
            QTextStream(stdout) << QJsonDocument(query).toJson();
        }
    }
    return status;
}
