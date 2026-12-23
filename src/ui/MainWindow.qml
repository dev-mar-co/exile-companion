pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Window {
    id: root

    property string page: "overview"

    width: Theme.px(880)
    height: Theme.px(640)
    minimumWidth: Theme.px(720)
    minimumHeight: Theme.px(460)
    title: "Exile Companion"
    color: Theme.window

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillHeight: true
            implicitWidth: Theme.px(204)
            color: Theme.sidebar

            ColumnLayout {
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.m }
                spacing: Theme.px(2)

                AppText {
                    text: "Exile Companion"
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    Layout.margins: Theme.m
                }
                SidebarItem {
                    text: qsTr("Overview")
                    iconName: "overview"
                    checked: root.page === "overview"
                    onClicked: root.page = "overview"
                }
                SidebarItem {
                    text: qsTr("History")
                    iconName: "history"
                    checked: root.page === "history"
                    onClicked: root.page = "history"
                }
                SidebarItem {
                    text: qsTr("Settings")
                    iconName: "settings"
                    checked: root.page === "settings"
                    onClicked: root.page = "settings"
                }
                SidebarItem {
                    text: qsTr("About")
                    iconName: "about"
                    checked: root.page === "about"
                    onClicked: root.page = "about"
                }
            }
        }
        Loader {
            id: loader
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: root.page === "settings" ? settingsPage
                           : root.page === "history" ? historyPage
                           : root.page === "about" ? aboutPage : overviewPage
            onLoaded: fadeIn.restart()

            NumberAnimation {
                id: fadeIn
                target: loader.item
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.normal
            }
        }
    }

    Component { id: overviewPage; OverviewPage {} }
    Component { id: historyPage; HistoryPage {} }
    Component { id: settingsPage; SettingsPage {} }
    Component { id: aboutPage; AboutPage {} }
}
