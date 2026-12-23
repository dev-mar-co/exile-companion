import QtQuick

// The panel over the game. The controller places it, and keeps the window as
// tall as the surface reports.
Window {
    id: root

    readonly property int contentWidth: Theme.px(460)
    readonly property OverlayController overlay: App.overlay

    visible: false
    color: "transparent"
    title: "Exile Companion Panel"

    Shortcut {
        sequence: "Esc"
        onActivated: root.overlay.close()
    }

    Rectangle {
        id: surface
        width: parent.width
        height: Math.min(panel.implicitHeight + 2 * Theme.l, root.overlay.maxPanelHeight)
        radius: Theme.radiusL
        color: Theme.window
        onHeightChanged: root.overlay.setContentHeight(height)
        Component.onCompleted: root.overlay.setContentHeight(height)

        // A click beside the fields ends typing.
        TapHandler { onTapped: surface.forceActiveFocus() }

        PricePanel {
            id: panel
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.l }
            maxHeight: root.overlay.maxPanelHeight - 2 * Theme.l
            onClosed: root.overlay.close()
        }
    }
}
