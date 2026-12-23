import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

T.AbstractButton {
    id: root

    required property string iconName

    Layout.fillWidth: true
    implicitHeight: Theme.px(34)
    leftPadding: Theme.m
    rightPadding: Theme.m
    hoverEnabled: true

    contentItem: RowLayout {
        spacing: Theme.s
        AppIcon {
            name: root.iconName
            color: root.checked ? Theme.accentText : Theme.textSecondary
        }
        AppText {
            Layout.fillWidth: true
            text: root.text
            color: root.checked ? Theme.accentText : Theme.text
            font.weight: Font.Medium
            elide: Text.ElideRight
            wrapMode: Text.NoWrap
        }
    }
    background: Rectangle {
        radius: Theme.radiusM
        color: root.checked ? Theme.accent : root.hovered ? Theme.controlHover : "transparent"
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.text
        Behavior on color { ColorAnimation { duration: Theme.fast } }
    }
}
