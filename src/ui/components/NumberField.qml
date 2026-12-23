import QtQuick
import QtQuick.Templates as T

// A number, or nothing. A right click empties it, the arrow keys and the wheel
// change it by `step`.
T.TextField {
    id: root

    // Undefined if there is none.
    property var value
    property real step: 1
    // What to offer when an empty field is entered.
    property var suggestion
    signal edited(var value)
    signal submitted

    function shown(number: var): string {
        return number === undefined || number === null ? "" : String(Number(number.toFixed(2)));
    }
    function put(number: var) {
        text = shown(number);
        edited(number);
    }
    function stepBy(steps: int) {
        const number = Number(text.replace(",", "."));
        if (text !== "" && !isNaN(number))
            put(number + steps * step);
    }

    implicitWidth: Theme.px(54)
    implicitHeight: Theme.px(26)
    color: Theme.text
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontSmall
    font.weight: Font.Medium
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    selectByMouse: true
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentText
    validator: RegularExpressionValidator { regularExpression: /-?\d{0,7}([.,]\d{0,2})?/ }

    // The own text stays while the user is at it: "1." is no number yet.
    onValueChanged: if (!activeFocus) text = shown(value)
    Component.onCompleted: text = shown(value)
    onActiveFocusChanged: {
        if (!activeFocus) {
            text = shown(value);
            return;
        }
        if (text === "" && suggestion !== undefined)
            put(suggestion);
        selectAll();
    }
    onTextEdited: {
        if (text === "") {
            edited(undefined);
            return;
        }
        const number = Number(text.replace(",", "."));
        if (!isNaN(number))
            edited(number);
    }
    onAccepted: submitted()
    Keys.onUpPressed: stepBy(1)
    Keys.onDownPressed: stepBy(-1)

    WheelHandler {
        enabled: root.activeFocus
        onWheel: event => root.stepBy(event.angleDelta.y > 0 ? 1 : -1)
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: root.put(undefined)
    }

    T.Label {
        anchors.centerIn: parent
        visible: root.text === ""
        text: root.placeholderText
        color: Theme.textSecondary
        opacity: 0.7
        font: root.font
    }
    background: Rectangle {
        radius: Theme.radiusS
        color: root.hovered ? Theme.controlHover : Theme.control
        border.width: root.activeFocus ? 2 : 0
        border.color: Theme.accent
    }
}
