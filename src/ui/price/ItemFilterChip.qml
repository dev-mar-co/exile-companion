import QtQuick

// One filter on what the item is: a number to change, or a property to ask for,
// to exclude or to ignore.
Item {
    id: root

    required property itemFilterRow row
    readonly property PriceCheck check: App.priceCheck

    implicitWidth: content.implicitWidth
    implicitHeight: content.implicitHeight

    Row {
        id: content
        spacing: Theme.px(2)

        Chip {
            text: root.row.isNumber ? Words.number(root.row.key)
                : root.row.key === "base" ? (root.row.enabled ? root.row.text : qsTr("Any base"))
                : root.row.key === "rarity" ? (root.row.text === "magic" ? qsTr("Magic") : qsTr("Normal"))
                : root.row.key === "ultimatumHint" ? root.row.text
                : Words.flag(root.row.key, root.row.state)
            checked: root.row.enabled
            onClicked: root.check.toggleItemFilter(root.row.key)
        }
        NumberField {
            visible: root.row.isNumber
            implicitWidth: Theme.px(40)
            value: root.row.value
            opacity: root.row.enabled || activeFocus ? 1 : 0.55
            Accessible.name: Words.number(root.row.key)
            onEdited: value => {
                if (value !== undefined)
                    root.check.setItemFilter(root.row.key, value);
            }
            onSubmitted: root.check.search()
        }
    }
}
