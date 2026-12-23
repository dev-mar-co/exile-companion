import QtQuick
import QtQuick.Templates as T

// A small choice that can be on or off.
T.AbstractButton {
    id: root

    implicitWidth: label.implicitWidth + 2 * Theme.px(10)
    implicitHeight: Theme.px(26)
    hoverEnabled: true
    opacity: enabled ? 1 : 0.45

    contentItem: AppText {
        id: label
        text: root.text
        color: root.checked ? Theme.text : Theme.textSecondary
        font.pixelSize: Theme.fontSmall
        font.weight: Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.NoWrap
    }
    background: Rectangle {
        radius: Theme.radiusS
        color: root.down ? Theme.controlPressed : root.hovered ? Theme.controlHover : Theme.control
        border.width: root.visualFocus ? 2 : root.checked ? 1 : 0
        border.color: Theme.accent
        Behavior on color { ColorAnimation { duration: Theme.fast } }
    }
}
