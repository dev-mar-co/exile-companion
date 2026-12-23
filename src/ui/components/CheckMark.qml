import QtQuick

// The box of a check box. Whoever contains it handles the clicks.
Rectangle {
    id: root

    property bool checked: false

    implicitWidth: Theme.px(18)
    implicitHeight: implicitWidth
    radius: Theme.px(5)
    color: checked ? Theme.accent : Theme.control
    Behavior on color { ColorAnimation { duration: Theme.fast } }

    AppIcon {
        anchors.centerIn: parent
        visible: root.checked
        name: "check"
        size: Theme.px(14)
        color: Theme.accentText
    }
}
