pragma ComponentBehavior: Bound

import QtQuick
import "../CommonElements"
import "../../Constants"

// Создание контейнера Docker/Podman.
//
// Порядок:
//   1) выбрать образ из списка всех image ИЛИ скачать image с Docker Hub;
//   2) необязательно ввести Dockerfile для модификации (+ каталог сборки);
//   3) ввести имя контейнера;
//   4) создать.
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
        color: "#A0000000"
        MouseArea { anchors.fill: parent; onClicked: dialog.cancelled() }
    }

    Rectangle {
        id: card
        width: 640
        height: 560
        anchors.centerIn: parent
        radius: SizeConsts.panelRadius
        color: Colors.panelColor
        border.width: 1
        border.color: Colors.panelBorderColor
        clip: true

        MouseArea { anchors.fill: parent }

        Column {
            id: contentColumn
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 20 }
            spacing: 10

            Text {
                text: "Создать контейнер"
                color: Colors.primaryTextColor
                font.pixelSize: 15
                font.bold: true
            }

            // Движок
            Row {
                spacing: 8
                ActionButton { height: 30; compact: true; text: "docker"; primary: dialog.engine === "docker"; onClicked: dialog.engine = "docker" }
                ActionButton { height: 30; compact: true; text: "podman"; primary: dialog.engine === "podman"; onClicked: dialog.engine = "podman" }
            }

            // Образ
            Text { text: "Образ"; color: Colors.secondaryTextColor; font.pixelSize: 10; font.bold: true }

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

            // Список всех image
            Rectangle {
                width: parent.width
                height: 150
                color: Colors.inputColor
                radius: 8
                border.width: 1
                border.color: Colors.panelBorderColor
                clip: true

                Text {
                    anchors { top: parent.top; left: parent.left; right: parent.right; margins: 10 }
                    visible: containerService.images.length === 0
                    text: "Нет загруженных образов. Введите image и нажмите «Скачать image» "
                          + "с Docker Hub, либо установите image вручную (docker pull / podman pull)."
                    color: Colors.inactiveColor
                    font.pixelSize: 9
                    wrapMode: Text.Wrap
                }

                ListView {
                    anchors.fill: parent
                    anchors.margins: 6
                    clip: true
                    model: containerService.images

                    delegate: Rectangle {
                        required property var modelData
                        width: ListView.view.width
                        height: 28
                        color: "transparent"

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.margins: 6
                            text: (modelData.engine ? modelData.engine + " · " : "")
                                  + (modelData.image || modelData.name || "")
                                  + (modelData.tag ? "" : "")
                            color: Colors.primaryTextColor
                            font.pixelSize: 10
                            elide: Text.ElideMiddle
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                imageInput.text = modelData.image || modelData.name || ""
                                if (modelData.engine)
                                    dialog.engine = modelData.engine
                            }
                        }
                    }
                }
            }

            // Обновить список image
            Row {
                width: parent.width
                layoutDirection: Qt.RightToLeft
                ActionButton { height: 28; compact: true; text: "Обновить образы"; onClicked: dialog.refreshImagesRequested() }
            }

            // Необязательная модификация через Dockerfile
            Text { text: "Dockerfile для модификации (необязательно)"; color: Colors.secondaryTextColor; font.pixelSize: 10; font.bold: true }

            InputField {
                id: dockerfileInput
                width: parent.width
                placeholderText: "/путь/к/Dockerfile"
            }

            InputField {
                id: buildContextInput
                width: parent.width
                placeholderText: "Каталог сборки (по умолчанию — каталог Dockerfile)"
            }

            // Имя контейнера
            Text { text: "Имя контейнера"; color: Colors.secondaryTextColor; font.pixelSize: 10; font.bold: true }

            InputField {
                id: nameInput
                width: parent.width
                placeholderText: "my-container"
            }

            Text {
                id: errorLabel
                width: parent.width
                visible: text.length > 0
                text: dialog.errorText
                color: Colors.dangerColor
                font.pixelSize: 10
                wrapMode: Text.Wrap
            }

            Row {
                width: parent.width
                layoutDirection: Qt.RightToLeft
                spacing: 8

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

                ActionButton { text: "Отмена"; onClicked: dialog.cancelled() }
            }
        }
    }
}
