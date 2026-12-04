pragma ComponentBehavior: Bound

import QtQuick
import "../CommonElements"
import "../../Constants"

// Строка контейнера: имя, образ, движок, состояние и кнопки управления.
Rectangle {
    id: containerDelegate

    // ListView передаёт объект модели в обязательное свойство.
    required property var modelData

    property bool isDocker: modelData.engine === "docker"
    property bool isRunning: modelData.state === "running"

    signal actionRequested(string id, string action)

    height: 62
    color: hoverArea.containsMouse ? Colors.itemHoverColor : "transparent"

    MouseArea {
        id: hoverArea

        anchors.fill: parent
        hoverEnabled: true
    }

    Rectangle {
        id: engineBadge

        width: engineText.width + 16
        height: 16
        radius: 8

        anchors {
            left: parent.left
            leftMargin: 16
            verticalCenter: parent.verticalCenter
        }

        color: containerDelegate.isDocker ? Colors.accentColor
                                          : Colors.warningColor
        opacity: 0.85

        Text {
            id: engineText

            anchors.centerIn: parent
            text: containerDelegate.modelData.engine
            color: Colors.buttonTextColor
            font.pixelSize: 8
            font.bold: true
        }
    }

    Column {
        id: infoColumn

        anchors {
            left: engineBadge.right
            leftMargin: 12
            right: actionRow.left
            rightMargin: 12
            verticalCenter: parent.verticalCenter
        }

        spacing: 3

        Text {
            width: parent.width
            text: containerDelegate.modelData.name
            color: Colors.primaryTextColor
            font.pixelSize: 12
            font.bold: true
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            text: containerDelegate.modelData.image
            color: Colors.secondaryTextColor
            font.pixelSize: 9
            elide: Text.ElideMiddle
        }
    }

    Column {
        id: stateColumn

        width: 140

        anchors {
            right: actionRow.left
            rightMargin: 12
            verticalCenter: parent.verticalCenter
        }

        spacing: 3

        Text {
            width: parent.width
            text: containerDelegate.modelData.state
            color: containerDelegate.isRunning
                   ? Colors.successColor : Colors.secondaryTextColor
            font.pixelSize: 10
            font.bold: containerDelegate.isRunning
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            text: containerDelegate.modelData.status
            color: Colors.secondaryTextColor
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
            width: 62
            height: 26
            compact: true
            text: "Старт"
            enabled: !containerDelegate.isRunning && !containerService.busy
            onClicked: containerDelegate.actionRequested(
                           containerDelegate.modelData.id, "start")
        }

        ActionButton {
            width: 54
            height: 26
            compact: true
            text: "Стоп"
            enabled: containerDelegate.isRunning && !containerService.busy
            onClicked: containerDelegate.actionRequested(
                           containerDelegate.modelData.id, "stop")
        }

        ActionButton {
            width: 72
            height: 26
            compact: true
            text: "Рестарт"
            enabled: containerDelegate.isRunning && !containerService.busy
            onClicked: containerDelegate.actionRequested(
                           containerDelegate.modelData.id, "restart")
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

                onClicked: containerDelegate.actionRequested(
                               containerDelegate.modelData.id, "rm")
            }
        }
    }

    Rectangle {
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        height: 1
        color: Colors.dividerColor
    }
}
