import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// A checked item. A click shows its text, the box selects it for a comparison.
Rectangle {
    id: root

    required property historyRow row
    property bool open: false

    implicitHeight: column.implicitHeight + 2 * Theme.m
    radius: Theme.radiusL
    color: Theme.card

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.m }
        spacing: Theme.m

        RowLayout {
            spacing: Theme.m

            T.CheckBox {
                id: box
                implicitWidth: mark.implicitWidth
                implicitHeight: mark.implicitHeight
                checked: root.row.selected
                Accessible.name: qsTr("Select %1 for a comparison").arg(root.row.name)
                onToggled: {
                    App.history.toggleSelected(root.row.id);
                    checked = Qt.binding(() => root.row.selected);
                }
                contentItem: CheckMark {
                    id: mark
                    checked: box.checked
                    border.width: box.visualFocus ? 2 : 0
                    border.color: Theme.text
                }
            }
            T.AbstractButton {
                id: summary
                Layout.fillWidth: true
                implicitHeight: contentItem.implicitHeight
                text: root.row.name
                onClicked: root.open = !root.open

                contentItem: RowLayout {
                    spacing: Theme.m
                    ColumnLayout {
                        spacing: Theme.px(2)
                        AppText {
                            Layout.fillWidth: true
                            text: root.row.name
                            color: Theme.rarity[root.row.rarity] ?? Theme.text
                            font.weight: Font.Medium
                            font.underline: summary.visualFocus
                            elide: Text.ElideRight
                            wrapMode: Text.NoWrap
                        }
                        AppText {
                            Layout.fillWidth: true
                            text: [root.row.base, root.row.league].filter(text => text).join(" · ")
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontSmall
                            elide: Text.ElideRight
                            wrapMode: Text.NoWrap
                        }
                    }
                    ColumnLayout {
                        spacing: Theme.px(2)
                        AppText {
                            Layout.alignment: Qt.AlignRight
                            text: root.row.amount ? qsTr("from %1 %2").arg(root.row.amount).arg(root.row.currency)
                                : root.row.total === 0 ? qsTr("nothing found")
                                : root.row.total < 0 ? qsTr("not searched") : qsTr("no price")
                            color: root.row.amount ? Theme.text : Theme.textSecondary
                            font.weight: root.row.amount ? Font.DemiBold : Font.Normal
                            wrapMode: Text.NoWrap
                        }
                        AppText {
                            Layout.alignment: Qt.AlignRight
                            text: Words.ago(root.row.time)
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontSmall
                            wrapMode: Text.NoWrap
                        }
                    }
                }
            }
            AppButton {
                iconName: "close"
                subtle: true
                Accessible.name: qsTr("Remove %1 from the history").arg(root.row.name)
                onClicked: App.history.remove(root.row.id)
            }
        }
        AppText {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.px(30)
            visible: root.open
            text: root.row.text.trim().split(/\r?\n/).map(line => line === "--------" ? "" : line).join("\n")
            color: Theme.textSecondary
            font.pixelSize: Theme.fontSmall
            lineHeight: 1.2
        }
    }
}
