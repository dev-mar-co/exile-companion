pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// An item for sale as the game shows it while Alt is held: properties in the
// middle, the kind and the tier of each modifier at the sides. It is dark in
// both themes, because the colours of the game need that.
Rectangle {
    id: root

    required property itemCard item

    readonly property var colours: Theme.game
    readonly property color rarityColour: colours[item.rarity] ?? colours.value
    readonly property string facts: [
        item.itemLevel > 0 ? pair(qsTr("Item level"), item.itemLevel) : "",
        item.sockets > 0 ? pair(qsTr("Sockets"), item.sockets) : "",
        item.stackSize > 1 ? pair(qsTr("Stack"), item.stackSize) : ""
    ].filter(text => text).join(gap)
    // A line may break here, but not within a short property.
    readonly property string gap: "&nbsp;&nbsp;&nbsp; "

    function escaped(text: string): string {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
            .replace(/\u00a0/g, "&nbsp;"); // StyledText takes the character for a common space.
    }
    function coloured(text: string, colour: color): string {
        return "<font color=\"" + colour + "\">" + escaped(text) + "</font>";
    }
    function pair(label: string, value: int): string {
        return coloured(label + ": ", colours.label) + coloured(value.toString(), colours.value);
    }
    function rich(parts: var, group: string): string {
        return parts.map(part => coloured(part.text,
            (part.kind === "modifier" ? colours[group] : undefined) ?? colours[part.kind] ?? colours.value)).join("");
    }
    function compact(lines: var): string {
        return lines.map(line => {
            const length = line.parts.reduce((sum, part) => sum + part.text.length, 0);
            const parts = length > 40 ? line.parts
                : line.parts.map(part => ({ text: part.text.replace(/ /g, " "), kind: part.kind }));
            return rich(parts, "");
        }).join(gap);
    }

    component CardText: AppText {
        Layout.fillWidth: true
        visible: text
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.StyledText
        color: root.colours.value
        font.pixelSize: Theme.fontSmall
        lineHeight: 1.15
    }
    component Separator: Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: Theme.px(3)
        Layout.bottomMargin: Theme.px(3)
        implicitHeight: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 0.5; color: Qt.alpha(root.rarityColour, 0.6) }
            GradientStop { position: 1; color: "transparent" }
        }
    }
    component SideText: AppText {
        Layout.alignment: Qt.AlignTop
        Layout.topMargin: Theme.px(1)
        color: root.colours.label
        font.pixelSize: Theme.px(10)
        wrapMode: Text.NoWrap
    }
    component ModifierLine: RowLayout {
        id: line
        required property cardModifier modelData

        Layout.fillWidth: true
        spacing: Theme.xs

        SideText {
            // As wide on both sides, so that the text stays in the middle.
            Layout.preferredWidth: Theme.px(50)
            text: Words.affix(line.modelData.affix) || Words.modifierGroup(line.modelData.group)
            elide: Text.ElideRight
        }
        CardText {
            text: line.modelData.parts.length > 0 ? root.rich(line.modelData.parts, line.modelData.group)
                : root.coloured(qsTr("Not revealed yet"), root.colours.desecrated)
        }
        SideText {
            Layout.preferredWidth: Theme.px(50)
            horizontalAlignment: Text.AlignRight
            text: line.modelData.tier
            color: root.colours.value
        }
    }

    implicitHeight: column.implicitHeight + Theme.s
    radius: Theme.radiusS
    color: colours.surface
    border.color: Qt.alpha(rarityColour, 0.55)

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top }
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.margins: 1
            Layout.bottomMargin: Theme.px(5)
            implicitHeight: Math.max(title.implicitHeight + 2 * Theme.px(5), picture.visible ? Theme.px(52) : 0)
            topLeftRadius: Theme.radiusS - 1
            topRightRadius: Theme.radiusS - 1
            color: Qt.alpha(root.rarityColour, 0.16)

            Image {
                id: picture
                // Its place is kept while it loads, and given up if it fails.
                visible: source.toString() !== "" && status !== Image.Error
                x: Theme.xs
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.px(46)
                height: Theme.px(46)
                source: root.item.icon
                sourceSize: Qt.size(width * Screen.devicePixelRatio, height * Screen.devicePixelRatio)
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                opacity: status === Image.Ready ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: Theme.normal } }
            }
            ColumnLayout {
                id: title
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                // The same on both sides, so that the title stays in the middle.
                readonly property int side: picture.visible ? picture.x + picture.width + Theme.xs : Theme.s
                anchors { leftMargin: side; rightMargin: side }
                spacing: 0
                CardText {
                    textFormat: Text.PlainText
                    text: root.item.name
                    color: root.rarityColour
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                }
                CardText {
                    textFormat: Text.PlainText
                    text: root.item.base
                    color: root.rarityColour
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.s
            Layout.rightMargin: Theme.s
            spacing: Theme.px(1)

            CardText {
                text: [root.item.itemClass ? root.coloured(root.item.itemClass, root.colours.label) : "", root.facts]
                    .filter(text => text).join(root.gap)
            }
            CardText { text: root.compact(root.item.properties) }
            CardText {
                visible: root.item.requirements.length > 0
                text: root.coloured(qsTr("Requires") + "  ", root.colours.label) + root.compact(root.item.requirements)
            }
            CardText { text: root.compact(root.item.skills) }

            Separator { visible: root.item.fixedModifiers.length > 0 }
            Repeater {
                model: root.item.fixedModifiers
                ModifierLine {}
            }
            Separator { visible: root.item.modifiers.length > 0 }
            Repeater {
                model: root.item.modifiers
                ModifierLine {}
            }
            CardText {
                Layout.topMargin: Theme.px(3)
                textFormat: Text.PlainText
                text: root.item.states.map(key => Words.itemState(key)).join(" · ")
                color: root.colours.corrupted
                font.weight: Font.Medium
            }
        }
    }
}
