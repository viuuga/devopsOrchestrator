pragma ComponentBehavior: Bound

import QtQuick
import "../CommonElements"
import "../Services"
import "../../Constants"

// Отдельная страница скрипта:
//   сверху toolbar с действиями,
//   слева тело скрипта (редактируемое, прокручиваемое),
//   справа логи запуска в реальном времени (scriptService.scriptOutput).
Item {
    id: scriptDetailsPage

    property int scriptId: 0
    property string scriptName: ""
    property string scriptFilePath: ""
    property string workingDirectory: ""

    signal backRequested()

    function reload() {
        const info = scriptService.scriptInfo(scriptDetailsPage.scriptId)
        scriptName = info.name || ""
        scriptFilePath = info.filePath || ""
        workingDirectory = info.workingDirectory || ""
        bodyInput.text = scriptService.scriptBody(scriptDetailsPage.scriptId)
    }

    function notify(text, isError) {
        notificationText = text
        notificationIsError = isError
        notificationTimer.restart()
    }

    property string notificationText: ""
    property bool notificationIsError: false

    onScriptIdChanged: scriptDetailsPage.reload()
    Component.onCompleted: scriptDetailsPage.reload()

    Connections {
        target: scriptService

        function onScriptLogReceived(stream, chunk) {
            // scriptService.scriptOutput уже наполняется; прокручиваем вниз.
            Qt.callLater(function () { logFlickable.contentY = Math.max(0, logFlickable.contentHeight - logFlickable.height) })
        }

        function onScriptFinished(name, exitCode, output, success) {
            scriptDetailsPage.notify(
                success ? "Скрипт «" + name + "» выполнен"
                        : "Скрипт «" + name + "» завершился с ошибкой (код " + exitCode + ")",
                !success)
        }

        function onLastErrorChanged() {
            if (scriptService.lastError.length > 0)
                scriptDetailsPage.notify(scriptService.lastError, true)
        }
    }

    Timer {
        id: notificationTimer
        interval: 5000
        onTriggered: scriptDetailsPage.notificationText = ""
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

        Row {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            ActionButton {
                height: 34
                text: "← Назад"
                onClicked: scriptDetailsPage.backRequested()
            }

            ActionButton {
                height: 34
                text: "Обновить"
                enabled: !scriptService.busy
                onClicked: {
                    scriptService.refresh()
                    Qt.callLater(scriptDetailsPage.reload)
                }
            }
        }

        Column {
            anchors.centerIn: parent
            spacing: 1

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: scriptDetailsPage.scriptName
                color: Colors.primaryTextColor
                font.pixelSize: 16
                font.bold: true
                elide: Text.ElideMiddle
                width: 320
                horizontalAlignment: Text.AlignHCenter
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: scriptDetailsPage.scriptFilePath
                color: Colors.secondaryTextColor
                font.pixelSize: 9
                elide: Text.ElideMiddle
                width: 320
                horizontalAlignment: Text.AlignHCenter
            }
        }

        Row {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            ActionButton {
                height: 34
                text: scriptService.busy ? "Идёт..." : "▶ Запустить"
                primary: true
                enabled: scriptDetailsPage.scriptId > 0 && !scriptService.busy
                onClicked: scriptService.runScript(scriptDetailsPage.scriptId)
            }

            ActionButton {
                height: 34
                text: "⏹ Стоп"
                enabled: scriptService.busy
                onClicked: scriptService.stopScript()
            }

            ActionButton {
                height: 34
                text: "💾 Сохранить"
                onClicked: {
                    if (scriptService.saveScriptBody(scriptDetailsPage.scriptId, bodyInput.text))
                        scriptDetailsPage.notify("Сохранено", false)
                    else
                        scriptDetailsPage.notify(scriptService.lastError, true)
                }
            }

            ActionButton {
                height: 34
                text: "Очистить лог"
                onClicked: scriptService.clearScriptOutput()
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

        // Левая панель: тело скрипта.
        Rectangle {
            id: bodyPanel

            width: (content.width - content.spacing) / 2
            height: content.height
            color: Colors.panelColor
            radius: SizeConsts.panelRadius
            border.width: 1
            border.color: Colors.panelBorderColor
            clip: true

            Text {
                id: bodyLabel
                anchors { top: parent.top; left: parent.left; right: parent.right; margins: 12 }
                text: "Тело скрипта"
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                font.bold: true
            }

            Rectangle {
                anchors {
                    top: bodyLabel.bottom
                    topMargin: 8
                    left: parent.left
                    right: parent.right
                    bottom: parent.bottom
                    margins: 10
                }
                color: Colors.inputColor
                radius: 8
                border.width: 1
                border.color: bodyInput.activeFocus ? Colors.accentColor : Colors.panelBorderColor
                clip: true

                Flickable {
                    id: bodyFlickable
                    anchors.fill: parent
                    anchors.margins: 8
                    clip: true
                    flickableDirection: Flickable.VerticalFlick
                    contentWidth: width
                    contentHeight: Math.max(height, bodyInput.height + 8)

                    TextEdit {
                        id: bodyInput
                        width: bodyFlickable.width
                        height: Math.max(bodyFlickable.height, bodyInput.contentHeight + 4)
                        color: Colors.primaryTextColor
                        selectionColor: Colors.accentColor
                        selectedTextColor: Colors.buttonTextColor
                        font.family: "monospace"
                        font.pixelSize: 11
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        clip: true
                    }
                }
            }
        }

        // Правая панель: логи запуска в реальном времени.
        Rectangle {
            id: logPanel

            width: (content.width - content.spacing) / 2
            height: content.height
            color: Colors.panelColor
            radius: SizeConsts.panelRadius
            border.width: 1
            border.color: Colors.panelBorderColor
            clip: true

            Text {
                id: logLabel
                anchors { top: parent.top; left: parent.left; right: parent.right; margins: 12 }
                text: scriptService.busy ? "Лог запуска (в реальном времени)..." : "Лог запуска"
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                font.bold: true
            }

            Rectangle {
                anchors {
                    top: logLabel.bottom
                    topMargin: 8
                    left: parent.left
                    right: parent.right
                    bottom: parent.bottom
                    margins: 10
                }
                color: Colors.inputColor
                radius: 8
                border.width: 1
                border.color: Colors.panelBorderColor
                clip: true

                Flickable {
                    id: logFlickable
                    anchors.fill: parent
                    anchors.margins: 8
                    clip: true
                    flickableDirection: Flickable.VerticalFlick
                    contentWidth: width
                    contentHeight: Math.max(height, logOutput.height + 8)

                    Text {
                        id: logOutput
                        width: logFlickable.width
                        text: scriptService.scriptOutput.length > 0
                              ? scriptService.scriptOutput
                              : "Вывода пока нет. Нажмите «Запустить»."
                        color: scriptService.scriptOutput.length > 0
                               ? Colors.primaryTextColor : Colors.inactiveColor
                        font.family: "monospace"
                        font.pixelSize: 10
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }

    NotificationBanner {
        id: notification
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: SizeConsts.pageMargin + 8 }
        width: Math.min(720, scriptDetailsPage.width - 64)
        text: scriptDetailsPage.notificationText
        isError: scriptDetailsPage.notificationIsError
        onDismissed: scriptDetailsPage.notificationText = ""
    }
}
