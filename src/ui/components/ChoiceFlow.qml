pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// One choice out of many, which may take several lines. `options` is a list of
// { value, label }.
ColumnLayout {
    id: root

    property string title
    required property var options
    required property var value
    signal chosen(var value)

    spacing: Theme.xs

    AppText {
        visible: text
        text: root.title
        color: Theme.textSecondary
        font.pixelSize: Theme.fontSmall
    }
    Flow {
        Layout.fillWidth: true
        spacing: Theme.xs
        Repeater {
            model: root.options
            Chip {
                required property var modelData
                text: modelData.label
                checked: modelData.value === root.value
                onClicked: root.chosen(modelData.value)
            }
        }
    }
}
