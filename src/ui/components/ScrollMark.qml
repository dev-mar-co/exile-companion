import QtQuick

// Scroll position. Only there while it tells something.
Rectangle {
    id: root

    required property Flickable target

    parent: target
    anchors { right: parent?.right; rightMargin: Theme.px(3) }
    y: target.visibleArea.yPosition * target.height
    width: Theme.px(5)
    height: target.visibleArea.heightRatio * target.height
    radius: width / 2
    color: Theme.controlPressed
    visible: target.visibleArea.heightRatio < 1
    opacity: target.moving ? 1 : 0.5
}
