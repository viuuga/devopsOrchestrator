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

    color: hoverArea.containsMouse ? Qt.lighter(Colors.panelColor, 1.14)
                                   : Colors.chipColor
    border.width: 1
    border.color: hoverArea.containsMouse ? Colors.panelBorderColor
                                          : Colors.dividerColor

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
            rightMargin: 16
            verticalCenter: parent.verticalCenter
        }

        spacing: 6
        opacity: hoverArea.containsMouse ? 1 : 0.55

        ActionButton {
            width: 88
            height: 26
            compact: true
            text: scriptService.busy ? "Идёт..." : "Запустить"
            enabled: !scriptService.busy
            onClicked: scriptDelegate.runRequested(scriptDelegate.modelData.id)
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "×"
            color: Colors.dangerColor
            font.pixelSize: 16
            visible: hoverArea.containsMouse

            MouseArea {
                anchors.fill: parent
                anchors.margins: -6
                cursorShape: Qt.PointingHandCursor

                onClicked: scriptDelegate.removeRequested(scriptDelegate.modelData.id)
            }
        }
    }

}
