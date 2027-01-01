pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

Rectangle {
    id: searchField

    property alias text: input.text
    property string placeholderText: ""

    signal accepted()

    readonly property bool hasText: input.text.length > 0

    function forceActiveFocus() {
        input.forceActiveFocus()
    }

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
            right: searchField.hasText ? clearButton.left : parent.right
            rightMargin: searchField.hasText ? 8 : 12
            verticalCenter: parent.verticalCenter
        }

        color: Colors.primaryTextColor
        selectionColor: Colors.accentColor
        selectedTextColor: Colors.buttonTextColor
        font.pixelSize: 12
        clip: true
        onAccepted: searchField.accepted()
    }

    Text {
        anchors {
            left: input.left
            right: input.right
            verticalCenter: parent.verticalCenter
        }

        text: searchField.placeholderText
        visible: input.text.length === 0 && !input.activeFocus
        color: Colors.secondaryTextColor
        font.pixelSize: 12
        elide: Text.ElideRight
    }

    Item {
        id: clearButton

        anchors {
            right: parent.right
            rightMargin: 8
            verticalCenter: parent.verticalCenter
        }

        width: 18
        height: 18
        visible: searchField.hasText

        Text {
            anchors.centerIn: parent
            text: "×"
            color: Colors.secondaryTextColor
            font.pixelSize: 16
        }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: input.text = ""
        }
    }
}
