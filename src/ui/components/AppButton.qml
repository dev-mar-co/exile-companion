import QtQuick
import QtQuick.Templates as T

T.Button {
    id: root

    property string iconName
    property bool subtle: false
    // The main action of its view.
    property bool prominent: false
    // A place to fill rather than something that is there.
    property bool outlined: false

    implicitWidth: Math.max(implicitHeight, contentItem.implicitWidth + leftPadding + rightPadding)
    implicitHeight: Theme.controlHeight
    leftPadding: text ? Theme.m : Theme.xs
    rightPadding: leftPadding
    opacity: enabled ? 1 : 0.45
    hoverEnabled: true
    Accessible.name: text

    contentItem: Item {
        implicitWidth: content.implicitWidth

        Row {
            id: content
            anchors.centerIn: parent
            spacing: Theme.xs
            AppIcon {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.iconName
                name: root.iconName
                size: Theme.px(root.text ? 14 : 18)
                color: root.prominent ? Theme.accentText : Theme.textSecondary
            }
            AppText {
                visible: root.text
                text: root.text
                color: root.prominent ? Theme.accentText : root.outlined ? Theme.textSecondary : Theme.text
                font.weight: Font.Medium
                wrapMode: Text.NoWrap
            }
        }
    }

    background: Rectangle {
        radius: Theme.radiusM
        color: root.prominent ? Qt.darker(Theme.accent, root.down ? 1.2 : root.hovered ? 1.08 : 1)
             : root.down ? Theme.controlPressed
             : root.hovered ? Theme.controlHover
             : root.subtle || root.outlined ? "transparent" : Theme.control
        border.width: root.visualFocus ? 2 : root.outlined ? 1 : 0
        border.color: root.prominent ? Theme.text : root.visualFocus ? Theme.accent : Theme.controlPressed
        Behavior on color { ColorAnimation { duration: Theme.fast } }
    }
}
