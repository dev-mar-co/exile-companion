pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// One listing. A click shows the item that is for sale.
T.AbstractButton {
    id: root

    required property listingRow row
    property bool open: false
    signal closed

    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    verticalPadding: Theme.px(6)
    hoverEnabled: true
    text: row.amount + " " + row.currency
    onClicked: {
        open = !open;
        if (!open)
            closed();
    }

    contentItem: ColumnLayout {
        spacing: Theme.xs

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s

            Row {
                Layout.preferredWidth: Theme.px(112)
                spacing: Theme.xs
                AppText {
                    visible: root.row.amount
                    text: root.row.amount
                    font.weight: Font.DemiBold
                    wrapMode: Text.NoWrap
                }
                AppText {
                    text: root.row.amount ? root.row.currency : qsTr("no price")
                    color: Theme.textSecondary
                    wrapMode: Text.NoWrap
                }
            }
            AppText {
                Layout.preferredWidth: Theme.px(82)
                text: root.row.converted ? "≈ " + root.row.converted + " " + root.row.convertedCurrency : ""
                color: Theme.textSecondary
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
                wrapMode: Text.NoWrap
            }
            AppText {
                Layout.preferredWidth: Theme.px(30)
                text: root.row.listings > 1 ? "×" + root.row.listings : ""
                color: Theme.textSecondary
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.NoWrap
            }
            SellerCell {
                Layout.fillWidth: true
                seller: root.row.seller
                status: root.row.sellerStatus
                listed: root.row.listed
            }
            AppIcon {
                name: root.open ? "up" : "down"
                size: Theme.px(14)
                color: Theme.textSecondary
            }
        }
        Loader {
            Layout.fillWidth: true
            Layout.bottomMargin: Theme.xs
            active: root.open
            visible: active
            sourceComponent: ItemCardView { item: root.row.item }
        }
    }
    background: Rectangle {
        x: -Theme.s
        width: root.width + 2 * Theme.s
        radius: Theme.radiusS
        color: root.hovered || root.open ? Theme.control : "transparent"
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.accent
    }
}
