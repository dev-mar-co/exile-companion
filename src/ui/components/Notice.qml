import QtQuick
import QtQuick.Layouts

// Something the user should know, with what can be done about it below.
Rectangle {
    id: root

    required property string text
    property string detail
    property color tone: Theme.warning
    default property alias actions: buttons.data

    implicitHeight: column.implicitHeight + 2 * Theme.m
    radius: Theme.radiusM
    color: Theme.card

    Rectangle {
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: Theme.s }
        width: Theme.px(3)
        radius: width / 2
        color: root.tone
    }
    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.m; leftMargin: Theme.px(20) }
        spacing: Theme.xs

        AppText {
            Layout.fillWidth: true
            text: root.text
        }
        AppText {
            Layout.fillWidth: true
            visible: text
            text: root.detail
            color: Theme.textSecondary
            font.pixelSize: Theme.fontSmall
        }
        Flow {
            id: buttons
            Layout.fillWidth: true
            Layout.topMargin: Theme.xs
            visible: children.length > 0
            spacing: Theme.s
        }
    }
}
