pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import "../CommonElements"
import "../../Constants"

// Модальное окно создания группы скриптов (Stitch Dark & Light).
Item {
    id: dialog

    signal accepted(string name, string workDirectory, string description)
    signal cancelled()

    visible: false

    Shortcut {
        sequence: "Escape"
        enabled: dialog.visible
        onActivated: dialog.cancelled()
    }

    function open() {
        nameInput.text = ""
        directoryInput.text = scriptService.scriptDirectory
        descriptionInput.text = ""
        errorLabel.text = ""
        visible = true
        nameInput.forceActiveFocus()
    }

    function close() {
        visible = false
    }

    function showError(message) {
        errorLabel.text = message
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

        width: 480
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
                    text: "Новая группа скриптов"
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

            // Поля формы.
            Column {
                width: parent.width
                padding: 20
                spacing: 14

                Column {
                    width: parent.width - 40
                    spacing: 6

                    Text {
                        text: "Название"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    InputField {
                        id: nameInput
                        width: parent.width
                        placeholderText: "Например: бэкапы"
                    }
                }

                Column {
                    width: parent.width - 40
                    spacing: 6

                    Text {
                        text: "Каталог запуска"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    Row {
                        width: parent.width
                        spacing: 8

                        InputField {
                            id: directoryInput
                            width: parent.width - browseDirButton.width - parent.spacing
                            placeholderText: "/home/user/project"
                        }

                        ActionButton {
                            id: browseDirButton
                            height: 34
                            text: "Обзор…"
                            onClicked: {
                                if (directoryInput.text.trim().length > 0)
                                    folderDialog.currentFolder = "file://" + directoryInput.text.trim()
                                folderDialog.open()
                            }
                        }
                    }

                    FolderDialog {
                        id: folderDialog
                        title: "Выберите каталог запуска"
                        onAccepted: {
                            var path = decodeURIComponent(String(folderDialog.selectedFolder).replace(/^file:\/\//, ""))
                            if (path.length > 0)
                                directoryInput.text = path
                        }
                    }

                    Text {
                        width: parent.width
                        text: "Скрипты группы выполняются bash'ем из этого каталога."
                        color: Colors.inactiveColor
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }
                }

                Column {
                    width: parent.width - 40
                    spacing: 6

                    Text {
                        text: "Описание (необязательно)"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    InputField {
                        id: descriptionInput
                        width: parent.width
                        placeholderText: "Комментарий для истории"
                    }
                }

                Rectangle {
                    width: parent.width - 40
                    height: errorLabel.implicitHeight + 16
                    radius: 8
                    color: Colors.dangerBgColor
                    border.width: 1
                    border.color: Colors.dangerColor
                    visible: errorLabel.text.length > 0

                    Text {
                        id: errorLabel
                        anchors {
                            left: parent.left
                            right: parent.right
                            verticalCenter: parent.verticalCenter
                            margins: 10
                        }
                        text: ""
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

                    ActionButton {
                        text: "Отмена"
                        onClicked: dialog.cancelled()
                    }

                    ActionButton {
                        text: "Создать"
                        primary: true
                        enabled: nameInput.text.trim().length > 0
                        onClicked: dialog.accepted(nameInput.text.trim(),
                                                   directoryInput.text.trim(),
                                                   descriptionInput.text.trim())
                    }
                }
            }
        }
    }
}
