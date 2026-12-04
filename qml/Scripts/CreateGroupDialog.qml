pragma ComponentBehavior: Bound

import QtQuick
import "../CommonElements"
import "../../Constants"

// Модальное окно создания группы: название и каталог, из которого
// запускаются скрипты группы.
Item {
    id: dialog

    signal accepted(string name, string workDirectory, string description)
    signal cancelled()

    visible: false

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
        color: "#A0000000"

        MouseArea {
            anchors.fill: parent
            onClicked: dialog.cancelled()
        }
    }

    Rectangle {
        id: card

        width: 460
        height: contentColumn.height + 40
        anchors.centerIn: parent
        radius: SizeConsts.panelRadius
        color: Colors.panelColor
        border.width: 1
        border.color: Colors.panelBorderColor

        // Клики по карточке не должны закрывать окно.
        MouseArea {
            anchors.fill: parent
        }

        Column {
            id: contentColumn

            anchors {
                left: parent.left
                right: parent.right
                top: parent.top
                margins: 20
            }

            spacing: 10

            Text {
                width: parent.width
                text: "Новая группа скриптов"
                color: Colors.primaryTextColor
                font.pixelSize: 15
                font.bold: true
            }

            Text {
                width: parent.width
                text: "Название"
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                font.bold: true
            }

            InputField {
                id: nameInput

                width: parent.width
                placeholderText: "Например: бэкапы"
            }

            Text {
                width: parent.width
                text: "Каталог запуска"
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                font.bold: true
            }

            InputField {
                id: directoryInput

                width: parent.width
                placeholderText: "/home/user/project"
            }

            Text {
                width: parent.width
                text: "Скрипты группы выполняются bash'ем из этого каталога."
                color: Colors.inactiveColor
                font.pixelSize: 9
                wrapMode: Text.Wrap
            }

            Text {
                width: parent.width
                text: "Описание (необязательно)"
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                font.bold: true
            }

            InputField {
                id: descriptionInput

                width: parent.width
                placeholderText: "Комментарий для истории"
            }

            Text {
                id: errorLabel

                width: parent.width
                visible: text.length > 0
                text: ""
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
                    enabled: nameInput.text.trim().length > 0

                    onClicked: dialog.accepted(nameInput.text, directoryInput.text,
                                               descriptionInput.text)
                }

                ActionButton {
                    text: "Отмена"
                    onClicked: dialog.cancelled()
                }
            }
        }
    }
}
