pragma ComponentBehavior: Bound

import QtQuick
import "../CommonElements"
import "../../Constants"

// Строка скрипта: название, путь к файлу (в БД хранится только он) и
// кнопка запуска.
Rectangle {
    id: scriptDelegate

    // ListView передаёт объект модели в обязательное свойство.
    required property var modelData

    signal runRequested(int scriptId)
    signal removeRequested(int scriptId)
    signal openRequested(int scriptId)

    height: 76
    radius: 8

    color: hoverArea.containsMouse ? Colors.panelHoverColor
                                   : Colors.panelColor
    border.width: 1
    border.color: hoverArea.containsMouse ? Colors.accentColor
                                          : Colors.panelBorderColor

    Behavior on color {
        ColorAnimation { duration: 130 }
    }

    MouseArea {
        id: hoverArea

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor

        // Нажатие по строке (не по кнопкам) открывает отдельную страницу скрипта.
        onClicked: scriptDelegate.openRequested(scriptDelegate.modelData.id)
    }

    Column {
        id: infoColumn

        anchors {
            left: parent.left
            leftMargin: 16
            right: actionRow.left
            rightMargin: 12
            verticalCenter: parent.verticalCenter
        }

        spacing: 3

        Text {
            width: parent.width
            text: scriptDelegate.modelData.name
            color: Colors.primaryTextColor
            font.pixelSize: 12
            font.bold: true
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            text: scriptDelegate.modelData.filePath
            color: Colors.secondaryTextColor
            font.pixelSize: 9
            elide: Text.ElideMiddle
        }

        Text {
            width: parent.width
            visible: text.length > 0
            text: scriptDelegate.modelData.description
            color: Colors.inactiveColor
            font.pixelSize: 9
            elide: Text.ElideRight
        }
    }

    Row {
        id: actionRow

        anchors {
            right: parent.right
            rightMargin: 28
            verticalCenter: parent.verticalCenter
        }

        spacing: 6
        opacity: hoverArea.containsMouse ? 1 : 0.7

        ActionButton {
            width: 88
            height: 26
            compact: true
            text: scriptService.busy ? "Идёт..." : "Запустить"
            enabled: !scriptService.busy
            onClicked: scriptDelegate.runRequested(scriptDelegate.modelData.id)
        }
    }

    Text {
        id: removeButton

        anchors {
            top: parent.top
            topMargin: 5
            right: parent.right
            rightMargin: 8
        }

        text: "×"
        color: removeMouse.containsMouse ? Colors.dangerColor : Colors.secondaryTextColor
        font.pixelSize: 15
        opacity: hoverArea.containsMouse || removeMouse.containsMouse ? 1.0 : 0.35

        Behavior on opacity {
            NumberAnimation { duration: 120 }
        }

        MouseArea {
            id: removeMouse

            anchors.fill: parent
            anchors.margins: -5
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor

            onClicked: scriptDelegate.removeRequested(scriptDelegate.modelData.id)
        }
    }

}
