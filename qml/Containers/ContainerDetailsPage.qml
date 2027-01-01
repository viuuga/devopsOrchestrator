pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import "../CommonElements"
import "../Services"
import "../../Constants"

// Отдельная страница контейнера.
//   сверху toolbar с действиями,
//   список всех скриптов, принадлежащих контейнеру,
//   путь каждого скрипта на хосте (уже в БД) и путь ВНУТРИ контейнера,
//   привязка отдельного скрипта с интерактивным вводом пути в контейнере,
//   копирование скрипта в контейнер, если по пути его нет,
//   запуск скрипта внутри контейнера.
Item {
    id: containerDetailsPage

    property string containerId: ""
    property string containerName: ""
    property string engine: ""
    property string image: ""
    property string containerState: ""

    signal backRequested()

    property string activeTab: "scripts" // "scripts" | "files"
    property string runningScriptPath: ""
    property string scriptRunStatus: ""
    property bool scriptRunIsError: false
    property bool scriptRunning: false
    property var containerScriptsList: []
    property int attachScriptId: 0
    property string attachContainerPath: "/workspace/script.sh"
    property string checkRequestId: ""
    property bool scriptExistsInContainer: false
    property string scriptCheckMessage: ""
    property string containerScriptOutput: ""
    property string notificationText: ""
    property bool notificationIsError: false

    function reload() {
        var found = null
        const list = containerService.containers
        for (var i = 0; i < list.length; ++i) {
            if (list[i].id === containerDetailsPage.containerId) {
                found = list[i]
                break
            }
        }
        containerName = found ? found.name : ""
        engine = found ? found.engine : ""
        image = found ? found.image : ""
        containerState = found ? found.state : ""
        reloadScripts()
    }

    function reloadScripts() {
        containerScriptsList = containerService.containerScripts(containerDetailsPage.containerId)
    }

    function notify(text, isError) {
        notificationText = text
        notificationIsError = isError
        notificationTimer.restart()
    }

    function checkCopy(scriptId, hostPath, containerPath) {
        checkRequestId = String(scriptId)
        scriptCheckMessage = "Проверка..."
        scriptExistsInContainer = false
        containerService.checkScriptInContainer(checkRequestId,
                                                containerDetailsPage.containerId,
                                                containerPath)
    }

    onContainerIdChanged: containerDetailsPage.reload()
    Component.onCompleted: containerDetailsPage.reload()

    Connections {
        target: containerService

        function onContainerScriptsChanged() { containerDetailsPage.reloadScripts() }
        function onContainersChanged() { containerDetailsPage.reload() }

        function onScriptExistenceChecked(requestId, exists, message) {
            containerDetailsPage.scriptExistsInContainer = exists
            containerDetailsPage.scriptCheckMessage = message
        }

        function onScriptCopied(success, message) {
            containerDetailsPage.notify(message, !success)
            if (success)
                Qt.callLater(containerDetailsPage.reloadScripts)
        }

        function onContainerScriptStarted(containerPath) {
            containerDetailsPage.runningScriptPath = containerPath
            containerDetailsPage.scriptRunning = true
            containerDetailsPage.scriptRunIsError = false
            containerDetailsPage.scriptRunStatus = "Выполняется: " + containerPath
            containerDetailsPage.containerScriptOutput = ">>> Запуск " + containerPath + "\n"
        }

        function onContainerScriptOutput(stream, chunk) {
            if (stream === "stderr")
                containerDetailsPage.containerScriptOutput += "[stderr] " + chunk
            else
                containerDetailsPage.containerScriptOutput += chunk
            Qt.callLater(function () {
                if (sharedLogFlick.contentHeight > sharedLogFlick.height)
                    sharedLogFlick.contentY = sharedLogFlick.contentHeight - sharedLogFlick.height
            })
        }

        function onContainerScriptFinished(success, message, output) {
            containerDetailsPage.scriptRunning = false
            containerDetailsPage.scriptRunIsError = !success
            containerDetailsPage.scriptRunStatus = message
            if (containerDetailsPage.containerScriptOutput.length === 0 && output.length > 0)
                containerDetailsPage.containerScriptOutput = output
            containerDetailsPage.containerScriptOutput += "\n>>> " + message + "\n"
            containerDetailsPage.notify(message, !success)
            Qt.callLater(function () {
                if (sharedLogFlick.contentHeight > sharedLogFlick.height)
                    sharedLogFlick.contentY = sharedLogFlick.contentHeight - sharedLogFlick.height
            })
        }

        function onLastErrorChanged() {
            if (containerService.lastError.length > 0)
                containerDetailsPage.notify(containerService.lastError, true)
        }
    }

    Timer { id: notificationTimer; interval: 5000; onTriggered: containerDetailsPage.notificationText = "" }

    Item {
        id: toolbar
        anchors { top: parent.top; left: parent.left; right: parent.right; margins: SizeConsts.pageMargin }
        height: 40

        ActionButton {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            height: 34
            text: "← Назад"
            onClicked: containerDetailsPage.backRequested()
        }

        Column {
            anchors.centerIn: parent
            spacing: 1

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: containerDetailsPage.containerName
                color: Colors.primaryTextColor
                font.pixelSize: 16
                font.bold: true
                width: 320
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideMiddle
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: (containerDetailsPage.engine || "") + " · " + (containerDetailsPage.image || "")
                      + " · " + (containerDetailsPage.containerState || "")
                color: Colors.secondaryTextColor
                font.pixelSize: 9
                width: 320
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideMiddle
            }
        }

        Row {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            ActionButton { height: 34; text: "Старт"; enabled: !containerService.busy && containerDetailsPage.containerState !== "running"; onClicked: containerService.containerAction(containerDetailsPage.containerId, "start") }
            ActionButton { height: 34; text: "Стоп"; enabled: !containerService.busy && containerDetailsPage.containerState === "running"; onClicked: containerService.containerAction(containerDetailsPage.containerId, "stop") }
            ActionButton { height: 34; text: "Рестарт"; enabled: !containerService.busy; onClicked: containerService.containerAction(containerDetailsPage.containerId, "restart") }
            ActionButton { height: 34; text: "Обновить"; onClicked: { containerService.refresh(); Qt.callLater(containerDetailsPage.reload) } }
        }
    }

    // Переключатель режимов: «Скрипты» и интерактивное «Файловое дерево».
    Row {
        id: tabBar

        anchors {
            top: toolbar.bottom
            topMargin: 10
            left: parent.left
            leftMargin: SizeConsts.pageMargin
        }
        spacing: 8

        ActionButton {
            compact: true
            primary: containerDetailsPage.activeTab === "scripts"
            text: "Скрипты"
            onClicked: containerDetailsPage.activeTab = "scripts"
        }

        ActionButton {
            compact: true
            primary: containerDetailsPage.activeTab === "files"
            text: "Файловое дерево"
            onClicked: containerDetailsPage.activeTab = "files"
        }
    }

    Flickable {
        id: scriptsTab

        visible: containerDetailsPage.activeTab === "scripts"

        anchors {
            top: tabBar.bottom
            topMargin: 10
            left: parent.left
            right: parent.right
            bottom: sharedLogPanel.visible ? sharedLogPanel.top : parent.bottom
            bottomMargin: sharedLogPanel.visible ? 10 : SizeConsts.pageMargin
            leftMargin: SizeConsts.pageMargin
            rightMargin: SizeConsts.pageMargin
        }
        clip: true
        contentWidth: width - 12
        contentHeight: contentColumn.height
        ScrollBar.vertical: AppScrollBar {}

        Column {
            id: contentColumn
            width: parent.width - 24
            spacing: 12

            // --- Привязать отдельный скрипт ---
            Rectangle {
                width: parent.width
                color: Colors.panelColor
                radius: SizeConsts.panelRadius
                border.width: 1
                border.color: Colors.panelBorderColor
                height: attachColumn.height + 24

                Column {
                    id: attachColumn
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                    spacing: 8

                    Text { text: "Присоединить скрипт к контейнеру"; color: Colors.primaryTextColor; font.pixelSize: 13; font.bold: true }

                    Column {
                        width: parent.width
                        spacing: 12

                        // Список всех скриптов: каждый скрипт — отдельный
                        // блок с основной информацией (имя, хост-путь,
                        // описание, группа). Хост-путь уже в БД filePath.
                        Rectangle {
                            width: parent.width
                            height: 260
                            color: Colors.inputColor
                            radius: 8
                            border.width: 1
                            border.color: Colors.panelBorderColor
                            clip: true

                            ListView {
                                anchors.fill: parent
                                anchors.margins: 8
                                clip: true
                                spacing: 8
                                model: containerService.allScripts
                                ScrollBar.vertical: AppScrollBar {}

                                delegate: Rectangle {
                                    id: scriptCard

                                    required property var modelData

                                    readonly property bool selected:
                                        containerDetailsPage.attachScriptId === modelData.id

                                    width: ListView.view.width - 14
                                    height: 96
                                    radius: 8

                                    color: selected ? Colors.itemSelectedColor
                                         : (scriptCardArea.containsMouse
                                            ? Colors.panelHoverColor
                                            : Colors.inputColor)
                                    border.width: 1
                                    border.color: selected ? Colors.accentColor
                                                           : Colors.panelBorderColor

                                    Behavior on color {
                                        ColorAnimation { duration: 130 }
                                    }

                                    Rectangle {
                                        id: scriptBadge

                                        width: 38
                                        height: 38
                                        radius: 9

                                        anchors {
                                            left: parent.left
                                            leftMargin: 10
                                            verticalCenter: parent.verticalCenter
                                        }

                                        color: scriptCard.selected ? Colors.accentColor
                                                                  : Colors.chipColor
                                        border.width: 1
                                        border.color: Colors.panelBorderColor

                                        Text {
                                            anchors.centerIn: parent
                                            text: ".sh"
                                            color: scriptCard.selected ? Colors.buttonTextColor
                                                                       : Colors.accentColor
                                            font.pixelSize: 10
                                            font.bold: true
                                        }
                                    }

                                    Column {
                                        anchors {
                                            left: scriptBadge.right
                                            leftMargin: 10
                                            right: parent.right
                                            rightMargin: 10
                                            verticalCenter: parent.verticalCenter
                                        }

                                        spacing: 3

                                        Text {
                                            width: parent.width
                                            text: modelData.name || "Скрипт"
                                            color: Colors.primaryTextColor
                                            font.pixelSize: 11
                                            font.bold: true
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            width: parent.width
                                            text: "Хост: " + (modelData.filePath || "—")
                                            color: Colors.secondaryTextColor
                                            font.pixelSize: 9
                                            elide: Text.ElideMiddle
                                        }

                                        Text {
                                            width: parent.width
                                            visible: (modelData.description || "").length > 0
                                            text: modelData.description
                                            color: Colors.inactiveColor
                                            font.pixelSize: 9
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            width: parent.width
                                            text: "Группа №" + (modelData.groupId || 0)
                                                  + (scriptCard.selected ? "  ·  выбран" : "")
                                            color: scriptCard.selected ? Colors.accentColor
                                                                       : Colors.inactiveColor
                                            font.pixelSize: 9
                                        }
                                    }

                                    MouseArea {
                                        id: scriptCardArea

                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            containerDetailsPage.attachScriptId = modelData.id
                                            if (!containerDetailsPage.attachContainerPath || containerDetailsPage.attachContainerPath === "/workspace/script.sh") {
                                                containerDetailsPage.attachContainerPath =
                                                    "/workspace/" + (modelData.name || "script") + ".sh"
                                            }
                                        }
                                    }
                                }
                            }

                            Text {
                                anchors.centerIn: parent
                                visible: containerService.allScripts.length === 0
                                text: "Нет скриптов. Создайте в «Bash-скрипты»."
                                color: Colors.inactiveColor
                                font.pixelSize: 9
                            }
                        }

                        Column {
                            width: parent.width
                            spacing: 6

                            Text {
                                text: containerDetailsPage.attachScriptId > 0
                                      ? "Выбран скрипт id=" + containerDetailsPage.attachScriptId
                                      : "Выберите блок скрипта выше"
                                color: Colors.secondaryTextColor
                                font.pixelSize: 10
                            }

                            // Путь ВНУТРИ контейнера, где скрипт хранится и запускается.
                            // Задаётся интерактивно при присоединении. (Хост-путь уже в БД filePath.)
                            InputField {
                                id: containerPathInput
                                width: parent.width
                                text: containerDetailsPage.attachContainerPath
                                placeholderText: "/workspace/script.sh"
                                onTextChanged: containerDetailsPage.attachContainerPath = text
                            }

                            Row {
                                spacing: 8

                                ActionButton {
                                    height: 30
                                    compact: true
                                    text: "Присоединить"
                                    primary: true
                                    enabled: containerDetailsPage.attachScriptId > 0 && containerPathInput.text.trim().length > 0
                                    onClicked: {
                                        containerService.attachScriptToContainer(
                                            containerDetailsPage.containerId,
                                            containerDetailsPage.attachScriptId,
                                            containerPathInput.text.trim())
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // --- Скрипты контейнера ---
            Text { text: "Скрипты контейнера (" + containerDetailsPage.containerScriptsList.length + ")"; color: Colors.primaryTextColor; font.pixelSize: 13; font.bold: true }

            Repeater {
                model: containerDetailsPage.containerScriptsList

                delegate: Rectangle {
                    required property var modelData
                    width: containerDetailsPage.width - 2 * SizeConsts.pageMargin - 24
                    color: Colors.panelColor
                    radius: SizeConsts.panelRadius
                    border.width: 1
                    border.color: Colors.panelBorderColor
                    height: scriptColumn.height + 24

                    Column {
                        id: scriptColumn
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                        spacing: 6

                        Text { text: modelData.name; color: Colors.primaryTextColor; font.pixelSize: 12; font.bold: true }

                        // Путь на хосте (уже в БД)
                        Text { text: "Хост: " + (modelData.filePath || ""); color: Colors.secondaryTextColor; font.pixelSize: 9; elide: Text.ElideMiddle; width: parent.width }

                        // Путь внутри контейнера (интерактивно при присоединении; редактируемо)
                        Row {
                            width: parent.width
                            spacing: 8

                            Text { text: "В контейнере:"; color: Colors.secondaryTextColor; font.pixelSize: 9; anchors.verticalCenter: parent.verticalCenter }

                            InputField {
                                id: scriptContainerPathInput
                                width: parent.width - 260
                                text: modelData.containerScriptPath || ""
                                placeholderText: "/workspace/script.sh"
                            }

                            ActionButton {
                                height: 28
                                compact: true
                                text: "Сохранить путь"
                                onClicked: containerService.setContainerScriptPath(
                                               containerDetailsPage.containerId,
                                               modelData.id,
                                               scriptContainerPathInput.text.trim())
                            }
                        }

                        Row {
                            spacing: 8

                            ActionButton {
                                height: 28
                                compact: true
                                text: "Проверить в контейнере"
                                enabled: (modelData.containerScriptPath || "").length > 0
                                onClicked: containerDetailsPage.checkCopy(
                                               modelData.id,
                                               modelData.filePath,
                                               modelData.containerScriptPath)
                            }

                            // Если по пути в контейнере скрипта нет — предложить скопировать.
                            ActionButton {
                                height: 28
                                compact: true
                                text: "Скопировать скрипт в контейнер"
                                enabled: (modelData.filePath || "").length > 0 && (modelData.containerScriptPath || "").length > 0
                                onClicked: containerService.copyScriptToContainer(
                                               containerDetailsPage.containerId,
                                               modelData.filePath,
                                               modelData.containerScriptPath)
                            }

                            ActionButton {
                                height: 28
                                compact: true
                                text: "Запустить в контейнере"
                                primary: true
                                enabled: containerDetailsPage.containerState === "running" && (modelData.containerScriptPath || "").length > 0
                                onClicked: containerService.runContainerScript(
                                               containerDetailsPage.containerId,
                                               modelData.containerScriptPath)
                            }

                            ActionButton {
                                height: 28
                                compact: true
                                text: "Отвязать"
                                danger: true
                                onClicked: containerService.detachScriptFromContainer(
                                               containerDetailsPage.containerId, modelData.id)
                            }
                        }

                        Text {
                            width: parent.width
                            visible: containerDetailsPage.scriptCheckMessage.length > 0
                            text: containerDetailsPage.scriptCheckMessage
                                  + (containerDetailsPage.scriptExistsInContainer
                                     ? "" : "  → можно нажать «Скопировать скрипт в контейнер».")
                            color: containerDetailsPage.scriptExistsInContainer ? Colors.successColor : Colors.warningColor
                            font.pixelSize: 9
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }

            Text {
                width: parent.width
                visible: containerDetailsPage.containerScriptsList.length === 0
                text: "У контейнера пока нет присоединённых скриптов."
                color: Colors.inactiveColor
                font.pixelSize: 10
            }
        }
    }

    // Интерактивный обозреватель файлового дерева контейнера.
    ContainerFileExplorer {
        id: fileExplorer

        visible: containerDetailsPage.activeTab === "files"

        anchors {
            top: tabBar.bottom
            topMargin: 10
            left: parent.left
            right: parent.right
            bottom: sharedLogPanel.visible ? sharedLogPanel.top : parent.bottom
            bottomMargin: sharedLogPanel.visible ? 10 : SizeConsts.pageMargin
            leftMargin: SizeConsts.pageMargin
            rightMargin: SizeConsts.pageMargin
        }

        containerId: containerDetailsPage.containerId
        containerRunning: containerDetailsPage.containerState === "running"

        onRunScriptRequested: function (containerPath) {
            containerService.runContainerScript(containerDetailsPage.containerId, containerPath)
        }
        onNotifyRequested: function (message, isError) {
            containerDetailsPage.notify(message, isError)
        }
    }

    // Общий журнал потоковых логов запуска скрипта в контейнере (виден на обеих вкладках).
    Rectangle {
        id: sharedLogPanel

        visible: containerDetailsPage.scriptRunning
                 || containerDetailsPage.containerScriptOutput.length > 0

        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            leftMargin: SizeConsts.pageMargin
            rightMargin: SizeConsts.pageMargin
            bottomMargin: SizeConsts.pageMargin
        }
        height: 190
        color: Colors.panelColor
        radius: SizeConsts.panelRadius
        border.width: 1
        border.color: containerDetailsPage.scriptRunIsError
                      ? Colors.dangerColor
                      : Colors.panelBorderColor
        clip: true

        Item {
            id: sharedLogHeader

            anchors {
                top: parent.top
                left: parent.left
                right: parent.right
            }
            height: 34

            Text {
                anchors {
                    left: parent.left
                    leftMargin: 12
                    right: clearLogBtn.left
                    rightMargin: 8
                    verticalCenter: parent.verticalCenter
                }
                text: containerDetailsPage.scriptRunStatus.length > 0
                      ? ("Логи скрипта · " + containerDetailsPage.scriptRunStatus)
                      : "Логи скрипта"
                color: containerDetailsPage.scriptRunIsError
                       ? Colors.dangerColor
                       : (containerDetailsPage.scriptRunning
                          ? Colors.accentColor
                          : Colors.primaryTextColor)
                font.pixelSize: 11
                font.bold: true
                elide: Text.ElideRight
            }

            ActionButton {
                id: clearLogBtn

                anchors {
                    right: parent.right
                    rightMargin: 8
                    verticalCenter: parent.verticalCenter
                }
                compact: true
                height: 24
                text: "Очистить"
                enabled: !containerDetailsPage.scriptRunning
                onClicked: {
                    containerDetailsPage.containerScriptOutput = ""
                    containerDetailsPage.scriptRunStatus = ""
                    containerDetailsPage.scriptRunIsError = false
                }
            }
        }

        Rectangle {
            id: sharedLogDivider

            anchors {
                top: sharedLogHeader.bottom
                left: parent.left
                right: parent.right
            }
            height: 1
            color: Colors.panelBorderColor
        }

        Flickable {
            id: sharedLogFlick

            anchors {
                top: sharedLogDivider.bottom
                left: parent.left
                right: parent.right
                bottom: parent.bottom
                margins: 8
            }
            clip: true
            contentWidth: width - 14
            contentHeight: Math.max(height, sharedLogText.contentHeight)
            ScrollBar.vertical: AppScrollBar {}

            TextEdit {
                id: sharedLogText

                width: sharedLogFlick.width - 14
                readOnly: true
                selectByMouse: true
                text: containerDetailsPage.containerScriptOutput
                color: Colors.primaryTextColor
                selectionColor: Colors.accentColor
                selectedTextColor: Colors.buttonTextColor
                font.family: "monospace"
                font.pixelSize: 11
                wrapMode: TextEdit.Wrap
            }
        }
    }

    NotificationBanner {
        id: notification
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: SizeConsts.pageMargin + 8 }
        width: Math.min(720, containerDetailsPage.width - 64)
        text: containerDetailsPage.notificationText
        isError: containerDetailsPage.notificationIsError
        onDismissed: containerDetailsPage.notificationText = ""
    }
}
