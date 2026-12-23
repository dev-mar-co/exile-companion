import QtQuick
import QtQuick.Templates as T

T.Switch {
    id: root

    implicitWidth: Theme.px(40)
    implicitHeight: Theme.px(24)

    indicator: Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: root.checked ? Theme.accent : Theme.controlPressed
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.text
        Behavior on color { ColorAnimation { duration: Theme.normal } }

        Rectangle {
            readonly property int inset: Theme.px(2)
            width: parent.height - 2 * inset
            height: width
            radius: width / 2
            y: inset
            x: root.checked ? parent.width - width - inset : inset
            color: "#FFFFFF"
            Behavior on x { NumberAnimation { duration: Theme.normal; easing.type: Easing.OutCubic } }
        }
    }
}
