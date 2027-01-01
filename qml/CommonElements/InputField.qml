pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

// Поле ввода: рамка, плейсхолдер, подсветка фокуса.
Rectangle {
    id: field

    property alias text: input.text
    property alias echoMode: input.echoMode
    property string placeholderText: ""

    signal accepted()

    readonly property bool hasText: input.text.length > 0
    readonly property bool focused: input.activeFocus

    function forceActiveFocus() {
        input.forceActiveFocus()
    }

    implicitHeight: 34

    color: Colors.inputColor
    radius: 8
    border.width: 1
    border.color: input.activeFocus ? Colors.accentColor : Colors.panelBorderColor

    Behavior on border.color {
        ColorAnimation { duration: 140 }
    }

    TextInput {
        id: input

        anchors {
            left: parent.left
            leftMargin: 12
            right: parent.right
            rightMargin: 12
            verticalCenter: parent.verticalCenter
        }

        color: Colors.primaryTextColor
        selectionColor: Colors.accentColor
        selectedTextColor: Colors.buttonTextColor
        font.pixelSize: 12
        clip: true
        onAccepted: field.accepted()
    }

    Text {
        anchors {
            left: input.left
            right: input.right
            verticalCenter: parent.verticalCenter
        }

        text: field.placeholderText
        visible: input.text.length === 0 && !input.activeFocus
        color: Colors.secondaryTextColor
        font.pixelSize: 12
        elide: Text.ElideRight
    }
}
