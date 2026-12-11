pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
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
    property var scriptLogsModel: []
    property int selectedLogId: 0
    property string selectedLogText: ""

    signal backRequested()

    function reloadLogs(autoSelectLatest) {
        scriptLogsModel = scriptService.scriptLogs(scriptDetailsPage.scriptId)
        if (scriptLogsModel.length === 0) {
            selectedLogId = 0
            selectedLogText = ""
            return
        }
        if (autoSelectLatest || selectedLogId <= 0) {
            const first = scriptLogsModel[0]
            selectedLogId = first.id
            selectedLogText = scriptService.readLogFile(first.logPath)
        }
    }

    function reload() {
        const info = scriptService.scriptInfo(scriptDetailsPage.scriptId)
        scriptName = info.name || ""
        scriptFilePath = info.filePath || ""
        workingDirectory = info.workingDirectory || ""
        bodyInput.text = scriptService.scriptBody(scriptDetailsPage.scriptId)
        scriptService.setActiveScript(scriptDetailsPage.scriptId)
        reloadLogs(true)
    }

    function notify(text, isError) {
        notificationText = text
        notificationIsError = isError
        notificationTimer.restart()
    }

    property string notificationText: ""
    property bool notificationIsError: false

    onScriptIdChanged: {
        argsInput.text = ""
        selectedLogId = 0
        selectedLogText = ""
        scriptDetailsPage.reload()
    }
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

        function onScriptLogsChanged(changedScriptId) {
            if (changedScriptId === scriptDetailsPage.scriptId)
                scriptDetailsPage.reloadLogs(true)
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
                onClicked: scriptService.runScript(scriptDetailsPage.scriptId, argsInput.text)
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

    // Поле ввода аргументов запуска скрипта.
    Row {
        id: argsBar

        anchors {
            top: toolbar.bottom
            topMargin: 10
            left: parent.left
            right: parent.right
            leftMargin: SizeConsts.pageMargin
            rightMargin: SizeConsts.pageMargin
        }
        height: 34
        spacing: 10

        Text {
            id: argsLabel
            text: "Аргументы:"
            color: Colors.secondaryTextColor
            font.pixelSize: 12
            font.weight: Font.Medium
            anchors.verticalCenter: parent.verticalCenter
        }

        InputField {
            id: argsInput

            width: parent.width - argsLabel.width - parent.spacing
            anchors.verticalCenter: parent.verticalCenter
            placeholderText: "Аргументы командной строки (например: --env prod \"my value\")"
            onAccepted: {
                if (scriptDetailsPage.scriptId > 0 && !scriptService.busy)
                    scriptService.runScript(scriptDetailsPage.scriptId, argsInput.text)
            }
        }
    }

    Row {
        id: content

        anchors {
            top: argsBar.bottom
            topMargin: 10
            left: parent.left
            right: parent.right
            leftMargin: SizeConsts.pageMargin
            rightMargin: SizeConsts.pageMargin
        }
        height: Math.max(200, (scriptDetailsPage.height - argsBar.y - argsBar.height - SizeConsts.pageMargin - 22) * 0.56)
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
                    contentWidth: width - 12
                    contentHeight: Math.max(height, bodyInput.height + 8)
                    ScrollBar.vertical: AppScrollBar {}

                    TextEdit {
                        id: bodyInput
                        width: bodyFlickable.width - 12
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
                    contentWidth: width - 12
                    contentHeight: Math.max(height, logOutput.height + 8)
                    ScrollBar.vertical: AppScrollBar {}

                    Text {
                        id: logOutput
                        width: logFlickable.width - 12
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

    // Нижняя панель: история сохранённых логов (один запуск — один лог).
    Rectangle {
        id: historyPanel

        anchors {
            top: content.bottom
            topMargin: 12
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            leftMargin: SizeConsts.pageMargin
            rightMargin: SizeConsts.pageMargin
            bottomMargin: SizeConsts.pageMargin
        }

        color: Colors.panelColor
        radius: SizeConsts.panelRadius
        border.width: 1
        border.color: Colors.panelBorderColor
        clip: true

        Item {
            id: historyHeader
            anchors { top: parent.top; left: parent.left; right: parent.right }
            height: 36

            Text {
                anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
                text: "История логов (" + scriptDetailsPage.scriptLogsModel.length + ")"
                color: Colors.secondaryTextColor
                font.pixelSize: 11
                font.bold: true
            }

            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: 1
                color: Colors.dividerColor
            }
        }

        Row {
            anchors {
                top: historyHeader.bottom
                left: parent.left
                right: parent.right
                bottom: parent.bottom
                margins: 10
            }
            spacing: 10

            // Список запусков слева.
            Rectangle {
                width: 280
                height: parent.height
                color: Colors.inputColor
                radius: 8
                border.width: 1
                border.color: Colors.panelBorderColor
                clip: true

                Text {
                    anchors.centerIn: parent
                    width: parent.width - 20
                    horizontalAlignment: Text.AlignHCenter
                    visible: scriptDetailsPage.scriptLogsModel.length === 0
                    text: "Запусков пока не было."
                    color: Colors.inactiveColor
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                }

                ListView {
                    anchors.fill: parent
                    anchors.margins: 6
                    clip: true
                    spacing: 6
                    model: scriptDetailsPage.scriptLogsModel
                    ScrollBar.vertical: AppScrollBar {}

                    delegate: Rectangle {
                        id: logRow

                        required property var modelData
                        readonly property bool selected:
                            scriptDetailsPage.selectedLogId === modelData.id

                        width: ListView.view.width - 12
                        height: 44
                        radius: 6
                        color: selected ? Colors.itemSelectedColor
                                        : (logRowArea.containsMouse ? Colors.panelHoverColor : Colors.panelColor)
                        border.width: 1
                        border.color: selected ? Colors.accentColor : Colors.panelBorderColor

                        Column {
                            anchors {
                                left: parent.left
                                right: parent.right
                                verticalCenter: parent.verticalCenter
                                margins: 8
                            }
                            spacing: 2

                            Text {
                                width: parent.width
                                text: modelData.timeText || "Запуск"
                                color: Colors.primaryTextColor
                                font.pixelSize: 11
                                font.weight: logRow.selected ? Font.DemiBold : Font.Medium
                                elide: Text.ElideRight
                            }

                            Text {
                                width: parent.width
                                text: {
                                    var p = String(modelData.logPath || "")
                                    var idx = p.lastIndexOf("/")
                                    return idx >= 0 ? p.substring(idx + 1) : p
                                }
                                color: Colors.secondaryTextColor
                                font.family: "monospace"
                                font.pixelSize: 9
                                elide: Text.ElideMiddle
                            }
                        }

                        MouseArea {
                            id: logRowArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                scriptDetailsPage.selectedLogId = logRow.modelData.id
                                scriptDetailsPage.selectedLogText =
                                    scriptService.readLogFile(logRow.modelData.logPath)
                            }
                        }
                    }
                }
            }

            // Содержимое выбранного лога справа.
            Rectangle {
                width: parent.width - 280 - parent.spacing
                height: parent.height
                color: Colors.inputColor
                radius: 8
                border.width: 1
                border.color: Colors.panelBorderColor
                clip: true

                Flickable {
                    id: historyLogFlickable
                    anchors.fill: parent
                    anchors.margins: 8
                    clip: true
                    flickableDirection: Flickable.VerticalFlick
                    contentWidth: width - 12
                    contentHeight: Math.max(height, historyLogText.height + 8)
                    ScrollBar.vertical: AppScrollBar {}

                    Text {
                        id: historyLogText
                        width: historyLogFlickable.width - 12
                        text: scriptDetailsPage.selectedLogText.length > 0
                              ? scriptDetailsPage.selectedLogText
                              : "Выберите запуск слева для просмотра лога."
                        color: scriptDetailsPage.selectedLogText.length > 0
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
