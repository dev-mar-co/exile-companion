pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Finds a modifier by some of its words. Its height never changes, so that
// nothing moves under the pointer while writing.
Rectangle {
    id: root

    required property string title
    // Index of the filter to change, or -1.
    required property int changing
    signal chosen(id: int, text: string)
    signal cancelled

    readonly property var found: App.priceCheck.findModifiers(field.text, changing)

    function choose(suggestion: var) {
        if (suggestion && !suggestion.present)
            chosen(suggestion.id, field.text);
    }

    implicitHeight: column.implicitHeight + 2 * Theme.s
    radius: Theme.radiusM
    color: Theme.card
    border.color: Theme.accent

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.s }
        spacing: Theme.s

        RowLayout {
            spacing: Theme.s
            AppText {
                Layout.fillWidth: true
                Layout.leftMargin: Theme.xs
                text: root.title
                font.weight: Font.Medium
                elide: Text.ElideRight
                wrapMode: Text.NoWrap
            }
            AppButton {
                implicitHeight: Theme.px(24)
                iconName: "close"
                subtle: true
                Accessible.name: qsTr("Cancel")
                onClicked: root.cancelled()
            }
        }
        AppTextField {
            id: field
            Layout.fillWidth: true
            placeholderText: qsTr("In English, such as: 35 cold resistance")
            Accessible.name: root.title
            Component.onCompleted: forceActiveFocus()
            onTextChanged: list.currentIndex = 0
            onAccepted: root.choose(root.found[list.currentIndex])
            Keys.onUpPressed: list.decrementCurrentIndex()
            Keys.onDownPressed: list.incrementCurrentIndex()
            // Escape is for this first, and only then for the panel.
            Keys.onShortcutOverride: event => event.accepted = event.key === Qt.Key_Escape
            Keys.onEscapePressed: root.cancelled()
        }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.px(150)
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: root.found
            highlightMoveDuration: 0

            delegate: T.AbstractButton {
                id: entry
                required property modifierSuggestion modelData
                required property int index
                width: ListView.view.width
                implicitHeight: contentItem.implicitHeight + 2 * Theme.px(6)
                padding: Theme.px(6)
                enabled: !modelData.present
                hoverEnabled: true
                focusPolicy: Qt.NoFocus
                text: modelData.text
                onClicked: root.choose(modelData)
                contentItem: RowLayout {
                    spacing: Theme.s
                    opacity: entry.enabled ? 1 : 0.5
                    AppText {
                        Layout.fillWidth: true
                        text: entry.modelData.text
                    }
                    AppText {
                        text: entry.modelData.present ? qsTr("already listed") : Words.tag(entry.modelData.tag)
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.NoWrap
                    }
                }
                background: Rectangle {
                    radius: Theme.radiusS
                    color: entry.ListView.isCurrentItem ? Theme.controlPressed
                        : entry.hovered ? Theme.controlHover : "transparent"
                }
            }
            AppText {
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.xs }
                visible: list.count === 0
                text: field.text.trim() === ""
                    ? qsTr("Write some words of the modifier. A number becomes the limit. Not every modifier can appear on every item.")
                    : qsTr("No modifier has these words.")
                color: Theme.textSecondary
                font.pixelSize: Theme.fontSmall
            }
            ScrollMark { target: list }
        }
    }
}
