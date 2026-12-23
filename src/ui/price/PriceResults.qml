pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// The search button and what the search found.
ColumnLayout {
    id: root

    readonly property PriceCheck check: App.priceCheck
    // There was a search for this item already.
    property bool again: false
    readonly property bool due: !check.searched || check.outdated
    readonly property bool failed: check.error !== "" && !due

    signal listingClosed

    spacing: Theme.m

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.s

        AppButton {
            objectName: "search"
            prominent: root.due
            enabled: root.check.canSearch
            text: root.check.running ? qsTr("Searching…")
                : root.check.retryAfter > 0 ? qsTr("Wait %1 s").arg(root.check.retryAfter)
                : root.again ? qsTr("Search again") : qsTr("Search")
            onClicked: root.check.search()
        }
        AppText {
            Layout.fillWidth: true
            text: !root.check.searched ? qsTr("Review the filters, then search.")
                : root.check.outdated ? qsTr("The filters changed.")
                : root.check.running || root.failed || root.check.bulkResults ? ""
                : root.check.total === 0 ? qsTr("Nothing found.")
                : qsTr("%L1 found").arg(root.check.total)
            color: Theme.textSecondary
            font.pixelSize: Theme.fontSmall
        }
        AppButton {
            visible: !root.check.needsLeague
            subtle: true
            iconName: "external"
            Accessible.name: qsTr("Open on the trade site")
            onClicked: root.check.openOnSite()
        }
    }
    Notice {
        Layout.fillWidth: true
        visible: root.failed
        tone: Theme.danger
        text: Words.error(root.check.error)
        detail: root.check.error === "trade.refused" ? root.check.errorDetail : ""
        AppButton {
            text: qsTr("Open on the trade site")
            onClicked: root.check.openOnSite()
        }
    }
    AppText {
        Layout.fillWidth: true
        visible: root.check.searched && !root.check.running && !root.check.bulkResults && !root.check.error
            && root.check.total === 0
        text: qsTr("Turn off a filter, lower a limit, or include sellers who are offline.")
        color: Theme.textSecondary
    }
    Notice {
        Layout.fillWidth: true
        visible: root.check.priceFixed
        text: qsTr("Many of these prices are in unusual currencies. Some may only be there to mislead.")
        AppButton {
            text: qsTr("Only exalted or divine")
            onClicked: {
                root.check.currency = "exalted_divine";
                root.check.search();
            }
        }
    }
    OfferList {
        Layout.fillWidth: true
        visible: root.check.bulkResults
        opacity: root.due || root.check.running ? 0.45 : 1
    }
    ColumnLayout {
        Layout.fillWidth: true
        visible: !root.check.bulkResults
        spacing: 0
        opacity: root.due || root.check.running ? 0.45 : 1

        Repeater {
            model: root.check.listings
            ListingItem {
                Layout.fillWidth: true
                onClosed: root.listingClosed()
            }
        }
    }
}
