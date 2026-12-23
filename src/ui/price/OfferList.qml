pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// Bulk offers, for one currency at a time.
ColumnLayout {
    id: root

    readonly property PriceCheck check: App.priceCheck

    spacing: Theme.s

    SegmentedControl {
        visible: options.length > 0
        value: root.check.bulkCurrency
        options: root.check.bulkCurrencies.map(entry => ({
            value: entry.currency,
            label: Words.currency(entry.currency) + "  " + entry.count + (entry.complete ? "" : "+")
        }))
        onChosen: value => root.check.bulkCurrency = value
    }
    RowLayout {
        Layout.fillWidth: true
        visible: offers.count > 0
        spacing: Theme.s
        Repeater {
            model: [[qsTr("Each"), 64], [qsTr("Pay / get"), 84], [qsTr("Stock"), 58], [qsTr("Trades"), 46]]
            AppText {
                required property var modelData
                Layout.preferredWidth: Theme.px(modelData[1])
                text: modelData[0]
                color: Theme.textSecondary
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.NoWrap
            }
        }
    }
    Repeater {
        id: offers
        model: root.check.offers

        RowLayout {
            id: offer
            required property offerRow row
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.px(24)
            spacing: Theme.s

            AppText {
                Layout.preferredWidth: Theme.px(64)
                text: offer.row.unitPrice
                font.weight: Font.DemiBold
                wrapMode: Text.NoWrap
            }
            AppText {
                Layout.preferredWidth: Theme.px(84)
                text: offer.row.pay + " / " + offer.row.get
                wrapMode: Text.NoWrap
            }
            AppText {
                Layout.preferredWidth: Theme.px(58)
                text: offer.row.stock
                wrapMode: Text.NoWrap
            }
            AppText {
                Layout.preferredWidth: Theme.px(46)
                text: offer.row.trades
                // The stock does not even cover the offer once.
                color: offer.row.trades < 1 ? Theme.warning : Theme.text
                wrapMode: Text.NoWrap
            }
            SellerCell {
                Layout.fillWidth: true
                seller: offer.row.seller
                status: offer.row.sellerStatus
                listed: offer.row.listed
            }
        }
    }
    AppText {
        visible: root.check.searched && !root.check.running && !root.check.error && offers.count === 0
        text: qsTr("No offers in this currency.")
        color: Theme.textSecondary
    }
}
