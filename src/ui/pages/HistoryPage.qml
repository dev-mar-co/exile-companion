pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

PageView {
    id: root

    readonly property ItemHistory history: App.history
    property bool unreadable: false
    property bool confirming: false

    Timer {
        running: root.confirming
        interval: 4000
        onTriggered: root.confirming = false
    }
    Connections {
        target: root.history
        function onComparisonChanged() { root.contentY = 0; }
    }

    title: history.comparing ? qsTr("Comparison") : qsTr("History")

    CompareView {
        Layout.fillWidth: true
        visible: root.history.comparing
    }
    ColumnLayout {
        Layout.fillWidth: true
        visible: !root.history.comparing
        spacing: Theme.m

        RowLayout {
            Layout.fillWidth: true
            visible: root.history.count > 0
            spacing: Theme.s
            AppTextField {
                Layout.fillWidth: true
                placeholderText: qsTr("Find by name or base")
                text: root.history.filter
                Accessible.name: placeholderText
                onTextEdited: root.history.filter = text
            }
            AppButton {
                text: qsTr("Compare")
                prominent: enabled
                enabled: root.history.selected === 2
                onClicked: root.unreadable = !root.history.compare()
            }
            AppButton {
                // A second click confirms, as there is no way back.
                text: root.confirming ? qsTr("Really clear it?") : qsTr("Clear")
                onClicked: {
                    if (root.confirming)
                        root.history.clear();
                    root.confirming = !root.confirming;
                }
            }
        }
        AppText {
            Layout.fillWidth: true
            visible: root.history.count > 1 && root.history.selected < 2
            text: qsTr("Select two items to compare them.")
            color: Theme.textSecondary
            font.pixelSize: Theme.fontSmall
        }
        Notice {
            Layout.fillWidth: true
            visible: root.unreadable
            text: qsTr("One of these items can no longer be read with the current item data.")
        }
        AppText {
            Layout.fillWidth: true
            visible: root.history.count === 0
            text: App.settings.keepHistory ? qsTr("The items you check will appear here.")
                                           : qsTr("The history is turned off in Settings.")
            color: Theme.textSecondary
        }
        AppText {
            Layout.fillWidth: true
            visible: root.history.count > 0 && items.count === 0
            text: qsTr("Nothing matches.")
            color: Theme.textSecondary
        }
        Repeater {
            id: items
            model: root.history.rows
            HistoryItem { Layout.fillWidth: true }
        }
    }
}
