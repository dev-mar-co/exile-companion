import QtQuick
import QtQuick.Templates as T

T.TextField {
    id: root

    implicitWidth: Theme.px(200)
    implicitHeight: Theme.controlHeight
    leftPadding: Theme.m
    rightPadding: Theme.m
    color: Theme.text
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    verticalAlignment: Text.AlignVCenter
    selectByMouse: true
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentText
    placeholderTextColor: Theme.textSecondary

    T.Label {
        x: root.leftPadding
        width: root.width - 2 * x
        anchors.verticalCenter: parent.verticalCenter
        visible: root.text === ""
        text: root.placeholderText
        color: root.placeholderTextColor
        opacity: 0.7
        font: root.font
        elide: Text.ElideRight
    }
    background: Rectangle {
        radius: Theme.radiusM
        color: root.hovered ? Theme.controlHover : Theme.control
        border.width: root.activeFocus ? 2 : 0
        border.color: Theme.accent
    }
}
