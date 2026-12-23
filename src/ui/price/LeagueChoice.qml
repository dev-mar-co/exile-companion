import QtQuick
import QtQuick.Layouts

// The leagues to choose from, or why there are none.
ColumnLayout {
    id: root

    property string title
    readonly property PriceCheck check: App.priceCheck

    spacing: Theme.s

    ChoiceFlow {
        Layout.fillWidth: true
        visible: root.check.leagues.length > 0
        title: root.title
        value: App.settings.league
        // The site does not list a private league.
        options: [...root.check.leagues, ...(App.settings.isPrivateLeague(App.settings.league) ? [App.settings.league] : [])]
            .map(id => ({ value: id, label: id }))
        onChosen: value => App.settings.league = value
    }
    AppText {
        Layout.fillWidth: true
        visible: root.check.leagues.length === 0
        text: root.check.leaguesLoading ? qsTr("Loading the leagues…")
            : root.check.leagueError ? Words.error(root.check.leagueError)
            : qsTr("The leagues are not loaded.")
        color: Theme.textSecondary
    }
    AppButton {
        visible: root.check.leagues.length === 0 && !root.check.leaguesLoading
        text: qsTr("Try again")
        onClicked: root.check.reloadLeagues()
    }
}
