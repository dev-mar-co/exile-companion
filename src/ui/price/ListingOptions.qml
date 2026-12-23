import QtQuick
import QtQuick.Layouts

// Which listings to look at. Closed, it names the current choice.
ColumnLayout {
    id: root

    property bool open: false
    readonly property PriceCheck check: App.priceCheck

    function choices(keys: var, words: var): var {
        return keys.map(key => ({ value: key, label: words(key) }));
    }

    spacing: Theme.m

    Chip {
        text: [App.settings.league, Words.status(root.check.status),
            root.check.bulk ? "" : Words.currency(root.check.currency),
            root.check.bulk || !root.check.listed ? "" : Words.listed(root.check.listed)]
            .filter(text => text).join(" · ")
        checked: root.open
        onClicked: root.open = !root.open
        Accessible.description: qsTr("Which listings to look at")
    }
    LeagueChoice {
        Layout.fillWidth: true
        visible: root.open
        title: qsTr("League")
    }
    ChoiceFlow {
        Layout.fillWidth: true
        visible: root.open
        title: qsTr("Sellers")
        value: root.check.status
        options: root.choices(root.check.bulk ? ["online", "any"] : ["securable", "available", "online", "any"],
                              Words.status)
        onChosen: value => root.check.status = value
    }
    ChoiceFlow {
        Layout.fillWidth: true
        visible: root.open && !root.check.bulk
        title: qsTr("Priced in")
        value: root.check.currency
        options: root.choices(["", "exalted_divine", "exalted", "divine", "chaos"], Words.currency)
        onChosen: value => root.check.currency = value
    }
    ChoiceFlow {
        Layout.fillWidth: true
        visible: root.open && !root.check.bulk
        title: qsTr("Listed within")
        value: root.check.listed
        options: root.choices(["", "1day", "3days", "1week", "2weeks", "1month", "2months"], Words.listed)
        onChosen: value => root.check.listed = value
    }
}
