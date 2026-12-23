pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

PageView {
    id: root

    readonly property Settings settings: App.settings

    function conflict(id: string): string {
        return App.overlay.hotkeyConflicts.includes(id)
            ? qsTr("Another program already uses this shortcut. Choose a different one.") : "";
    }

    title: qsTr("Settings")

    Card {
        title: qsTr("Price check")

        LeagueChoice {
            Layout.fillWidth: true
            title: qsTr("League")
        }
        SettingRow {
            title: qsTr("Private league")
            description: privateLeague.problem
                || qsTr("The trade site does not list it. Write its full name, with the number at the end.")
            AppTextField {
                id: privateLeague
                property string problem
                implicitWidth: Theme.px(210)
                placeholderText: "My League (PL12345)"
                text: root.settings.isPrivateLeague(root.settings.league) ? root.settings.league : ""
                Accessible.name: qsTr("Private league")
                onEditingFinished: problem = text === "" || root.settings.setPrivateLeague(text) ? ""
                    : qsTr("The name has to end with its number, such as (PL12345).")
            }
        }
        SettingRow {
            title: qsTr("Tolerance")
            description: qsTr("How much worse than yours an item may be, when a check starts.")
            SegmentedControl {
                value: root.settings.tolerance
                options: [0, 5, 10, 15, 20].map(value => ({ value: value, label: value + "%" }))
                onChosen: value => root.settings.tolerance = value
            }
        }
        ChoiceFlow {
            Layout.fillWidth: true
            title: qsTr("Sellers")
            value: root.settings.sellers
            options: ["securable", "available", "online", "any"].map(key => ({ value: key, label: Words.status(key) }))
            onChosen: value => root.settings.sellers = value
        }
        SettingRow {
            title: qsTr("Keep a history")
            description: qsTr("The last 200 items, on this computer only.")
            AppSwitch {
                checked: root.settings.keepHistory
                onToggled: root.settings.keepHistory = checked
            }
        }
    }

    Card {
        title: qsTr("Appearance")

        SettingRow {
            title: qsTr("Theme")
            SegmentedControl {
                value: root.settings.theme
                options: [
                    { value: "auto", label: qsTr("Automatic") },
                    { value: "light", label: qsTr("Light") },
                    { value: "dark", label: qsTr("Dark") }
                ]
                onChosen: value => root.settings.theme = value
            }
        }
        SettingRow {
            title: qsTr("Accent colour")
            Row {
                spacing: Theme.s
                Repeater {
                    model: Theme.accentChoices
                    Rectangle {
                        id: swatch
                        required property string modelData
                        readonly property bool current: Qt.colorEqual(modelData, root.settings.accent)
                        width: Theme.px(22)
                        height: width
                        radius: width / 2
                        color: modelData
                        border.width: current ? Theme.px(3) : 0
                        border.color: Theme.text
                        activeFocusOnTab: true
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: modelData
                        Accessible.checked: current
                        scale: activeFocus ? 1.15 : 1
                        Keys.onSpacePressed: root.settings.accent = modelData
                        TapHandler { onTapped: root.settings.accent = swatch.modelData }
                    }
                }
            }
        }
        SettingRow {
            title: qsTr("Interface size")
            SegmentedControl {
                value: root.settings.uiScale
                options: [
                    { value: 0.9, label: "90%" },
                    { value: 1, label: "100%" },
                    { value: 1.15, label: "115%" },
                    { value: 1.3, label: "130%" }
                ]
                onChosen: value => root.settings.uiScale = value
            }
        }
        SettingRow {
            title: qsTr("Reduce motion")
            AppSwitch {
                checked: root.settings.reduceMotion
                onToggled: root.settings.reduceMotion = checked
            }
        }
        SettingRow {
            title: qsTr("Language")
            SegmentedControl {
                value: root.settings.language
                options: [
                    { value: "auto", label: qsTr("Automatic") },
                    { value: "en", label: "English" },
                    { value: "pt_BR", label: "Português" }
                ]
                onChosen: value => root.settings.language = value
            }
        }
    }

    Card {
        title: qsTr("Shortcuts")

        SettingRow {
            title: qsTr("Quick check")
            description: quickField.problem || root.conflict("quickCheck")
            HotkeyField {
                id: quickField
                target: "quickCheck"
                combo: root.settings.quickCheckHotkey
            }
        }
        SettingRow {
            title: qsTr("Pinned check")
            description: pinnedField.problem || root.conflict("pinnedCheck")
            HotkeyField {
                id: pinnedField
                target: "pinnedCheck"
                combo: root.settings.pinnedCheckHotkey
            }
        }
        AppButton {
            text: qsTr("Restore default shortcuts")
            onClicked: root.settings.resetHotkeys()
        }
    }

    Card {
        title: qsTr("Clipboard")

        SettingRow {
            title: qsTr("Restore the clipboard after a check")
            description: qsTr("Puts back the text you had copied before.")
            AppSwitch {
                checked: root.settings.restoreClipboard
                onToggled: root.settings.restoreClipboard = checked
            }
        }
    }
}
