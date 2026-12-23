import QtQuick
import QtQuick.Shapes

// Line icons drawn on a 24 by 24 grid, so they follow the colour and the scale.
Item {
    id: root

    required property string name
    property color color: Theme.text
    property int size: Theme.px(18)

    readonly property var paths: ({
        "overview": "M4 5h7v6H4z M13 5h7v9h-7z M4 13h7v6H4z M13 16h7v3h-7z",
        "settings": "M4 7h10 M18 7h2 M16 5v4 M4 12h3 M11 12h9 M9 10v4 M4 17h8 M16 17h4 M14 15v4",
        "history": "M4.5 12a7.5 7.5 0 1 0 2.4 -5.5 M4.5 4.5v3.5h3.5 M12 8v4.5l3 1.8",
        "add": "M12 5.5v13 M5.5 12h13",
        "edit": "M5 19l1 -4.5l9.5 -9.5l3.5 3.5l-9.5 9.5z M13 7.5l3.5 3.5",
        "undo": "M8 5l-4 4 4 4 M4 9h9.5a5 5 0 0 1 0 10h-4.5",
        "back": "M14.5 6l-6 6 6 6",
        "about": "M12 3a9 9 0 1 0 0 18a9 9 0 1 0 0 -18 M12 11v5 M12 7.6v0.2",
        "close": "M6 6l12 12 M18 6l-12 12",
        "check": "M5.5 12.5l4.5 4.5 8.5 -10",
        "external": "M13 5h6v6 M19 5l-8 8 M16 14v5h-11v-11h5",
        "down": "M6 9.5l6 6 6 -6",
        "up": "M6 14.5l6 -6 6 6",
        "warning": "M12 4l9 16h-18z M12 10v4.5 M12 17.2v0.2"
    })

    implicitWidth: size
    implicitHeight: size

    Shape {
        width: 24
        height: 24
        scale: root.size / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: root.color
            strokeWidth: 1.7
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: root.paths[root.name] ?? "" }
        }
    }
}
