#include "services/trade/leaguelist.h"

#include <algorithm>

namespace ec {

LeagueList::LeagueList(ItemSearchProvider &provider, Settings &settings, QObject *parent)
    : QObject(parent), m_provider(provider), m_settings(settings)
{
    connect(&settings, &Settings::changed, this, &LeagueList::changed);
}

void LeagueList::load()
{
    if (m_loading)
        return;
    m_loading = true;
    Q_EMIT changed();
    m_provider.leagues(this, [this](const Result<QList<League>> &result) {
        m_loading = false;
        // An old list is better than none.
        if (result) {
            m_leagues = result.value();
            m_error.reset();
        } else {
            m_error = result.error();
        }
        Q_EMIT changed();
    });
}

bool LeagueList::needsChoice() const
{
    const QString league = m_settings.league();
    if (league.isEmpty())
        return true;
    return !m_leagues.isEmpty() && !Settings::isPrivateLeague(league)
        && std::ranges::find(m_leagues, league, &League::id) == m_leagues.end();
}

} // namespace ec
