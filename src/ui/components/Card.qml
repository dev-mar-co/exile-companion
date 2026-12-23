import QtQuick
import QtQuick.Layouts

// A titled group. Children are stacked vertically.
ColumnLayout {
    id: root

    property string title
    default property alias content: body.data

    Layout.fillWidth: true
    spacing: Theme.s

    AppText {
        visible: root.title
        text: root.title
        color: Theme.textSecondary
        font.pixelSize: Theme.fontSmall
        font.weight: Font.DemiBold
        Layout.leftMargin: Theme.xs
    }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: body.implicitHeight + 2 * Theme.l
        radius: Theme.radiusL
        color: Theme.card

        ColumnLayout {
            id: body
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.l }
            spacing: Theme.l
        }
    }
}
