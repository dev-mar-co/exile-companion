import QtQuick
import QtQuick.Layouts

PageView {
    id: root

    readonly property OverlayController overlay: App.overlay

    title: qsTr("Overview")

    Card {
        title: qsTr("Game")

        RowLayout {
            spacing: Theme.m
            StatusDot {
                color: !root.overlay.supported ? Theme.danger
                     : root.overlay.gameFound ? Theme.good : Theme.warning
            }
            AppText {
                Layout.fillWidth: true
                text: !root.overlay.supported
                        ? qsTr("The overlay does not work on this system yet.")
                    : root.overlay.gameFound
                        ? qsTr("Path of Exile 2 found (%1 × %2).").arg(root.overlay.gameSize.width).arg(root.overlay.gameSize.height)
                        : qsTr("Waiting for Path of Exile 2. Open the game and switch to it once.")
            }
        }
        RowLayout {
            visible: root.overlay.hotkeyConflicts.length > 0
            spacing: Theme.m
            StatusDot { color: Theme.danger }
            AppText {
                Layout.fillWidth: true
                text: qsTr("Another program owns one of the shortcuts. Choose a different one in Settings.")
            }
        }
    }

    Card {
        title: qsTr("How to check an item")

        SettingRow {
            title: qsTr("Quick check")
            description: qsTr("Point at an item and press. Keep the modifier held, or move into the panel, to keep it open.")
            AppText { text: App.settings.quickCheckHotkey; font.weight: Font.DemiBold; wrapMode: Text.NoWrap }
        }
        SettingRow {
            title: qsTr("Pinned check")
            description: qsTr("The panel stays until you press Esc or click outside of it.")
            AppText { text: App.settings.pinnedCheckHotkey; font.weight: Font.DemiBold; wrapMode: Text.NoWrap }
        }
    }

    Card {
        title: qsTr("Prices")

        LeagueChoice {
            Layout.fillWidth: true
            title: App.priceCheck.needsLeague ? qsTr("Choose your league. Without it, nothing is searched.")
                                              : qsTr("League")
        }
        AppText {
            Layout.fillWidth: true
            visible: root.overlay.lastResult === "noItem"
            color: Theme.textSecondary
            text: qsTr("Last check: the game copied no item.")
        }
    }
}
