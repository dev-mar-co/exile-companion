pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// Two items of the history side by side. What is better is bold.
ColumnLayout {
    id: root

    readonly property ItemHistory history: App.history
    readonly property int valueWidth: Theme.px(130)

    component Head: ColumnLayout {
        id: head
        required property historyRow row
        Layout.preferredWidth: root.valueWidth
        Layout.maximumWidth: root.valueWidth
        Layout.alignment: Qt.AlignTop
        spacing: Theme.px(2)
        AppText {
            Layout.fillWidth: true
            text: head.row.name
            color: Theme.rarity[head.row.rarity] ?? Theme.text
            font.weight: Font.DemiBold
        }
        AppText {
            Layout.fillWidth: true
            visible: text
            text: head.row.base
            color: Theme.textSecondary
            font.pixelSize: Theme.fontSmall
        }
        AppText {
            Layout.fillWidth: true
            text: head.row.amount ? qsTr("from %1 %2").arg(head.row.amount).arg(head.row.currency) : qsTr("no price")
            color: Theme.textSecondary
            font.pixelSize: Theme.fontSmall
        }
        AppText {
            // Prices of different leagues cannot be compared.
            Layout.fillWidth: true
            visible: root.history.left.league !== root.history.right.league
            text: head.row.league
            color: Theme.warning
            font.pixelSize: Theme.fontSmall
        }
    }
    component Value: AppText {
        property bool better
        Layout.preferredWidth: root.valueWidth
        text: ""
        color: better ? Theme.good : Theme.text
        font.weight: better ? Font.Bold : Font.Normal
    }

    spacing: Theme.l

    AppButton {
        text: qsTr("Back to the history")
        onClicked: root.history.closeComparison()
    }
    Card {
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.m
            Item { Layout.fillWidth: true }
            Head { row: root.history.left }
            Head { row: root.history.right }
        }
        Repeater {
            model: root.history.comparison
            RowLayout {
                id: line
                required property compareRow row
                Layout.fillWidth: true
                spacing: Theme.m
                AppText {
                    Layout.fillWidth: true
                    text: line.row.text
                    color: Theme.textSecondary
                }
                Value {
                    text: line.row.left || "–"
                    better: line.row.better < 0
                }
                Value {
                    text: line.row.right || "–"
                    better: line.row.better > 0
                }
            }
        }
        AppText {
            Layout.fillWidth: true
            text: qsTr("Defences and damage are at 20% quality, if the item can still be changed. Equal modifiers are added up.")
            color: Theme.textSecondary
            font.pixelSize: Theme.fontSmall
        }
    }
}
