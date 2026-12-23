#pragma once

#include "services/config/settings.h"
#include "services/trade/itemsearchprovider.h"

namespace ec {

/// The leagues to choose from. Prices differ so much between them that a league
/// is never chosen without the user: if the saved one has ended, `needsChoice`
/// tells so and no search should be made.
class LeagueList : public QObject {
    Q_OBJECT
public:
    LeagueList(ItemSearchProvider &provider, Settings &settings, QObject *parent = nullptr);

    void load();

    [[nodiscard]] bool isLoading() const { return m_loading; }
    [[nodiscard]] const QList<League> &leagues() const { return m_leagues; }
    [[nodiscard]] const std::optional<Error> &error() const { return m_error; }
    /// Until the list is loaded, the saved league is trusted.
    [[nodiscard]] bool needsChoice() const;

Q_SIGNALS:
    void changed();

private:
    ItemSearchProvider &m_provider;
    Settings &m_settings;
    bool m_loading = false;
    QList<League> m_leagues;
    std::optional<Error> m_error;
};

} // namespace ec
