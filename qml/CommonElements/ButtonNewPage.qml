pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

// Кнопка «новая страница/действие» в едином стиле.
Rectangle {
    id: control

    property string text: ""

    signal clicked()

    implicitWidth: label.implicitWidth + 24
    implicitHeight: 34
    radius: 8

    color: mouseArea.containsMouse ? Qt.lighter(Colors.buttonColor, 1.14)
                                   : Colors.buttonColor
    border.width: 1
    border.color: mouseArea.containsMouse ? Colors.accentColor
                                          : Colors.panelBorderColor

    Behavior on color {
        ColorAnimation { duration: 140 }
    }

    Text {
        id: label

        anchors.centerIn: parent
        text: control.text
        color: Colors.primaryTextColor
        font.pixelSize: 12
    }

    MouseArea {
        id: mouseArea

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: control.clicked()
    }
}
