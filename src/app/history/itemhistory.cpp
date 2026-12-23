#include "app/history/itemhistory.h"

#include "app/price/filteredits.h"
#include "core/pricing/comparison.h"

using namespace Qt::StringLiterals;
using ec::filteredits::numberText;

namespace ec {
namespace {

QString valueText(bool present, const std::optional<double> &value)
{
    if (!present)
        return {};
    return value ? numberText(*value) : u"✓"_s;
}

} // namespace

ItemHistory::ItemHistory(HistoryStore &store, PriceCheck &check, Settings &settings, QObject *parent)
    : QObject(parent), m_store(store), m_check(check), m_settings(settings)
{
    connect(&m_store, &HistoryStore::changed, this, &ItemHistory::update);
    connect(&m_check, &PriceCheck::itemRead, this, &ItemHistory::onItemRead);
    connect(&m_check, &PriceCheck::priced, this, &ItemHistory::onPriced);
    update();
}

void ItemHistory::onItemRead(const QString &text)
{
    m_current.clear();
    if (!m_settings.keepHistory())
        return;
    const ItemHeader header = m_check.item();
    HistoryEntry entry;
    entry.time = QDateTime::currentDateTime();
    entry.text = text;
    entry.name = header.name;
    entry.base = header.base;
    entry.rarity = header.rarity;
    entry.league = m_settings.league();
    m_current = m_store.record(entry);
}

void ItemHistory::onPriced()
{
    const HistoryEntry *entry = m_store.find(m_current);
    if (!entry)
        return;
    if (entry->league != m_settings.league()) {
        // The league was chosen after the item was read.
        HistoryEntry other = *entry;
        other.league = m_settings.league();
        other.price.reset();
        other.total = -1;
        if (entry->total < 0)
            m_store.remove(m_current);
        m_current = m_store.record(other);
    }
    m_store.setResult(m_current, m_check.lowestPrice(), m_check.resultCount());
}

HistoryRow ItemHistory::toRow(const HistoryEntry &entry) const
{
    HistoryRow row;
    row.id = entry.id;
    row.time = entry.time;
    row.text = entry.text;
    row.name = entry.name;
    row.base = entry.base;
    row.rarity = entry.rarity;
    row.league = entry.league;
    row.total = entry.total;
    if (entry.price) {
        row.amount = numberText(entry.price->amount, 4);
        row.currency = entry.price->currency;
    }
    row.selected = m_selected.contains(entry.id);
    return row;
}

void ItemHistory::update()
{
    m_selected.removeIf([this](const QString &id) { return !m_store.find(id); });
    QList<HistoryRow> rows;
    for (const HistoryEntry &entry : m_store.entries()) {
        const bool matches = m_filter.isEmpty() || entry.name.contains(m_filter, Qt::CaseInsensitive)
            || entry.base.contains(m_filter, Qt::CaseInsensitive);
        if (matches)
            rows << toRow(entry);
    }
    m_rows.setRows(rows);
    Q_EMIT changed();
}

void ItemHistory::setFilter(const QString &filter)
{
    if (m_filter == filter.trimmed())
        return;
    m_filter = filter.trimmed();
    update();
}

void ItemHistory::toggleSelected(const QString &id)
{
    if (!m_selected.removeOne(id) && m_store.find(id)) {
        if (m_selected.size() == 2)
            m_selected.removeFirst();
        m_selected << id;
    }
    update();
}

void ItemHistory::remove(const QString &id) { m_store.remove(id); }

void ItemHistory::clear()
{
    closeComparison();
    m_store.clear();
}

bool ItemHistory::compare()
{
    if (m_selected.size() != 2)
        return false;
    const HistoryEntry *left = m_store.find(m_selected.at(0));
    const HistoryEntry *right = m_store.find(m_selected.at(1));
    const auto leftItem = m_check.read(left->text);
    const auto rightItem = m_check.read(right->text);
    if (!leftItem || !rightItem)
        return false;

    QList<CompareRow> rows;
    for (const ComparisonRow &row : compareItems(leftItem.value(), rightItem.value(), *m_check.data())) {
        const int better = row.better == ComparisonRow::Better::Left ? -1
            : row.better == ComparisonRow::Better::Right              ? 1
                                                                      : 0;
        rows << CompareRow{row.text, valueText(row.inLeft, row.left), valueText(row.inRight, row.right), better};
    }
    m_comparison.setRows(rows);
    m_left = toRow(*left);
    m_right = toRow(*right);
    m_comparing = true;
    Q_EMIT comparisonChanged();
    return true;
}

void ItemHistory::closeComparison()
{
    if (!m_comparing)
        return;
    m_comparing = false;
    m_comparison.setRows({});
    Q_EMIT comparisonChanged();
}

} // namespace ec
