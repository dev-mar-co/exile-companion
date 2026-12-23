pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// One modifier or value of the item, with the limits to search for. A right
// click or the pencil puts another modifier in its place.
ColumnLayout {
    id: root

    required property statRow row
    property bool editing: false
    signal editRequested
    signal editFinished
    readonly property PriceCheck check: App.priceCheck

    spacing: Theme.xs

    component SmallButton: T.AbstractButton {
        id: small
        property string iconName
        Layout.alignment: Qt.AlignTop
        Layout.topMargin: Theme.px(2)
        implicitWidth: Theme.px(22)
        implicitHeight: Theme.px(22)
        hoverEnabled: true
        Accessible.name: text
        contentItem: Item {
            AppIcon {
                anchors.centerIn: parent
                name: small.iconName
                size: Theme.px(14)
                color: small.hovered || small.checked ? Theme.text : Theme.textSecondary
            }
        }
        background: Rectangle {
            radius: Theme.radiusS
            color: small.down || small.checked ? Theme.controlPressed : small.hovered ? Theme.controlHover : "transparent"
            border.width: small.visualFocus ? 2 : 0
            border.color: Theme.accent
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.xs

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.xs

            T.CheckBox {
                id: box
                Layout.fillWidth: true
                implicitHeight: contentItem.implicitHeight + 2 * Theme.px(3)
                implicitWidth: contentItem.implicitWidth
                checked: root.row.enabled
                text: root.row.text
                // The row decides what is checked, so that both always agree.
                onToggled: {
                    root.check.setStatEnabled(root.row.index, checked);
                    checked = Qt.binding(() => root.row.enabled);
                }

                // Above the box, which would take the right button for a click too.
                MouseArea {
                    anchors.fill: parent
                    z: 1
                    acceptedButtons: Qt.RightButton
                    onClicked: if (root.row.changeable) root.editRequested()
                }

                contentItem: RowLayout {
                    spacing: Theme.s
                    CheckMark {
                        Layout.alignment: Qt.AlignTop
                        checked: box.checked
                        border.width: box.visualFocus ? 2 : 0
                        border.color: Theme.text
                    }
                    ColumnLayout {
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: Theme.px(1)
                        spacing: 0
                        AppText {
                            Layout.fillWidth: true
                            text: root.row.text
                            color: box.checked || box.hovered ? Theme.text : Theme.textSecondary
                        }
                        AppText {
                            Layout.fillWidth: true
                            visible: text
                            text: [
                                root.row.added ? qsTr("added by you") : "",
                                root.row.replaced ? qsTr("instead of %1").arg(root.row.replaced) : "",
                                root.row.tag ? Words.tag(root.row.tag) : "",
                                root.row.tiers,
                                root.row.bounds ? qsTr("rolls %1").arg(root.row.bounds) : "",
                                root.row.atQuality ? qsTr("at %1% quality").arg(root.row.atQuality) : "",
                                root.row.hidden ? Words.hidden(root.row.hidden) : ""
                            ].filter(text => text).join(" · ")
                            color: root.row.added || root.row.replaced ? Theme.accent : Theme.textSecondary
                            font.pixelSize: Theme.fontSmall
                        }
                    }
                }
            }
            Flow {
                Layout.fillWidth: true
                Layout.leftMargin: Theme.px(26)
                visible: root.row.choices.length > 1
                spacing: Theme.xs
                Repeater {
                    model: root.row.choices
                    Chip {
                        required property string modelData
                        text: Words.choice(modelData)
                        checked: modelData === root.row.choice
                        onClicked: root.check.chooseVariant(root.row.index, modelData)
                    }
                }
            }
        }
        SmallButton {
            visible: root.row.added || root.row.replaced !== ""
            iconName: root.row.added ? "close" : "undo"
            text: root.row.added ? qsTr("Remove") : qsTr("Bring back %1").arg(root.row.replaced)
            onClicked: {
                root.editFinished();
                root.check.resetModifier(root.row.index);
            }
        }
        SmallButton {
            visible: root.row.changeable
            iconName: "edit"
            checked: root.editing
            text: qsTr("Change modifier")
            onClicked: root.editRequested()
        }
        Row {
            Layout.alignment: Qt.AlignTop
            visible: root.row.hasRoll
            spacing: Theme.px(2)

            NumberField {
                placeholderText: qsTr("min")
                Accessible.name: qsTr("Minimum")
                value: root.row.min
                step: root.row.step
                suggestion: root.row.defaultMin
                onEdited: value => root.check.setStatMin(root.row.index, value)
                onSubmitted: root.check.search()
            }
            NumberField {
                placeholderText: qsTr("max")
                Accessible.name: qsTr("Maximum")
                value: root.row.max
                step: root.row.step
                suggestion: root.row.defaultMax
                onEdited: value => root.check.setStatMax(root.row.index, value)
                onSubmitted: root.check.search()
            }
        }
    }
    Loader {
        Layout.fillWidth: true
        active: root.editing
        visible: active
        sourceComponent: ModifierPicker {
            title: qsTr("Instead of %1").arg(root.row.replaced || root.row.text)
            changing: root.row.index
            onChosen: (id, text) => {
                const index = root.row.index;
                root.editFinished();
                root.check.changeModifier(index, id, text);
            }
            onCancelled: root.editFinished()
        }
    }
}
