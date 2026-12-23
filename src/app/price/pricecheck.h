#pragma once

#include "app/price/rowmodel.h"
#include "app/price/pricerows.h"
#include "core/pricing/modifiersearch.h"
#include "core/pricing/presets.h"
#include "core/pricing/tradequery.h"
#include "services/config/settings.h"
#include "services/rates/ratesprovider.h"
#include "services/trade/bulksearch.h"
#include "services/trade/leaguelist.h"
#include "services/trade/listingsearch.h"
#include "services/trade/livedatastore.h"

#include <QElapsedTimer>
#include <QTimer>

namespace ec {

/// One price check: the item, the filters the user can change, and what the
/// trade site answers. Knows nothing about the panel it is shown in.
class PriceCheck : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App")

    // The item
    Q_PROPERTY(ec::ItemHeader item READ item NOTIFY itemChanged)
    /// Why there is nothing to search for: `item.notAnItem`, `item.unknown` or
    /// `data.missing`. Empty if all is well.
    Q_PROPERTY(QString problem READ problem NOTIFY itemChanged)
    Q_PROPERTY(bool baseKnown READ isBaseKnown NOTIFY itemChanged)
    Q_PROPERTY(QStringList unknownLines READ unknownLines NOTIFY itemChanged)

    // The filters
    Q_PROPERTY(QStringList presets READ presets NOTIFY itemChanged)
    Q_PROPERTY(int preset READ preset WRITE setPreset NOTIFY filtersChanged)
    Q_PROPERTY(QAbstractItemModel *itemFilters READ itemFilters CONSTANT)
    Q_PROPERTY(QAbstractItemModel *statFilters READ statFilters CONSTANT)
    /// Those that are rarely of use: all with `showHidden`, else those in use.
    Q_PROPERTY(QAbstractItemModel *lessUsefulFilters READ lessUsefulFilters CONSTANT)
    /// How many modifiers the user can still add to the item.
    Q_PROPERTY(int freeModifiers READ freeModifiers NOTIFY filtersChanged)
    Q_PROPERTY(int hiddenFilters READ hiddenFilters NOTIFY filtersChanged)
    Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY filtersChanged)
    /// The next search asks for bulk offers rather than for listings.
    Q_PROPERTY(bool bulk READ isBulk NOTIFY filtersChanged)
    Q_PROPERTY(QString status READ status WRITE setStatus NOTIFY filtersChanged)
    Q_PROPERTY(QString currency READ currency WRITE setCurrency NOTIFY filtersChanged)
    Q_PROPERTY(QString listed READ listed WRITE setListed NOTIFY filtersChanged)

    // The league
    Q_PROPERTY(QStringList leagues READ leagues NOTIFY leaguesChanged)
    Q_PROPERTY(bool needsLeague READ needsLeague NOTIFY leaguesChanged)
    Q_PROPERTY(bool leaguesLoading READ leaguesLoading NOTIFY leaguesChanged)
    Q_PROPERTY(QString leagueError READ leagueError NOTIFY leaguesChanged)

    // The results
    Q_PROPERTY(bool canSearch READ canSearch NOTIFY resultsChanged)
    Q_PROPERTY(bool running READ isRunning NOTIFY resultsChanged)
    Q_PROPERTY(bool searched READ isSearched NOTIFY resultsChanged)
    /// The filters changed after the search.
    Q_PROPERTY(bool outdated READ isOutdated NOTIFY resultsChanged)
    Q_PROPERTY(QString error READ error NOTIFY resultsChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY resultsChanged)
    Q_PROPERTY(int retryAfter READ retryAfter NOTIFY resultsChanged)
    Q_PROPERTY(bool bulkResults READ hasBulkResults NOTIFY resultsChanged)
    Q_PROPERTY(int total READ total NOTIFY resultsChanged)
    Q_PROPERTY(QAbstractItemModel *listings READ listings CONSTANT)
    Q_PROPERTY(bool priceFixed READ isPriceFixed NOTIFY resultsChanged)
    Q_PROPERTY(QAbstractItemModel *offers READ offers CONSTANT)
    Q_PROPERTY(QList<ec::BulkCurrency> bulkCurrencies READ bulkCurrencies NOTIFY resultsChanged)
    Q_PROPERTY(QString bulkCurrency READ bulkCurrency WRITE setBulkCurrency NOTIFY resultsChanged)

public:
    /// `data` may be null, if the data pack could not be loaded.
    PriceCheck(std::shared_ptr<const GameData> data, ItemSearchProvider &provider, RatesProvider &rates,
               Settings &settings, const QString &liveDataDirectory, QObject *parent = nullptr);

    /// Loads what any check needs: the leagues and the lists of the trade site.
    void prepare();
    /// Reads an item, and searches at once if the filters need no review.
    void check(const QString &text);
    /// Nobody looks any more, so nothing more is requested.
    void abandon();

    /// Parses a text without making it the item of the check.
    [[nodiscard]] Result<Item> read(const QString &text) const;
    [[nodiscard]] const GameData *data() const { return m_data.get(); }
    /// The lowest price of the results, for one piece if they are bulk offers.
    [[nodiscard]] std::optional<Money> lowestPrice() const;
    /// Listings found, or bulk offers in the currency of `lowestPrice`.
    [[nodiscard]] int resultCount() const;

    Q_INVOKABLE void search();
    Q_INVOKABLE void openOnSite() const;
    Q_INVOKABLE void reloadLeagues();

    Q_INVOKABLE void setStatEnabled(int index, bool enabled);
    /// An undefined value removes the limit.
    Q_INVOKABLE void setStatMin(int index, const QVariant &value);
    Q_INVOKABLE void setStatMax(int index, const QVariant &value);
    Q_INVOKABLE void chooseVariant(int index, const QString &choice);

    /// Modifiers for what the user wrote. `changing` is the index of the filter
    /// that is to be changed, or -1.
    [[nodiscard]] Q_INVOKABLE QList<ec::ModifierSuggestion> findModifiers(const QString &text, int changing);
    /// `id` is that of a suggestion. A number in `text` becomes the limit.
    Q_INVOKABLE void addModifier(int id, const QString &text);
    Q_INVOKABLE void changeModifier(int index, int id, const QString &text);
    /// Removes a modifier that was added, or brings back what was changed.
    Q_INVOKABLE void resetModifier(int index);

    Q_INVOKABLE void toggleItemFilter(const QString &key);
    Q_INVOKABLE void setItemFilter(const QString &key, double value);

    [[nodiscard]] ItemHeader item() const { return m_header; }
    [[nodiscard]] QString problem() const { return m_problem; }
    [[nodiscard]] bool isBaseKnown() const { return !m_item || m_item->baseKnown; }
    [[nodiscard]] QStringList unknownLines() const;
    [[nodiscard]] QStringList presets() const;
    [[nodiscard]] int preset() const { return m_preset; }
    void setPreset(int preset);
    [[nodiscard]] QAbstractItemModel *itemFilters() { return &m_itemRows; }
    [[nodiscard]] QAbstractItemModel *statFilters() { return &m_statRows; }
    [[nodiscard]] QAbstractItemModel *lessUsefulFilters() { return &m_lessUsefulRows; }
    [[nodiscard]] int freeModifiers() const;
    [[nodiscard]] int hiddenFilters() const;
    [[nodiscard]] bool showHidden() const { return m_showHidden; }
    void setShowHidden(bool show);
    [[nodiscard]] bool isBulk() const;
    [[nodiscard]] QString status() const { return isBulk() ? m_bulkStatus : m_options.status; }
    void setStatus(const QString &status);
    [[nodiscard]] QString currency() const { return m_options.currency; }
    void setCurrency(const QString &currency);
    [[nodiscard]] QString listed() const { return m_options.listed; }
    void setListed(const QString &listed);

    [[nodiscard]] QStringList leagues() const;
    [[nodiscard]] bool needsLeague() const { return m_leagues.needsChoice(); }
    [[nodiscard]] bool leaguesLoading() const { return m_leagues.isLoading(); }
    [[nodiscard]] QString leagueError() const;

    [[nodiscard]] bool canSearch() const;
    [[nodiscard]] bool isRunning() const { return m_listingSearch.isRunning() || m_bulkSearch.isRunning(); }
    [[nodiscard]] bool isSearched() const { return m_searched; }
    [[nodiscard]] bool isOutdated() const { return m_outdated; }
    [[nodiscard]] QString error() const;
    [[nodiscard]] QString errorDetail() const;
    [[nodiscard]] int retryAfter() const { return m_retryAfter; }
    [[nodiscard]] bool hasBulkResults() const { return m_bulkResults; }
    [[nodiscard]] int total() const { return m_total; }
    [[nodiscard]] QAbstractItemModel *listings() { return &m_listingRows; }
    [[nodiscard]] bool isPriceFixed() const;
    [[nodiscard]] QAbstractItemModel *offers() { return &m_offerRows; }
    [[nodiscard]] QList<BulkCurrency> bulkCurrencies() const { return m_bulkCurrencies; }
    [[nodiscard]] QString bulkCurrency() const { return m_bulkCurrency; }
    void setBulkCurrency(const QString &currency);

Q_SIGNALS:
    void itemChanged();
    void filtersChanged();
    void leaguesChanged();
    void resultsChanged();
    void itemRead(const QString &text);
    /// A search for the item as it is ended without an error.
    void priced();

private:
    [[nodiscard]] const Preset *current() const;
    [[nodiscard]] StatFilter *stat(int index);
    /// The search includes modifiers that the item does not have.
    [[nodiscard]] bool isHypothetical() const;
    [[nodiscard]] const ModifierSearch &modifiers();
    void onFiltersEdited();
    void updateFilterRows();
    void clearResults();
    void onListings();
    void onOffers();
    void updateListingRows();
    void updateOfferRows();
    void onLeagues();
    void startRetryCountdown();
    [[nodiscard]] const std::optional<Error> &currentError() const;
    [[nodiscard]] QUrl sitePage() const;

    std::shared_ptr<const GameData> m_data;
    ItemSearchProvider &m_provider;
    RatesProvider &m_rates;
    Settings &m_settings;
    LeagueList m_leagues;
    LiveDataStore m_live;
    QElapsedTimer m_sincePrepared;
    /// The league of the results, to notice when another one is chosen.
    QString m_league;

    std::optional<Item> m_item;
    ItemHeader m_header;
    QString m_problem;

    QList<Preset> m_presets;
    /// As they were made, before any change.
    QList<Preset> m_initial;
    int m_preset = 0;
    bool m_showHidden = false;
    ListingOptions m_options;
    QString m_bulkStatus;
    RowModel<ItemFilterRow> m_itemRows;
    RowModel<StatRow> m_statRows;
    RowModel<StatRow> m_lessUsefulRows;
    /// For the current item, made when first needed.
    std::optional<ModifierSearch> m_modifiers;

    ListingSearch m_listingSearch;
    BulkSearch m_bulkSearch;
    bool m_searched = false;
    bool m_outdated = false;
    bool m_bulkResults = false;
    int m_total = 0;
    int m_retryAfter = 0;
    QTimer m_retryTimer;
    QList<BulkCurrency> m_bulkCurrencies;
    QString m_bulkCurrency;
    RowModel<ListingRow> m_listingRows;
    RowModel<OfferRow> m_offerRows;
};

} // namespace ec
