import QtQuick
import QtQuick.Templates as T

// Records a shortcut: click, then press the keys.
T.AbstractButton {
    id: root

    required property string target
    required property string combo
    property string problem

    readonly property bool recording: activeFocus && armed
    property bool armed: false

    function explain(code: string): string {
        switch (code) {
        case "reserved": return qsTr("The game already uses this shortcut.");
        case "unsafe": return qsTr("Add Ctrl or Alt, or it would fire while you type.");
        case "duplicate": return qsTr("Another action already uses this shortcut.");
        case "invalid": return qsTr("This key cannot be used.");
        }
        return "";
    }

    implicitWidth: Theme.px(150)
    implicitHeight: Theme.controlHeight
    onClicked: {
        problem = "";
        armed = true;
        forceActiveFocus();
    }
    onActiveFocusChanged: if (!activeFocus) armed = false

    Keys.onPressed: event => {
        if (!root.recording)
            return;
        event.accepted = true;
        if (event.key === Qt.Key_Escape) {
            root.armed = false;
            return;
        }
        if ([Qt.Key_Control, Qt.Key_Alt, Qt.Key_Shift, Qt.Key_Meta, Qt.Key_AltGr].includes(event.key))
            return;
        const text = App.comboFromKey(event.key, event.modifiers);
        const code = text ? App.settings.setHotkey(root.target, text) : "invalid";
        root.problem = root.explain(code);
        if (!code)
            root.armed = false;
    }

    contentItem: AppText {
        text: root.recording ? qsTr("Press the keys…") : root.combo
        color: root.recording ? Theme.textSecondary : Theme.text
        font.weight: Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.NoWrap
    }
    background: Rectangle {
        radius: Theme.radiusM
        color: root.hovered ? Theme.controlHover : Theme.control
        border.width: root.recording || root.visualFocus ? 2 : 0
        border.color: Theme.accent
    }
}
