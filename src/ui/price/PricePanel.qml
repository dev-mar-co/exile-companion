pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// A price check from the item to the listings.
ColumnLayout {
    id: root

    required property real maxHeight
    signal closed

    readonly property PriceCheck check: App.priceCheck
    readonly property bool usable: check.problem === ""
    // Results never make the panel shorter while an item is on display. Under
    // the pointer, that would look as if the pointer had left the panel.
    property real reserved: Theme.px(120)
    // The filter whose modifier is being changed, or one of these.
    readonly property int nothing: -2
    readonly property int adding: -1
    property int editing: nothing
    readonly property int preset: check.preset
    onPresetChanged: editing = nothing
    // Writing takes a while, and the pointer may go astray meanwhile.
    onEditingChanged: if (editing !== nothing) App.overlay.keepOpen()

    Connections {
        target: root.check
        function onItemChanged() {
            root.reserved = Theme.px(120);
            options.open = false;
            root.editing = root.nothing;
            filters.reviewed = false;
            results.again = false;
            scroller.contentY = 0;
        }
        function onResultsChanged() {
            if (root.check.searched)
                results.again = true;
        }
    }

    spacing: Theme.m

    RowLayout {
        id: top
        Layout.fillWidth: true
        spacing: Theme.s
        ItemTitle {
            Layout.fillWidth: true
            visible: root.usable
            item: root.check.item
        }
        AppText {
            Layout.fillWidth: true
            visible: !root.usable
            text: qsTr("No price for this")
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
        }
        AppButton {
            Layout.alignment: Qt.AlignTop
            iconName: "close"
            subtle: true
            Accessible.name: qsTr("Close")
            onClicked: root.closed()
        }
    }
    Flickable {
        id: scroller
        // Wider than its contents, for the highlight of a listing.
        Layout.fillWidth: true
        Layout.leftMargin: -Theme.s
        Layout.rightMargin: -Theme.s
        Layout.preferredHeight: Math.min(body.implicitHeight, root.maxHeight - top.height - root.spacing)
        contentHeight: body.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        // The list is for the wheel. Dragging it would select no text.
        interactive: contentHeight > height
        clip: true

        ColumnLayout {
            id: body
            x: Theme.s
            width: scroller.width - 2 * Theme.s
            spacing: Theme.l

            Notice {
                Layout.fillWidth: true
                visible: !root.usable
                text: Words.error(root.check.problem)
            }
            ColumnLayout {
                id: filters
                property bool reviewed: false
                Layout.fillWidth: true
                visible: root.usable
                spacing: Theme.m

                HoverHandler { onHoveredChanged: if (hovered) filters.reviewed = true }

                Notice {
                    Layout.fillWidth: true
                    visible: root.check.needsLeague
                    tone: Theme.accent
                    text: qsTr("Which league do you play in? Prices differ a lot between them.")
                    LeagueChoice { width: parent.width }
                }
                Notice {
                    Layout.fillWidth: true
                    visible: !root.check.baseKnown
                    text: qsTr("This base is newer than the item data, so the search covers its whole category.")
                }
                Notice {
                    Layout.fillWidth: true
                    visible: root.check.unknownLines.length > 0
                    text: qsTr("Not recognised and not part of the search, so the item may be worth more:")
                    detail: root.check.unknownLines.join("\n")
                }
                SegmentedControl {
                    visible: root.check.presets.length > 1
                    value: root.check.preset
                    options: root.check.presets.map((key, index) => ({ value: index, label: Words.preset(key) }))
                    onChosen: value => root.check.preset = value
                }
                Flow {
                    Layout.fillWidth: true
                    visible: itemFilters.count > 0
                    spacing: Theme.xs
                    Repeater {
                        id: itemFilters
                        model: root.check.itemFilters
                        ItemFilterChip {}
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: statFilters.count > 0
                    spacing: Theme.xs
                    Repeater {
                        id: statFilters
                        model: root.check.statFilters
                        StatFilterItem {
                            Layout.fillWidth: true
                            editing: root.editing === row.index
                            onEditRequested: root.editing = editing ? root.nothing : row.index
                            onEditFinished: root.editing = root.nothing
                        }
                    }
                }
                GridLayout {
                    // One for each modifier the item could still get.
                    Layout.fillWidth: true
                    visible: root.check.freeModifiers > 0 && root.editing !== root.adding
                    columns: 2
                    uniformCellWidths: true
                    columnSpacing: Theme.s
                    rowSpacing: Theme.s
                    Repeater {
                        model: root.check.freeModifiers
                        AppButton {
                            Layout.fillWidth: true
                            implicitHeight: Theme.px(28)
                            outlined: true
                            iconName: "add"
                            text: qsTr("Add modifier")
                            onClicked: root.editing = root.adding
                        }
                    }
                }
                Loader {
                    Layout.fillWidth: true
                    active: root.editing === root.adding
                    visible: active
                    sourceComponent: ModifierPicker {
                        title: qsTr("Add modifier")
                        changing: -1
                        onChosen: (id, text) => {
                            root.check.addModifier(id, text);
                            root.editing = root.nothing;
                        }
                        onCancelled: root.editing = root.nothing
                    }
                }
                Rectangle {
                    // Set apart, as turning these on rarely helps.
                    Layout.fillWidth: true
                    visible: root.check.hiddenFilters > 0
                    implicitHeight: lessUseful.implicitHeight + 2 * Theme.s
                    radius: Theme.radiusM
                    color: Qt.tint(Theme.card, Qt.alpha(Theme.warning, 0.04))
                    border.color: Qt.alpha(Theme.warning, 0.5)

                    ColumnLayout {
                        id: lessUseful
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.s }
                        spacing: Theme.xs

                        T.AbstractButton {
                            id: header
                            Layout.fillWidth: true
                            implicitHeight: contentItem.implicitHeight + 2 * Theme.px(2)
                            text: qsTr("Less useful filters: %1").arg(root.check.hiddenFilters)
                            Accessible.checkable: true
                            Accessible.checked: root.check.showHidden
                            onClicked: root.check.showHidden = !root.check.showHidden
                            contentItem: RowLayout {
                                spacing: Theme.s
                                AppText {
                                    Layout.fillWidth: true
                                    text: header.text
                                    color: Theme.warning
                                    font.weight: Font.Medium
                                    font.underline: header.visualFocus
                                }
                                AppIcon {
                                    name: root.check.showHidden ? "up" : "down"
                                    size: Theme.px(16)
                                    color: Theme.warning
                                }
                            }
                        }
                        Repeater {
                            model: root.check.lessUsefulFilters
                            StatFilterItem {
                                Layout.fillWidth: true
                                editing: root.editing === row.index
                                onEditRequested: root.editing = editing ? root.nothing : row.index
                                onEditFinished: root.editing = root.nothing
                            }
                        }
                    }
                }
                ListingOptions {
                    id: options
                    Layout.fillWidth: true
                    visible: !root.check.needsLeague
                }
            }
            Item {
                // The reserved space stays below the results, not between them.
                Layout.fillWidth: true
                implicitHeight: Math.max(root.reserved, results.implicitHeight)
                visible: root.usable

                PriceResults {
                    id: results
                    width: parent.width
                    onImplicitHeightChanged: root.reserved = Math.max(root.reserved, implicitHeight)
                    // Give the space of the item back, but not from under the pointer.
                    onListingClosed: root.reserved = Math.max(Theme.px(120),
                        pointer.hovered ? pointer.point.position.y + Theme.l : 0)
                }

                HoverHandler {
                    id: pointer
                    // Going on to the results means that the filters are fine. Only for
                    // the first search of an item: the next ones take a click.
                    onHoveredChanged: {
                        if (hovered && root.editing === root.nothing && filters.reviewed && !results.again && root.check.retryAfter === 0)
                            root.check.search();
                    }
                }
            }
        }
        ScrollMark {
            target: scroller
            anchors.rightMargin: Theme.px(1)
        }
    }
}
