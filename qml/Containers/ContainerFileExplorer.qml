pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import "../CommonElements"
import "../../Constants"

// Интерактивный обозреватель файловой системы контейнера:
// навигация по каталогам, создание/удаление/редактирование файлов и папок,
// запуск bash-скриптов.
Item {
    id: explorer

    property string containerId: ""
    property bool containerRunning: false
    property string currentPath: "/"
    property var entries: []
    property string selectedFilePath: ""
    property string editorStatus: ""
    property bool editorDirty: false
    property string listError: ""
    property string createMode: "" // "" | "file" | "dir"

    signal runScriptRequested(string containerPath)
    signal notifyRequested(string message, bool isError)

    function formatSize(bytes) {
        if (bytes < 1024)
            return bytes + " Б"
        if (bytes < 1024 * 1024)
            return (bytes / 1024).toFixed(1) + " КБ"
        return (bytes / (1024 * 1024)).toFixed(1) + " МБ"
    }

    function parentPath(path) {
        if (!path || path === "/")
            return "/"
        var idx = path.lastIndexOf("/")
        if (idx <= 0)
            return "/"
        return path.slice(0, idx)
    }

    function joinPath(dir, name) {
        if (dir === "/")
            return "/" + name
        return dir + "/" + name
    }

    function navigate(path) {
        if (!containerId || containerId.length === 0)
            return
        var target = (path || "/").trim()
        if (target.length === 0)
            target = "/"
        if (!target.startsWith("/"))
            target = "/" + target
        pathInput.text = target
        listError = ""
        containerService.listDirectory(containerId, target)
    }

    function reload() {
        navigate(currentPath)
    }

    function submitCreate() {
        var name = newNameInput.text.trim()
        if (name.length === 0 || name.indexOf("/") !== -1) {
            notifyRequested("Укажите корректное имя без символа /.", true)
            return
        }
        var target = joinPath(currentPath, name)
        if (createMode === "dir") {
            containerService.createDirectoryInContainer(containerId, target)
        } else if (createMode === "file") {
            var initial = name.toLowerCase().endsWith(".sh")
                          ? "#!/usr/bin/env bash\nset -e\n\n"
                          : ""
            containerService.writeFileInContainer(containerId, target, initial)
            selectedFilePath = target
            editorArea.text = initial
            editorDirty = false
        }
        createMode = ""
        newNameInput.text = ""
    }

    onContainerIdChanged: {
        currentPath = "/"
        entries = []
        selectedFilePath = ""
        editorArea.text = ""
        editorDirty = false
        listError = ""
        createMode = ""
        if (visible && containerId.length > 0 && containerRunning)
            navigate("/")
    }

    onVisibleChanged: {
        if (visible && containerId.length > 0 && entries.length === 0 && containerRunning)
            navigate(currentPath)
    }

    Connections {
        target: containerService

        function onDirectoryListed(success, path, list, error) {
            if (!success) {
                explorer.listError = error
                explorer.entries = []
                return
            }
            explorer.listError = ""
            explorer.currentPath = path
            pathInput.text = path
            explorer.entries = list
        }

        function onFileRead(success, filePath, content, error) {
            if (!success) {
                explorer.notifyRequested(error, true)
                return
            }
            explorer.selectedFilePath = filePath
            editorArea.text = content
            explorer.editorDirty = false
            explorer.editorStatus = "Открыт: " + filePath
        }

        function onFileWritten(success, filePath, error) {
            if (!success) {
                explorer.notifyRequested(error, true)
                return
            }
            explorer.editorDirty = false
            explorer.editorStatus = "Сохранено: " + filePath
            explorer.notifyRequested("Файл сохранён: " + filePath, false)
            explorer.reload()
        }

        function onEntryCreated(success, path, error) {
            if (!success) {
                explorer.notifyRequested(error, true)
                return
            }
            explorer.notifyRequested("Создан каталог: " + path, false)
            explorer.reload()
        }

        function onEntryDeleted(success, path, error) {
            if (!success) {
                explorer.notifyRequested(error, true)
                return
            }
            if (explorer.selectedFilePath === path
                    || explorer.selectedFilePath.startsWith(path + "/")) {
                explorer.selectedFilePath = ""
                editorArea.text = ""
                explorer.editorDirty = false
            }
            explorer.notifyRequested("Удалено: " + path, false)
            explorer.reload()
        }
    }

    // Панель пути и действий.
    Rectangle {
        id: pathBar

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
        }
        height: 48
        radius: SizeConsts.panelRadius
        color: Colors.panelColor
        border.width: 1
        border.color: Colors.panelBorderColor

        Row {
            anchors {
                fill: parent
                leftMargin: 10
                rightMargin: 10
            }
            spacing: 6

            ActionButton {
                compact: true
                text: "/"
                anchors.verticalCenter: parent.verticalCenter
                enabled: explorer.containerRunning
                onClicked: explorer.navigate("/")
            }

            ActionButton {
                compact: true
                text: "↑"
                anchors.verticalCenter: parent.verticalCenter
                enabled: explorer.containerRunning && explorer.currentPath !== "/"
                onClicked: explorer.navigate(explorer.parentPath(explorer.currentPath))
            }

            InputField {
                id: pathInput

                width: Math.max(120, parent.width - 390)
                height: 30
                anchors.verticalCenter: parent.verticalCenter
                text: "/"
                placeholderText: "/путь/в/контейнере"
                onAccepted: explorer.navigate(text)
            }

            ActionButton {
                compact: true
                text: "Перейти"
                anchors.verticalCenter: parent.verticalCenter
                enabled: explorer.containerRunning
                onClicked: explorer.navigate(pathInput.text)
            }

            ActionButton {
                compact: true
                text: "Обновить"
                anchors.verticalCenter: parent.verticalCenter
                enabled: explorer.containerRunning
                onClicked: explorer.reload()
            }

            ActionButton {
                compact: true
                primary: explorer.createMode === "file"
                text: "+ Файл"
                anchors.verticalCenter: parent.verticalCenter
                enabled: explorer.containerRunning
                onClicked: {
                    explorer.createMode = explorer.createMode === "file" ? "" : "file"
                    if (explorer.createMode.length > 0) {
                        newNameInput.text = ""
                        newNameInput.forceActiveFocus()
                    }
                }
            }

            ActionButton {
                compact: true
                primary: explorer.createMode === "dir"
                text: "+ Папка"
                anchors.verticalCenter: parent.verticalCenter
                enabled: explorer.containerRunning
                onClicked: {
                    explorer.createMode = explorer.createMode === "dir" ? "" : "dir"
                    if (explorer.createMode.length > 0) {
                        newNameInput.text = ""
                        newNameInput.forceActiveFocus()
                    }
                }
            }
        }
    }

    // Встроенная строка создания нового файла или папки.
    Rectangle {
        id: createBar

        anchors {
            top: pathBar.bottom
            topMargin: 8
            left: parent.left
            right: parent.right
        }
        visible: explorer.createMode.length > 0
        height: visible ? 44 : 0
        radius: 8
        color: Colors.panelColor
        border.width: 1
        border.color: Colors.accentColor

        Row {
            anchors {
                fill: parent
                leftMargin: 12
                rightMargin: 12
            }
            spacing: 8

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: explorer.createMode === "dir" ? "Новая папка:" : "Новый файл:"
                color: Colors.primaryTextColor
                font.pixelSize: 11
                font.bold: true
            }

            InputField {
                id: newNameInput

                width: Math.max(120, parent.width - 280)
                height: 28
                anchors.verticalCenter: parent.verticalCenter
                placeholderText: explorer.createMode === "dir" ? "logs" : "script.sh"
                onAccepted: explorer.submitCreate()
            }

            ActionButton {
                compact: true
                primary: true
                anchors.verticalCenter: parent.verticalCenter
                text: "Создать"
                onClicked: explorer.submitCreate()
            }

            ActionButton {
                compact: true
                anchors.verticalCenter: parent.verticalCenter
                text: "Отмена"
                onClicked: explorer.createMode = ""
            }
        }
    }

    // Основная двухколоночная область: список файлов слева, редактор справа.
    Item {
        id: splitArea

        anchors {
            top: createBar.visible ? createBar.bottom : pathBar.bottom
            topMargin: 8
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        // Левая панель: дерево/список каталога.
        Rectangle {
            id: listPanel

            anchors {
                top: parent.top
                left: parent.left
                bottom: parent.bottom
            }
            width: Math.max(260, parent.width * 0.44)
            radius: SizeConsts.panelRadius
            color: Colors.panelColor
            border.width: 1
            border.color: Colors.panelBorderColor
            clip: true

            ListView {
                id: entriesList

                anchors {
                    fill: parent
                    margins: 8
                }
                clip: true
                spacing: 6
                model: explorer.entries
                ScrollBar.vertical: AppScrollBar {}

                delegate: Rectangle {
                    id: entryRow

                    required property var modelData
                    readonly property bool isDir: modelData.isDir === true
                    readonly property bool isScript: modelData.isScript === true
                    readonly property bool isSelected: !isDir
                                                       && explorer.selectedFilePath === modelData.fullPath

                    width: ListView.view.width - 14
                    height: 44
                    radius: 8
                    color: {
                        if (isSelected)
                            return Colors.itemSelectedColor
                        if (entryMouse.containsMouse)
                            return Colors.panelHoverColor
                        return Colors.inputColor
                    }
                    border.width: 1
                    border.color: isSelected
                                  ? Colors.accentColor
                                  : (entryMouse.containsMouse ? Colors.accentColor
                                                              : Colors.panelBorderColor)

                    MouseArea {
                        id: entryMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (entryRow.isDir) {
                                explorer.navigate(entryRow.modelData.fullPath)
                            } else {
                                containerService.readFileInContainer(
                                    explorer.containerId, entryRow.modelData.fullPath)
                            }
                        }
                    }

                    Rectangle {
                        id: typeBadge

                        anchors {
                            left: parent.left
                            leftMargin: 10
                            verticalCenter: parent.verticalCenter
                        }
                        width: 28
                        height: 20
                        radius: 4
                        color: entryRow.isDir
                               ? Qt.alpha(Colors.accentColor, 0.2)
                               : (entryRow.isScript
                                  ? Qt.alpha(Colors.successColor, 0.2)
                                  : Colors.chipColor)

                        Text {
                            anchors.centerIn: parent
                            text: entryRow.isDir ? "DIR" : (entryRow.isScript ? "SH" : "TXT")
                            color: entryRow.isDir
                                   ? Colors.accentColor
                                   : (entryRow.isScript
                                      ? Colors.successColor
                                      : Colors.secondaryTextColor)
                            font.pixelSize: 8
                            font.bold: true
                        }
                    }

                    Column {
                        anchors {
                            left: typeBadge.right
                            leftMargin: 8
                            right: runBtn.visible ? runBtn.left : parent.right
                            rightMargin: runBtn.visible ? 8 : 28
                            verticalCenter: parent.verticalCenter
                        }
                        spacing: 1

                        Text {
                            width: parent.width
                            text: entryRow.modelData.name
                            color: Colors.primaryTextColor
                            font.pixelSize: 11
                            font.bold: entryRow.isDir || entryRow.isSelected
                            elide: Text.ElideRight
                        }

                        Text {
                            width: parent.width
                            text: entryRow.isDir
                                  ? "каталог"
                                  : explorer.formatSize(entryRow.modelData.size || 0)
                            color: Colors.secondaryTextColor
                            font.pixelSize: 9
                        }
                    }

                    ActionButton {
                        id: runBtn

                        visible: entryRow.isScript
                        compact: true
                        primary: true
                        text: "Запуск"
                        anchors {
                            right: parent.right
                            rightMargin: 28
                            verticalCenter: parent.verticalCenter
                        }
                        onClicked: explorer.runScriptRequested(entryRow.modelData.fullPath)
                    }

                    Text {
                        anchors {
                            top: parent.top
                            topMargin: 4
                            right: parent.right
                            rightMargin: 8
                        }
                        text: "×"
                        color: delMouse.containsMouse
                               ? Colors.dangerColor
                               : Colors.secondaryTextColor
                        font.pixelSize: 14
                        opacity: entryMouse.containsMouse || delMouse.containsMouse ? 1.0 : 0.35

                        MouseArea {
                            id: delMouse

                            anchors.fill: parent
                            anchors.margins: -5
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: function (mouse) {
                                mouse.accepted = true
                                containerService.deleteEntryInContainer(
                                    explorer.containerId, entryRow.modelData.fullPath)
                            }
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                width: parent.width - 28
                visible: explorer.entries.length === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                color: explorer.listError.length > 0
                       ? Colors.dangerColor
                       : Colors.secondaryTextColor
                font.pixelSize: 11
                text: {
                    if (!explorer.containerRunning)
                        return "Контейнер остановлен.\nЗапустите его, чтобы просматривать файлы."
                    if (explorer.listError.length > 0)
                        return explorer.listError
                    return "Каталог пуст."
                }
            }
        }

        // Правая панель: редактор выбранного файла.
        Rectangle {
            id: editorPanel

            anchors {
                top: parent.top
                left: listPanel.right
                leftMargin: 10
                right: parent.right
                bottom: parent.bottom
            }
            radius: SizeConsts.panelRadius
            color: Colors.panelColor
            border.width: 1
            border.color: Colors.panelBorderColor
            clip: true

            Item {
                id: editorHeader

                anchors {
                    top: parent.top
                    left: parent.left
                    right: parent.right
                }
                height: 44

                Text {
                    anchors {
                        left: parent.left
                        leftMargin: 12
                        right: editorButtons.left
                        rightMargin: 8
                        verticalCenter: parent.verticalCenter
                    }
                    text: explorer.selectedFilePath.length > 0
                          ? (explorer.selectedFilePath + (explorer.editorDirty ? " *" : ""))
                          : "Выберите файл для просмотра или редактирования"
                    color: explorer.selectedFilePath.length > 0
                           ? Colors.primaryTextColor
                           : Colors.secondaryTextColor
                    font.pixelSize: 11
                    font.bold: explorer.selectedFilePath.length > 0
                    elide: Text.ElideMiddle
                }

                Row {
                    id: editorButtons

                    anchors {
                        right: parent.right
                        rightMargin: 10
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: 6

                    ActionButton {
                        compact: true
                        visible: explorer.selectedFilePath.toLowerCase().endsWith(".sh")
                        text: "Запустить"
                        onClicked: explorer.runScriptRequested(explorer.selectedFilePath)
                    }

                    ActionButton {
                        compact: true
                        primary: true
                        visible: explorer.selectedFilePath.length > 0
                        text: "Сохранить"
                        onClicked: {
                            containerService.writeFileInContainer(
                                explorer.containerId,
                                explorer.selectedFilePath,
                                editorArea.text)
                        }
                    }
                }
            }

            Rectangle {
                id: editorDivider

                anchors {
                    top: editorHeader.bottom
                    left: parent.left
                    right: parent.right
                }
                height: 1
                color: Colors.panelBorderColor
            }

            Flickable {
                id: editorFlick

                anchors {
                    top: editorDivider.bottom
                    left: parent.left
                    right: parent.right
                    bottom: parent.bottom
                    margins: 8
                }
                visible: explorer.selectedFilePath.length > 0
                clip: true
                flickableDirection: Flickable.VerticalFlick
                contentWidth: width - 12
                contentHeight: Math.max(height, editorArea.contentHeight + 12)
                ScrollBar.vertical: AppScrollBar {}

                TextEdit {
                    id: editorArea

                    width: editorFlick.width - 14
                    height: Math.max(editorFlick.height, editorArea.contentHeight + 12)
                    color: Colors.primaryTextColor
                    selectionColor: Colors.accentColor
                    selectedTextColor: Colors.buttonTextColor
                    font.family: "monospace"
                    font.pixelSize: 11
                    wrapMode: TextEdit.Wrap
                    selectByMouse: true
                    onTextChanged: explorer.editorDirty = true
                }
            }

            Text {
                anchors.centerIn: parent
                width: parent.width - 36
                visible: explorer.selectedFilePath.length === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                color: Colors.secondaryTextColor
                font.pixelSize: 11
                text: "Нажмите на файл в списке слева, чтобы открыть его содержимое.\nПоддерживаются создание, изменение, удаление файлов и папок и запуск .sh-скриптов."
            }
        }
    }
}
