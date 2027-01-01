pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import "../CommonElements"
import "../../Constants"

// Создание контейнера Docker/Podman (Stitch Dark & Light).
Item {
    id: dialog

    property string errorText: ""
    property string engine: "docker"

    signal createRequested(string engine, string image, string name,
                           string dockerfilePath, string buildContext)
    signal pullRequested(string engine, string image)
    signal refreshImagesRequested()
    signal cancelled()

    visible: false

    Shortcut {
        sequence: "Escape"
        enabled: dialog.visible
        onActivated: dialog.cancelled()
    }

    function open() {
        errorText = ""
        visible = true
        Qt.callLater(function () { dialog.refreshImagesRequested() })
    }

    function close() {
        visible = false
    }

    function showError(message) {
        errorText = message
    }

    Rectangle {
        anchors.fill: parent
        color: Colors.overlayColor
        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            preventStealing: true
            onWheel: function (wheel) { wheel.accepted = true }
            onClicked: dialog.cancelled()
        }
    }

    Rectangle {
        id: card

        width: 660
        height: mainCol.implicitHeight
        anchors.centerIn: parent
        radius: SizeConsts.panelRadius
        color: Colors.panelColor
        border.width: 1
        border.color: Colors.panelBorderColor
        clip: true

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            preventStealing: true
            onWheel: function (wheel) { wheel.accepted = true }
        }

        Column {
            id: mainCol

            width: parent.width

            // Шапка.
            Item {
                width: parent.width
                height: 54

                Text {
                    anchors {
                        left: parent.left
                        leftMargin: 20
                        verticalCenter: parent.verticalCenter
                    }
                    text: "Создать контейнер"
                    color: Colors.primaryTextColor
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }

                Rectangle {
                    width: 28
                    height: 28
                    radius: 6
                    anchors {
                        right: parent.right
                        rightMargin: 14
                        verticalCenter: parent.verticalCenter
                    }
                    color: closeMouse.containsMouse ? Colors.panelHoverColor : "transparent"

                    Text {
                        anchors.centerIn: parent
                        text: "×"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 18
                    }

                    MouseArea {
                        id: closeMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: dialog.cancelled()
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

            // Тело формы.
            Column {
                width: parent.width
                padding: 20
                spacing: 12

                // Движок + обновить образы.
                Item {
                    width: parent.width - 40
                    height: 30

                    Row {
                        anchors {
                            left: parent.left
                            verticalCenter: parent.verticalCenter
                        }
                        spacing: 8
                        ActionButton { height: 30; compact: true; text: "docker"; primary: dialog.engine === "docker"; onClicked: dialog.engine = "docker" }
                        ActionButton { height: 30; compact: true; text: "podman"; primary: dialog.engine === "podman"; onClicked: dialog.engine = "podman" }
                    }

                    ActionButton {
                        anchors {
                            right: parent.right
                            verticalCenter: parent.verticalCenter
                        }
                        height: 28
                        compact: true
                        text: "Обновить образы"
                        onClicked: dialog.refreshImagesRequested()
                    }
                }

                // Образ
                Column {
                    width: parent.width - 40
                    spacing: 6

                    Text {
                        text: "Образ"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    Row {
                        width: parent.width
                        spacing: 8

                        InputField {
                            id: imageInput
                            width: parent.width - pullButton.width - parent.spacing
                            placeholderText: "nginx:latest или docker.io/library/nginx"
                        }

                        ActionButton {
                            id: pullButton
                            height: 34
                            text: "Скачать image"
                            enabled: imageInput.text.trim().length > 0
                            onClicked: {
                                dialog.errorText = ""
                                dialog.pullRequested(dialog.engine, imageInput.text.trim())
                            }
                        }
                    }
                }

                // Список всех image
                Rectangle {
                    width: parent.width - 40
                    height: 200
                    color: Colors.inputColor
                    radius: 8
                    border.width: 1
                    border.color: Colors.panelBorderColor
                    clip: true

                    Text {
                        anchors { top: parent.top; left: parent.left; right: parent.right; margins: 12 }
                        visible: containerService.images.length === 0
                        text: "Нет загруженных образов. Введите image и нажмите «Скачать image» "
                              + "с Docker Hub, либо установите image вручную (docker pull / podman pull)."
                        color: Colors.inactiveColor
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }

                    ListView {
                        anchors.fill: parent
                        anchors.margins: 6
                        clip: true
                        spacing: 6
                        model: containerService.images
                        ScrollBar.vertical: AppScrollBar {}

                        delegate: Rectangle {
                            id: imageCard

                            required property var modelData

                            readonly property string imageName:
                                modelData.image || modelData.name || ""

                            width: ListView.view.width - 14
                            height: 54
                            radius: 8

                            color: imageCardArea.containsMouse
                                   ? Colors.panelHoverColor
                                   : Colors.panelColor
                            border.width: 1
                            border.color: imageCardArea.containsMouse ? Colors.accentColor
                                                                      : Colors.panelBorderColor

                            Behavior on color {
                                ColorAnimation { duration: 120 }
                            }

                            Row {
                                anchors {
                                    fill: parent
                                    margins: 8
                                }

                                spacing: 10

                                Rectangle {
                                    width: 34
                                    height: 34
                                    radius: 8
                                    color: Colors.chipColor
                                    border.width: 1
                                    border.color: Colors.panelBorderColor
                                    anchors.verticalCenter: parent.verticalCenter

                                    Text {
                                        anchors.centerIn: parent
                                        text: modelData.engine === "podman" ? "P" : "D"
                                        color: Colors.chipTextColor
                                        font.pixelSize: 12
                                        font.bold: true
                                    }
                                }

                                Column {
                                    width: parent.width - 44
                                    spacing: 2
                                    anchors.verticalCenter: parent.verticalCenter

                                    Text {
                                        width: parent.width
                                        text: imageCard.imageName || "Образ"
                                        color: Colors.primaryTextColor
                                        font.family: "monospace"
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        elide: Text.ElideMiddle
                                    }

                                    Text {
                                        width: parent.width
                                        text: {
                                            var parts = []
                                            if (modelData.engine)
                                                parts.push(modelData.engine)
                                            if (modelData.repository && modelData.repository !== "<none>")
                                                parts.push(modelData.repository)
                                            if (modelData.tag && modelData.tag !== "<none>")
                                                parts.push(modelData.tag)
                                            if (modelData.id)
                                                parts.push(String(modelData.id).substring(0, 12))
                                            return parts.length > 0 ? parts.join("  ·  ") : "нет метаданных"
                                        }
                                        color: Colors.secondaryTextColor
                                        font.pixelSize: 10
                                        elide: Text.ElideMiddle
                                    }
                                }
                            }

                            MouseArea {
                                id: imageCardArea

                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    imageInput.text = imageCard.imageName
                                    if (modelData.engine)
                                        dialog.engine = modelData.engine
                                }
                            }
                        }
                    }
                }

                // Необязательная модификация через Dockerfile
                Column {
                    width: parent.width - 40
                    spacing: 6

                    Text {
                        text: "Dockerfile для модификации (необязательно)"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    Row {
                        width: parent.width
                        spacing: 8

                        InputField {
                            id: dockerfileInput
                            width: parent.width - browseDockerfileBtn.width - parent.spacing
                            placeholderText: "/путь/к/Dockerfile"
                        }

                        ActionButton {
                            id: browseDockerfileBtn
                            height: 34
                            text: "Обзор…"
                            onClicked: dockerfileDialog.open()
                        }
                    }

                    Row {
                        width: parent.width
                        spacing: 8

                        InputField {
                            id: buildContextInput
                            width: parent.width - browseContextBtn.width - parent.spacing
                            placeholderText: "Каталог сборки (по умолчанию — каталог Dockerfile)"
                        }

                        ActionButton {
                            id: browseContextBtn
                            height: 34
                            text: "Обзор…"
                            onClicked: buildContextDialog.open()
                        }
                    }

                    FileDialog {
                        id: dockerfileDialog
                        title: "Выберите Dockerfile"
                        nameFilters: ["Dockerfile (*Dockerfile*)", "All files (*)"]
                        onAccepted: {
                            var path = decodeURIComponent(String(dockerfileDialog.selectedFile).replace(/^file:\/\//, ""))
                            if (path.length > 0)
                                dockerfileInput.text = path
                        }
                    }

                    FolderDialog {
                        id: buildContextDialog
                        title: "Выберите каталог сборки"
                        onAccepted: {
                            var path = decodeURIComponent(String(buildContextDialog.selectedFolder).replace(/^file:\/\//, ""))
                            if (path.length > 0)
                                buildContextInput.text = path
                        }
                    }
                }

                // Имя контейнера
                Column {
                    width: parent.width - 40
                    spacing: 6

                    Text {
                        text: "Имя контейнера"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    InputField {
                        id: nameInput
                        width: parent.width
                        placeholderText: "my-container"
                    }
                }

                Rectangle {
                    width: parent.width - 40
                    height: errorLabel.implicitHeight + 16
                    radius: 8
                    color: Colors.dangerBgColor
                    border.width: 1
                    border.color: Colors.dangerColor
                    visible: dialog.errorText.length > 0

                    Text {
                        id: errorLabel
                        anchors {
                            left: parent.left
                            right: parent.right
                            verticalCenter: parent.verticalCenter
                            margins: 10
                        }
                        text: dialog.errorText
                        color: Colors.dangerColor
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                    }
                }
            }

            // Футер.
            Item {
                width: parent.width
                height: 58

                Rectangle {
                    anchors {
                        left: parent.left
                        right: parent.right
                        top: parent.top
                    }
                    height: 1
                    color: Colors.dividerColor
                }

                Row {
                    anchors {
                        right: parent.right
                        rightMargin: 20
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: 8

                    ActionButton { text: "Отмена"; onClicked: dialog.cancelled() }

                    ActionButton {
                        text: "Создать"
                        primary: true
                        enabled: imageInput.text.trim().length > 0 && nameInput.text.trim().length > 0
                        onClicked: {
                            dialog.errorText = ""
                            dialog.createRequested(dialog.engine,
                                                   imageInput.text.trim(),
                                                   nameInput.text.trim(),
                                                   dockerfileInput.text.trim(),
                                                   buildContextInput.text.trim())
                        }
                    }
                }
            }
        }
    }
}
