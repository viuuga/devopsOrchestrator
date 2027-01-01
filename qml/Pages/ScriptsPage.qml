pragma ComponentBehavior: Bound

import QtQuick
import "../CommonElements"
import "../Services"
import "../Scripts"
import "../../Constants"

// Страница управления bash-скриптами: группы слева, скрипты выбранной
// группы справа, создание группы и скрипта, запуск.
Item {
    id: scriptsPage

    property string notificationText: ""
    property bool notificationIsError: false

    signal homeRequested()
    signal openScriptRequested(int scriptId)

    function showNotification(text, isError) {
        if (!text)
            return
        notificationText = text
        notificationIsError = isError
        notificationTimer.restart()
    }

    onVisibleChanged: {
        if (visible)
            scriptService.refresh()
    }

    Connections {
        target: scriptService

        function onLastErrorChanged() {
            if (scriptService.lastError.length > 0)
                scriptsPage.showNotification(scriptService.lastError, true)
        }

        function onScriptFinished(name, exitCode, output, success) {
            var message = success
                          ? "Скрипт «" + name + "» выполнен"
                          : "Скрипт «" + name + "» завершился с ошибкой (код "
                            + exitCode + ")"
            if (output.length > 0) {
                var trimmed = output.length > 400
                              ? output.substring(0, 400) + "…"
                              : output
                message += "\n" + trimmed
            }
            scriptsPage.showNotification(message, !success)
        }

        function onDatabaseChanged() {
            // Без БД данные неподтверждены — сбрасываем выбор группы.
            if (!scriptService.databaseAvailable)
                scriptService.selectedGroupId = 0
        }
    }

    Timer {
        id: notificationTimer

        interval: 6000
        onTriggered: scriptsPage.notificationText = ""
    }

    Item {
        id: toolbar

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            margins: SizeConsts.pageMargin
        }

        height: 40

        ActionButton {
            id: homeButton

            anchors {
                left: parent.left
                verticalCenter: parent.verticalCenter
            }

            height: 34
            text: "← Главная"
            onClicked: scriptsPage.homeRequested()
        }

        Column {
            anchors {
                left: homeButton.right
                leftMargin: 12
                verticalCenter: parent.verticalCenter
            }

            spacing: 2

            Text {
                text: "Bash-скрипты"
                color: Colors.primaryTextColor
                font.pixelSize: 20
                font.bold: true
            }

            Text {
                text: scriptService.groups.length + " групп · "
                      + (scriptService.databaseAvailable
                         ? "данные из SQLite"
                         : "нет подключения к SQLite")
                color: scriptService.databaseAvailable
                       ? Colors.secondaryTextColor
                       : Colors.warningColor
                font.pixelSize: 10
            }
        }

        Row {
            anchors {
                right: parent.right
                verticalCenter: parent.verticalCenter
            }

            spacing: 8

            ActionButton {
                height: 34
                text: "Обновить"
                enabled: !scriptService.busy
                onClicked: scriptService.refresh()
            }

            ActionButton {
                height: 34
                text: "Новая группа"
                onClicked: createGroupDialog.open()
            }

            ActionButton {
                height: 34
                text: "Новый скрипт"
                primary: true
                enabled: scriptService.selectedGroupId > 0 && !scriptService.busy

                onClicked: createScriptDialog.open(scriptService.selectedGroupName)
            }
        }
    }

    Row {
        id: content

        anchors {
            top: toolbar.bottom
            topMargin: 12
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            leftMargin: SizeConsts.pageMargin
            rightMargin: SizeConsts.pageMargin
            bottomMargin: SizeConsts.pageMargin
        }

        spacing: 12

        GroupListPanel {
            id: groupPanel

            width: 320
            height: parent.height
            selectedGroupId: scriptService.selectedGroupId

            onGroupSelected: function (groupId) {
                scriptService.selectedGroupId = groupId
            }

            onCreateRequested: createGroupDialog.open()

            onRemoveRequested: function (groupId) {
                scriptService.removeGroup(groupId)
            }
        }

        ScriptListPanel {
            id: scriptPanel

            width: parent.width - groupPanel.width - content.spacing
            height: parent.height

            onRunRequested: function (scriptId) {
                scriptService.runScript(scriptId)
            }

            onRemoveRequested: function (scriptId) {
                scriptService.removeScript(scriptId)
            }

            onOpenRequested: function (scriptId) {
                scriptsPage.openScriptRequested(scriptId)
            }
        }
    }

    NotificationBanner {
        id: notification

        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: SizeConsts.pageMargin + 8
        }

        width: Math.min(720, scriptsPage.width - 64)
        text: scriptsPage.notificationText
        isError: scriptsPage.notificationIsError
        onDismissed: scriptsPage.notificationText = ""
    }

    CreateGroupDialog {
        id: createGroupDialog

        anchors.fill: parent
        z: 50

        onAccepted: function (name, workDirectory, description) {
            if (scriptService.createGroup(name, workDirectory, description)) {
                createGroupDialog.close()
                scriptsPage.showNotification("Группа «" + name + "» создана", false)
            } else {
                createGroupDialog.showError(scriptService.lastError)
            }
        }

        onCancelled: createGroupDialog.close()
    }

    CreateScriptDialog {
        id: createScriptDialog

        anchors.fill: parent
        z: 50

        onAccepted: function (name, body, description) {
            if (scriptService.createScript(scriptService.selectedGroupId, name,
                                           body, description)) {
                createScriptDialog.close()
                scriptsPage.showNotification("Скрипт «" + name + "» сохранён: "
                                             + scriptService.scriptDirectory, false)
            } else {
                createScriptDialog.showError(scriptService.lastError)
            }
        }

        onCancelled: createScriptDialog.close()
    }
}
