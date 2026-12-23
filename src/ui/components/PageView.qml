import QtQuick
import QtQuick.Layouts

// A scrolling page with a large title and a readable line length.
Flickable {
    id: root

    required property string title
    default property alias content: column.data

    contentHeight: column.implicitHeight + 2 * Theme.xxl
    boundsBehavior: Flickable.StopAtBounds
    clip: true

    ColumnLayout {
        id: column
        x: Theme.xxl
        y: Theme.xxl
        width: Math.min(root.width - 2 * Theme.xxl, Theme.px(640))
        spacing: Theme.xl

        AppText {
            text: root.title
            font.pixelSize: Theme.fontLarge
            font.weight: Font.Bold
            font.letterSpacing: -0.4
        }
    }
    ScrollMark { target: root }
}
