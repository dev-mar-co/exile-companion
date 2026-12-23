import QtQuick
import QtQuick.Layouts

PageView {
    title: qsTr("About")

    Card {
        RowLayout {
            spacing: Theme.l
            Image {
                source: "qrc:/icons/exile-companion.svg"
                sourceSize: Qt.size(Theme.px(56), Theme.px(56))
            }
            ColumnLayout {
                spacing: Theme.px(2)
                AppText {
                    text: "Exile Companion"
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                }
                AppText {
                    text: qsTr("Version %1").arg(App.version)
                    color: Theme.textSecondary
                }
            }
        }
        AppText {
            // Wording required by the developer policy of Grinding Gear Games.
            Layout.fillWidth: true
            text: "This product isn't affiliated with or endorsed by Grinding Gear Games in any way."
        }
    }

    Card {
        title: qsTr("Privacy")
        AppText {
            Layout.fillWidth: true
            text: qsTr("When you press a shortcut, the application asks the game to copy the item under the cursor and reads the clipboard. It does not read the memory of the game, and clipboard contents are never written to the log.")
        }
        AppText {
            Layout.fillWidth: true
            text: qsTr("Prices come from the trade site of the game and exchange rates from poe.ninja. They receive the filters of your search and your league, but no login and nothing about you beyond what any website sees, such as your IP address.")
        }
        AppText {
            Layout.fillWidth: true
            text: qsTr("The history of checked items stays on this computer. You can turn it off in Settings and clear it at any time.")
        }
    }

    Card {
        title: qsTr("Diagnostics")
        SettingRow {
            title: qsTr("Window system")
            AppText { text: App.overlay.backend; color: Theme.textSecondary; wrapMode: Text.NoWrap }
        }
        SettingRow {
            title: qsTr("Log")
            description: App.logFile
            AppButton {
                text: qsTr("Open folder")
                onClicked: App.openLogFolder()
            }
        }
    }
}
