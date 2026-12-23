pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T

// One choice out of a few. `options` is a list of { value, label }.
Rectangle {
    id: root

    required property var options
    required property var value
    signal chosen(var value)

    readonly property int inset: Theme.px(2)
    readonly property int currentIndex: options.findIndex(o => o.value === value)

    implicitWidth: row.implicitWidth + 2 * inset
    implicitHeight: Theme.controlHeight
    radius: Theme.radiusM
    color: Theme.control

    Rectangle {
        readonly property Item target: root.currentIndex >= 0 && repeater.count > root.currentIndex
            ? repeater.itemAt(root.currentIndex) : null
        visible: target
        x: row.x + (target?.x ?? 0)
        y: root.inset
        width: target?.width ?? 0
        height: parent.height - 2 * root.inset
        radius: Theme.radiusS
        color: Theme.raised
        Behavior on x { NumberAnimation { duration: Theme.normal; easing.type: Easing.OutCubic } }
    }
    Row {
        id: row
        x: root.inset
        height: parent.height

        Repeater {
            id: repeater
            model: root.options

            T.AbstractButton {
                id: segment
                required property var modelData
                required property int index

                implicitWidth: label.implicitWidth + 2 * Theme.m
                height: row.height
                text: modelData.label
                checked: index === root.currentIndex
                onClicked: root.chosen(modelData.value)

                contentItem: AppText {
                    id: label
                    text: segment.text
                    wrapMode: Text.NoWrap
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: segment.checked || segment.hovered ? Theme.text : Theme.textSecondary
                    font.weight: segment.checked ? Font.DemiBold : Font.Medium
                    font.underline: segment.visualFocus
                }
            }
        }
    }
}
