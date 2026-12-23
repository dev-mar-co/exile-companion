import QtQuick
import QtQuick.Layouts

// Who sells, whether they are there, and since when.
RowLayout {
    id: root

    required property string seller
    required property string status
    required property date listed

    spacing: Theme.s

    StatusDot {
        color: root.status === "online" ? Theme.good : root.status === "away" ? Theme.warning : Theme.controlPressed
    }
    AppText {
        Layout.fillWidth: true
        text: root.seller
        color: Theme.textSecondary
        font.pixelSize: Theme.fontSmall
        elide: Text.ElideRight
        wrapMode: Text.NoWrap
    }
    AppText {
        text: Words.ago(root.listed)
        color: Theme.textSecondary
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.NoWrap
    }
}
