import QtQuick
import QtQuick.Layouts

// What was checked.
ColumnLayout {
    id: root

    required property itemHeader item

    readonly property string facts: [
        item.stackSize > 1 ? "×" + item.stackSize : "",
        item.itemLevel > 0 ? qsTr("Item level %1").arg(item.itemLevel) : "",
        item.quality > 0 ? qsTr("Quality %1%").arg(item.quality) : "",
        ...item.states.map(key => Words.itemState(key))
    ].filter(text => text).join(" · ")

    spacing: Theme.px(2)

    AppText {
        Layout.fillWidth: true
        text: root.item.name
        color: Theme.rarity[root.item.rarity] ?? Theme.text
        font.pixelSize: Theme.fontTitle
        font.weight: Font.DemiBold
    }
    AppText {
        Layout.fillWidth: true
        visible: text
        text: [root.item.base, root.facts].filter(text => text).join(" · ")
        color: Theme.textSecondary
        font.pixelSize: Theme.fontSmall
    }
}
