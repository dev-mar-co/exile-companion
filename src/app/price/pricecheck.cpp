#include "app/price/pricecheck.h"

#include "app/price/filteredits.h"
#include "core/item/itemparser.h"

#include <QDesktopServices>
#include <QLoggingCategory>

#include <algorithm>
#include <cmath>

Q_LOGGING_CATEGORY(lcPrice, "ec.price")

using namespace Qt::StringLiterals;
using ec::filteredits::numberText;

namespace ec {
namespace {

/// Time before a failed download of leagues or lists is tried again by itself.
constexpr qint64 prepareInterval = 5 * 60'000;

const QString exalted = u"exalted"_s;
const QString divine = u"divine"_s;

QString statusKey(Seller::Status status)
{
    switch (status) {
    case Seller::Status::Offline: return u"offline"_s;
    case Seller::Status::Online: return u"online"_s;
    case Seller::Status::Away: return u"away"_s;
    }
    Q_UNREACHABLE_RETURN({});
}

/// The price in divines, or in exalted orbs if it is less than one divine.
std::optional<Money> inCommonCurrency(const Money &price, const ExchangeRates &rates)
{
    const auto divines = rates.convert(price.amount, price.currency, divine);
    if (!divines)
        return std::nullopt;
    if (*divines >= 1)
        return Money{*divines, divine};
    const auto exalts = rates.convert(price.amount, price.currency, exalted);
    return exalts ? std::optional(Money{*exalts, exalted}) : std::nullopt;
}

ListingRow toRow(const ListingGroup &group, const ExchangeRates &rates)
{
    const Listing &listing = group.listing;
    ListingRow row;
    if (listing.price) {
        row.amount = numberText(listing.price->amount);
        row.currency = listing.price->currency;
        const auto common = inCommonCurrency(*listing.price, rates);
        if (common && common->currency != row.currency) {
            row.converted = numberText(common->amount, common->amount < 1 ? 2 : common->amount < 100 ? 1 : 0);
            row.convertedCurrency = common->currency;
        }
    }
    row.listings = group.listings;
    row.listed = listing.listed;
    row.seller = listing.seller.account;
    row.sellerStatus = statusKey(listing.seller.status);
    row.item = itemCard(listing.item);
    return row;
}

OfferRow toRow(const ExchangeOffer &offer)
{
    OfferRow row;
    row.unitPrice = numberText(offer.unitPrice(), 4);
    row.pay = numberText(offer.pay.amount);
    row.get = numberText(offer.amount);
    row.stock = offer.stock;
    row.trades = int(std::floor(offer.stock / offer.amount));
    row.listed = offer.listed;
    row.seller = offer.seller.account;
    row.sellerStatus = statusKey(offer.seller.status);
    return row;
}

} // namespace

PriceCheck::PriceCheck(std::shared_ptr<const GameData> data, ItemSearchProvider &provider, RatesProvider &rates,
                       Settings &settings, const QString &liveDataDirectory, QObject *parent)
    : QObject(parent)
    , m_data(std::move(data))
    , m_provider(provider)
    , m_rates(rates)
    , m_settings(settings)
    , m_leagues(provider, settings)
    , m_live(provider, liveDataDirectory)
    , m_league(settings.league())
    , m_listingSearch(provider)
    , m_bulkSearch(provider)
{
    connect(&m_leagues, &LeagueList::changed, this, &PriceCheck::onLeagues);
    connect(&m_listingSearch, &ListingSearch::changed, this, &PriceCheck::onListings);
    connect(&m_bulkSearch, &BulkSearch::changed, this, &PriceCheck::onOffers);
    connect(&m_rates, &RatesProvider::changed, this, &PriceCheck::updateListingRows);

    m_retryTimer.setInterval(1'000);
    connect(&m_retryTimer, &QTimer::timeout, this, [this] {
        if (--m_retryAfter <= 0)
            m_retryTimer.stop();
        Q_EMIT resultsChanged();
    });
    m_live.load();
}

void PriceCheck::prepare()
{
    if (m_sincePrepared.isValid() && m_sincePrepared.elapsed() < prepareInterval)
        return;
    m_sincePrepared.start();
    if (m_leagues.leagues().isEmpty())
        m_leagues.load();
    m_live.refresh();
}

void PriceCheck::reloadLeagues() { m_leagues.load(); }

Result<Item> PriceCheck::read(const QString &text) const
{
    if (!m_data)
        return Error{u"data.missing"_s, {}};
    const auto live = m_live.data(); // Kept alive while the parser uses it.
    return ItemParser(*m_data, live.get()).parse(text);
}

void PriceCheck::check(const QString &text)
{
    clearResults();
    m_item.reset();
    m_modifiers.reset();
    m_header = {};
    m_presets.clear();
    m_preset = 0;
    m_showHidden = false;
    m_options = {};
    m_options.status = m_settings.sellers();
    // Bulk offers know no instant buyout.
    m_bulkStatus = m_settings.sellers() == "any"_L1 ? u"any"_s : u"online"_s;
    m_problem.clear();

    if (const auto item = read(text)) {
        m_item = item.value();
        m_header = filteredits::header(*m_item);
        FilterOptions options;
        options.tolerance = m_settings.tolerance();
        m_presets = makePresets(*m_item, *m_data, options);
    } else {
        qCInfo(lcPrice) << "Item not read:" << item.error().code;
        m_problem = item.error().code;
    }
    m_initial = m_presets;
    updateFilterRows();
    Q_EMIT itemChanged();
    Q_EMIT filtersChanged();
    Q_EMIT resultsChanged();

    if (m_item)
        Q_EMIT itemRead(text);

    prepare();
    if (m_item && isReadyToSearch(*m_item))
        search();
}

void PriceCheck::abandon()
{
    if (isRunning())
        clearResults();
}

void PriceCheck::clearResults()
{
    // First, so that the answers to what is cleared are not shown.
    m_searched = false;
    m_outdated = false;
    m_bulkResults = false;
    m_total = 0;
    m_bulkCurrencies.clear();
    m_bulkCurrency.clear();
    m_listingRows.setRows({});
    m_offerRows.setRows({});
    m_listingSearch.clear();
    m_bulkSearch.clear();
    Q_EMIT resultsChanged();
}

// The filters

const Preset *PriceCheck::current() const
{
    return m_preset < m_presets.size() ? &m_presets.at(m_preset) : nullptr;
}

StatFilter *PriceCheck::stat(int index)
{
    if (!current() || index < 0 || index >= current()->stats.size())
        return nullptr;
    return &m_presets[m_preset].stats[index];
}

QStringList PriceCheck::unknownLines() const
{
    QStringList lines;
    if (m_item) {
        for (const Item::UnknownLine &line : m_item->unknownLines)
            lines << line.text;
    }
    return lines;
}

QStringList PriceCheck::presets() const
{
    QStringList keys;
    for (const Preset &preset : m_presets) {
        switch (preset.kind) {
        case Preset::Kind::Exact: keys << u"exact"_s; break;
        case Preset::Kind::Pseudo: keys << u"pseudo"_s; break;
        case Preset::Kind::BaseItem: keys << u"baseItem"_s; break;
        }
    }
    return keys;
}

void PriceCheck::setPreset(int preset)
{
    if (preset == m_preset || preset < 0 || preset >= m_presets.size())
        return;
    m_preset = preset;
    updateFilterRows();
    clearResults(); // They are about something else.
    Q_EMIT filtersChanged();
}

bool PriceCheck::isBulk() const
{
    return m_item && current() && tradeApi(*m_item, *current()) == TradeApi::Exchange;
}

int PriceCheck::hiddenFilters() const
{
    return current() ? int(std::ranges::count_if(current()->stats, [](const StatFilter &filter) {
        return filter.hidden != StatFilter::Hidden::No;
    })) : 0;
}

void PriceCheck::setShowHidden(bool show)
{
    if (m_showHidden == show)
        return;
    m_showHidden = show;
    updateFilterRows();
    Q_EMIT filtersChanged();
}

void PriceCheck::updateFilterRows()
{
    if (!m_item || !current()) {
        m_itemRows.setRows({});
        m_statRows.setRows({});
        m_lessUsefulRows.setRows({});
        return;
    }
    m_itemRows.setRows(filteredits::itemRows(*m_item, current()->item, m_initial.at(m_preset).item, isBulk()));
    using filteredits::Part;
    const QList<StatFilter> &stats = current()->stats;
    m_statRows.setRows(filteredits::statRows(*m_item, stats, Part::Useful));
    m_lessUsefulRows.setRows(
        filteredits::statRows(*m_item, stats, m_showHidden ? Part::LessUseful : Part::LessUsefulInUse));
}

void PriceCheck::onFiltersEdited()
{
    updateFilterRows();
    if (isRunning()) { // Its answer would be about the former filters.
        clearResults();
    } else {
        m_outdated = m_searched;
    }
    Q_EMIT filtersChanged();
    Q_EMIT resultsChanged();
}

void PriceCheck::setStatEnabled(int index, bool enabled)
{
    StatFilter *filter = stat(index);
    if (!filter || filter->enabled == enabled)
        return;
    filter->enabled = enabled;
    onFiltersEdited();
}

void PriceCheck::setStatMin(int index, const QVariant &value)
{
    StatFilter *filter = stat(index);
    if (!filter || !filter->roll)
        return;
    const auto min = value.isValid() ? std::optional(value.toDouble()) : std::nullopt;
    if (filter->roll->min == min)
        return;
    filter->roll->min = min;
    filter->enabled = filter->enabled || min;
    onFiltersEdited();
}

void PriceCheck::setStatMax(int index, const QVariant &value)
{
    StatFilter *filter = stat(index);
    if (!filter || !filter->roll)
        return;
    const auto max = value.isValid() ? std::optional(value.toDouble()) : std::nullopt;
    if (filter->roll->max == max)
        return;
    filter->roll->max = max;
    filter->enabled = filter->enabled || max;
    onFiltersEdited();
}

void PriceCheck::chooseVariant(int index, const QString &choice)
{
    StatFilter *filter = stat(index);
    if (!filter)
        return;
    filteredits::choose(*filter, *m_item, choice);
    onFiltersEdited();
}

int PriceCheck::freeModifiers() const
{
    if (!current())
        return 0;
    const auto added = std::ranges::count_if(current()->stats, &StatFilter::added);
    return std::max(0, ec::freeModifiers(*m_item) - int(added));
}

bool PriceCheck::isHypothetical() const
{
    return current() && std::ranges::any_of(current()->stats, [](const StatFilter &filter) {
        return filter.enabled && (filter.added || !filter.replaced.isEmpty());
    });
}

const ModifierSearch &PriceCheck::modifiers()
{
    if (!m_modifiers) {
        const auto live = m_live.data();
        m_modifiers.emplace(*m_item, *m_data, live.get());
    }
    return *m_modifiers;
}

QList<ModifierSuggestion> PriceCheck::findModifiers(const QString &text, int changing)
{
    constexpr int limit = 30;
    QList<ModifierSuggestion> out;
    if (!current())
        return out;
    const QList<StatFilter> &stats = current()->stats;
    for (const int id : modifiers().find(text, limit)) {
        const StatFilter filter = modifiers().filter(id, std::nullopt);
        ModifierSuggestion suggestion{id, filter.text, filteredits::tagKey(filter.tag)};
        for (qsizetype i = 0; i < stats.size(); ++i)
            suggestion.present |= i != changing && stats.at(i).tradeIds == filter.tradeIds;
        out << suggestion;
    }
    return out;
}

void PriceCheck::addModifier(int id, const QString &text)
{
    if (freeModifiers() == 0 || id < 0 || id >= modifiers().entries().size())
        return;
    QList<StatFilter> &stats = m_presets[m_preset].stats;
    for (StatFilter &filter : stats) {
        // The new modifier takes a slot that this one wants to be free.
        if (filter.property == StatFilter::Property::EmptyModifier)
            filter.enabled = false;
    }
    StatFilter filter = modifiers().filter(id, ModifierSearch::valueIn(text));
    filter.added = true;
    stats << filter;

    // With more modifiers than its rarity allows, the item would be a rare one.
    const auto room = freeAffixes(*m_item);
    const auto added = std::ranges::count_if(stats, &StatFilter::added);
    if (m_item->rarity != Rarity::Rare && added > (room ? room->prefixes + room->suffixes : 0)) {
        m_presets[m_preset].item.rarity = u"nonunique"_s;
        for (StatFilter &other : stats) {
            if (other.property == StatFilter::Property::MagicRarity)
                other.enabled = false;
        }
    }
    onFiltersEdited();
}

void PriceCheck::changeModifier(int index, int id, const QString &text)
{
    StatFilter *old = stat(index);
    if (!old || old->property != StatFilter::Property::None || id < 0 || id >= modifiers().entries().size())
        return;
    StatFilter filter = modifiers().filter(id, ModifierSearch::valueIn(text));
    filter.added = old->added;
    if (!old->added)
        filter.replaced = old->replaced.isEmpty() ? filteredits::title(*old) : old->replaced;
    *old = filter;
    onFiltersEdited();
}

void PriceCheck::resetModifier(int index)
{
    const StatFilter *filter = stat(index);
    if (!filter)
        return;
    // Added ones are at the end, so the others keep their index.
    if (filter->added) {
        Preset &preset = m_presets[m_preset];
        preset.stats.removeAt(index);
        if (std::ranges::none_of(preset.stats, &StatFilter::added))
            preset.item.rarity = m_initial.at(m_preset).item.rarity;
    } else if (!filter->replaced.isEmpty())
        m_presets[m_preset].stats[index] = m_initial.at(m_preset).stats.at(index);
    else
        return;
    onFiltersEdited();
}

void PriceCheck::toggleItemFilter(const QString &key)
{
    if (!current())
        return;
    filteredits::toggle(m_presets[m_preset].item, m_initial.at(m_preset).item, key);
    onFiltersEdited();
}

void PriceCheck::setItemFilter(const QString &key, double value)
{
    if (!current())
        return;
    filteredits::setValue(m_presets[m_preset].item, key, value);
    onFiltersEdited();
}

void PriceCheck::setStatus(const QString &status)
{
    if (status == this->status())
        return;
    (isBulk() ? m_bulkStatus : m_options.status) = status;
    onFiltersEdited();
}

void PriceCheck::setCurrency(const QString &currency)
{
    if (currency == m_options.currency)
        return;
    m_options.currency = currency;
    onFiltersEdited();
}

void PriceCheck::setListed(const QString &listed)
{
    if (listed == m_options.listed)
        return;
    m_options.listed = listed;
    onFiltersEdited();
}

// The league

QStringList PriceCheck::leagues() const
{
    QStringList ids;
    for (const League &league : m_leagues.leagues())
        ids << league.id;
    return ids;
}

QString PriceCheck::leagueError() const { return m_leagues.error() ? m_leagues.error()->code : QString(); }

void PriceCheck::onLeagues()
{
    const bool changed = m_league != m_settings.league();
    if (changed) {
        m_league = m_settings.league();
        clearResults();
    }
    Q_EMIT leaguesChanged();
    Q_EMIT resultsChanged();
    if (changed && m_item && isReadyToSearch(*m_item))
        search();
}

// The results

bool PriceCheck::canSearch() const
{
    return current() && !needsLeague() && m_retryAfter == 0 && !isRunning();
}

void PriceCheck::search()
{
    if (!canSearch())
        return;
    if (isBulk() != m_bulkResults)
        clearResults(); // Listings and offers do not stay for each other.
    m_league = m_settings.league();
    m_rates.request(m_league);
    m_searched = true;
    m_outdated = false;
    m_bulkResults = isBulk();
    if (m_bulkResults) {
        m_listingSearch.clear();
        BulkSearch::Request request{m_league, m_item->base->tradeTag, m_bulkStatus};
        const auto &stack = current()->item.stackSize;
        if (stack && stack->enabled)
            request.minimum = int(stack->value);
        m_bulkSearch.start(request);
    } else {
        m_bulkSearch.clear();
        m_listingSearch.start(m_league, makeSearchQuery(*current(), m_options, *m_data));
    }
}

const std::optional<Error> &PriceCheck::currentError() const
{
    return m_bulkResults ? m_bulkSearch.error() : m_listingSearch.error();
}

QString PriceCheck::error() const { return m_searched && currentError() ? currentError()->code : QString(); }
QString PriceCheck::errorDetail() const { return m_searched && currentError() ? currentError()->detail : QString(); }

void PriceCheck::startRetryCountdown()
{
    if (!currentError() || currentError()->retryAfter <= 0)
        return;
    m_retryAfter = currentError()->retryAfter;
    m_retryTimer.start();
}

void PriceCheck::onListings()
{
    if (!m_searched || m_bulkResults)
        return;
    m_total = m_listingSearch.result().total;
    updateListingRows();
    if (!m_listingSearch.isRunning())
        startRetryCountdown();
    Q_EMIT resultsChanged();
    if (!m_listingSearch.isRunning() && !m_listingSearch.error() && !isHypothetical())
        Q_EMIT priced();
}

void PriceCheck::updateListingRows()
{
    // While a search has nothing to show yet, the former results stay.
    if (m_bulkResults || !m_searched || (m_listingSearch.isRunning() && m_listingSearch.groups().isEmpty()))
        return;
    QList<ListingRow> rows;
    for (const ListingGroup &group : m_listingSearch.groups())
        rows << toRow(group, m_rates.rates());
    m_listingRows.setRows(rows);
}

std::optional<Money> PriceCheck::lowestPrice() const
{
    if (!m_searched)
        return std::nullopt;
    if (!m_bulkResults) {
        for (const ListingGroup &group : m_listingSearch.groups()) { // Sorted by the site.
            if (group.listing.price)
                return group.listing.price;
        }
        return std::nullopt;
    }
    for (const BulkSearch::Offers &offers : m_bulkSearch.offers()) {
        if (offers.currency == m_bulkCurrency && !offers.offers.isEmpty())
            return Money{offers.offers.first().unitPrice(), offers.currency};
    }
    return std::nullopt;
}

int PriceCheck::resultCount() const
{
    if (!m_bulkResults)
        return m_total;
    for (const BulkCurrency &entry : m_bulkCurrencies) {
        if (entry.currency == m_bulkCurrency)
            return entry.count;
    }
    return 0;
}

bool PriceCheck::isPriceFixed() const
{
    return m_searched && !m_bulkResults && looksPriceFixed(m_listingSearch.groups());
}

void PriceCheck::onOffers()
{
    if (!m_searched || !m_bulkResults)
        return;
    if (!m_bulkSearch.isRunning())
        startRetryCountdown();
    const QList<BulkSearch::Offers> &found = m_bulkSearch.offers();
    if (!m_bulkSearch.isRunning() || !found.isEmpty()) {
        m_bulkCurrencies.clear();
        for (const BulkSearch::Offers &offers : found)
            m_bulkCurrencies << BulkCurrency{offers.currency, offers.count, offers.complete};
        const bool known = std::ranges::find(found, m_bulkCurrency, &BulkSearch::Offers::currency) != found.end();
        if (!known) {
            // What most sellers ask for tells most about the price.
            const auto most = std::ranges::max_element(found, {}, &BulkSearch::Offers::count);
            m_bulkCurrency = most == found.end() ? QString() : most->currency;
        }
        updateOfferRows();
    }
    Q_EMIT resultsChanged();
    if (!m_bulkSearch.isRunning() && !m_bulkSearch.error())
        Q_EMIT priced();
}

void PriceCheck::updateOfferRows()
{
    QList<OfferRow> rows;
    for (const BulkSearch::Offers &offers : m_bulkSearch.offers()) {
        if (offers.currency != m_bulkCurrency)
            continue;
        for (const ExchangeOffer &offer : offers.offers)
            rows << toRow(offer);
    }
    m_offerRows.setRows(rows);
}

void PriceCheck::setBulkCurrency(const QString &currency)
{
    if (m_bulkCurrency == currency || !m_bulkResults)
        return;
    m_bulkCurrency = currency;
    updateOfferRows();
    Q_EMIT resultsChanged();
    if (!m_outdated && m_retryAfter == 0)
        m_bulkSearch.complete(currency);
}

QUrl PriceCheck::sitePage() const
{
    const QString league = m_settings.league();
    if (isBulk()) {
        const QString &tag = m_item->base->tradeTag;
        const QStringList have =
            m_bulkCurrency.isEmpty() ? BulkSearch::payWith(tag) : QStringList{m_bulkCurrency};
        return m_provider.exchangePage(league, makeExchangeQuery(tag, have, m_bulkStatus));
    }
    const QString &id = m_listingSearch.result().id;
    if (m_searched && !m_outdated && !m_bulkResults && !id.isEmpty())
        return m_provider.searchPage(league, id);
    return m_provider.searchPage(league, makeSearchQuery(*current(), m_options, *m_data));
}

void PriceCheck::openOnSite() const
{
    if (current() && !needsLeague())
        QDesktopServices::openUrl(sitePage());
}

} // namespace ec
