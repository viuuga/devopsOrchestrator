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
    signal openRequested(string id)
    signal attachScriptGroupRequested(string id, int groupId)
    signal detachScriptGroupRequested(string id, int groupId)

    // Группы bash-скриптов, привязанные к контейнеру (из БД).
    readonly property var attachedGroups: modelData.scriptGroups || []

    function isAttached(groupId) {
        for (var i = 0; i < attachedGroups.length; ++i)
            if (attachedGroups[i].id === groupId)
                return true
        return false
    }

    height: 76 + scriptsRowHeight

    readonly property int scriptsRowHeight: 46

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

        // Нажатие по карточке (не по кнопкам) открывает отдельную страницу контейнера.
        onClicked: containerDelegate.openRequested(containerDelegate.modelData.id)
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
            right: stateColumn.left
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
            rightMargin: 28
            verticalCenter: parent.verticalCenter
        }

        spacing: 6
        opacity: hoverArea.containsMouse ? 1 : 0.7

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

            onClicked: containerDelegate.actionRequested(
                           containerDelegate.modelData.id, "rm")
        }
    }

    // Привязка групп bash-скриптов к контейнеру.
    Flow {
        id: scriptsFlow

        anchors {
            left: parent.left
            leftMargin: 16
            right: parent.right
            rightMargin: 16
            bottom: parent.bottom
            bottomMargin: 5
        }

        spacing: 6

        Text {
            text: "Скрипты:"
            color: Colors.secondaryTextColor
            font.pixelSize: 9
        }

        Repeater {
            model: containerService.scriptGroups

            delegate: Rectangle {
                id: scriptGroupCard

                required property var modelData

                width: 172
                height: 42
                radius: 8

                property bool attached:
                    containerDelegate.isAttached(scriptGroupCard.modelData.id)

                color: scriptGroupCard.attached ? Colors.itemSelectedColor
                                : Colors.inputColor
                border.width: 1
                border.color: scriptGroupCard.attached ? Colors.accentColor
                                       : Colors.panelBorderColor

                Behavior on color {
                    ColorAnimation { duration: 130 }
                }

                Column {
                    anchors {
                        fill: parent
                        margins: 7
                    }

                    spacing: 2

                    Text {
                        width: parent.width
                        text: (scriptGroupCard.modelData.name || "Группа")
                              + (scriptGroupCard.attached ? "   ×" : "   +")
                        color: Colors.primaryTextColor
                        font.pixelSize: 10
                        font.bold: scriptGroupCard.attached
                        elide: Text.ElideRight
                    }

                    Text {
                        width: parent.width
                        text: (scriptGroupCard.modelData.workDirectory && scriptGroupCard.modelData.workDirectory.length > 0)
                              ? scriptGroupCard.modelData.workDirectory
                              : "каталог запуска не задан"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 8
                        elide: Text.ElideMiddle
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    enabled: !containerService.busy

                    onClicked: {
                        if (scriptGroupCard.attached)
                            containerDelegate.detachScriptGroupRequested(
                                containerDelegate.modelData.id, scriptGroupCard.modelData.id)
                        else
                            containerDelegate.attachScriptGroupRequested(
                                containerDelegate.modelData.id, scriptGroupCard.modelData.id)
                    }
                }
            }
        }

        Text {
            visible: containerService.scriptGroups.length === 0
            text: "нет групп (создайте в «Bash-скрипты»)"
            color: Colors.inactiveColor
            font.pixelSize: 9
        }
    }

}