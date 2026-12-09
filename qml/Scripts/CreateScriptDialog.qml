pragma ComponentBehavior: Bound

import QtQuick
import "../CommonElements"
import "../../Constants"

// Модальное окно создания скрипта: название и тело запроса.
//
// Тело сохраняется файлом в каталоге проекта; в PostgreSQL записывается
// только путь к нему (панель скриптов показывает этот путь).
Item {
    id: dialog

    property string groupName: ""

    signal accepted(string name, string body, string description)
    signal cancelled()

    visible: false

    function open(groupName) {
        dialog.groupName = groupName
        nameInput.text = ""
        bodyInput.text = ""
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

        width: 560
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
                text: "Новый bash-скрипт"
                color: Colors.primaryTextColor
                font.pixelSize: 15
                font.bold: true
            }

            Text {
                width: parent.width
                text: "Группа: " + (dialog.groupName.length > 0 ? dialog.groupName : "—")
                color: Colors.secondaryTextColor
                font.pixelSize: 10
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
                placeholderText: "Например: бэкап базы"
            }

            Text {
                width: parent.width
                text: "Тело скрипта"
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                font.bold: true
            }

            Rectangle {
                id: bodyBox

                width: parent.width
                height: 220
                radius: 8
                color: Colors.inputColor
                border.width: 1
                border.color: bodyInput.activeFocus ? Colors.accentColor
                                                     : Colors.panelBorderColor
                clip: true

                // Прокручиваемое поле ввода тела скрипта: не ограничено 8 строками.
                Flickable {
                    id: bodyFlickable

                    anchors {
                        fill: parent
                        margins: 10
                    }

                    clip: true
                    flickableDirection: Flickable.VerticalFlick
                    contentWidth: width
                    contentHeight: Math.max(height, bodyInput.height + 4)

                    TextEdit {
                        id: bodyInput

                        width: bodyFlickable.width
                        height: Math.max(bodyFlickable.height,
                                         bodyInput.contentHeight + 4)

                        color: Colors.primaryTextColor
                        selectionColor: Colors.accentColor
                        selectedTextColor: Colors.buttonTextColor
                        font.family: "monospace"
                        font.pixelSize: 11
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        clip: true
                    }

                    // Простая вертикальная полоса прокрутки.
                    Rectangle {
                        width: 4
                        radius: 2
                        color: Colors.panelBorderColor
                        opacity: bodyFlickable.contentHeight > bodyFlickable.height
                                 ? 0.8 : 0

                        anchors {
                            right: parent.right
                            rightMargin: -8
                        }

                        height: bodyFlickable.height
                                 * (bodyFlickable.height
                                    / Math.max(bodyFlickable.contentHeight, 1))
                        y: bodyFlickable.contentY
                            * (bodyFlickable.height
                               / Math.max(bodyFlickable.contentHeight, 1))
                    }
                }

                Text {
                    anchors {
                        left: parent.left
                        top: parent.top
                        margins: 12
                    }

                    visible: bodyInput.text.length === 0 && !bodyInput.activeFocus
                    text: "#!/bin/bash\nset -e\n\n# тело запроса"
                    color: Colors.inactiveColor
                    font.family: "monospace"
                    font.pixelSize: 11
                }
            }

            Text {
                width: parent.width
                text: "Файл будет сохранён в " + scriptService.scriptDirectory
                      + ", в БД запишется только путь к нему."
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

                    onClicked: dialog.accepted(nameInput.text, bodyInput.text,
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
