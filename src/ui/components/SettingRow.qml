import QtQuick
import QtQuick.Layouts

// A setting with its explanation on the left and its control on the right.
RowLayout {
    id: root

    required property string title
    property string description
    default property alias control: slot.data

    Layout.fillWidth: true
    spacing: Theme.l

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.px(2)
        AppText {
            Layout.fillWidth: true
            text: root.title
        }
        AppText {
            Layout.fillWidth: true
            visible: text
            text: root.description
            color: Theme.textSecondary
            font.pixelSize: Theme.fontSmall
        }
    }
    Item {
        id: slot
        implicitWidth: childrenRect.width
        implicitHeight: childrenRect.height
        Layout.alignment: Qt.AlignVCenter
    }
}
