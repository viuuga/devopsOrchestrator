pragma ComponentBehavior: Bound

import QtQuick
import "../CommonElements"
import "../../Constants"

// Модальное окно создания группы служб.
Item {
    id: dialog

    signal accepted(string name, string description)
    signal cancelled()

    visible: false

    Shortcut {
        sequence: "Escape"
        enabled: dialog.visible
        onActivated: dialog.cancelled()
    }

    function open() {
        nameInput.text = ""
        descriptionInput.text = ""
        errorLabel.text = ""
        visible = true
        nameInput.forceActiveFocus()
    }

    function close() {
        visible = false
    }

    function submit() {
        var trimmed = nameInput.text.trim()
        if (trimmed.length === 0) {
            errorLabel.text = "Введите название группы."
            nameInput.forceActiveFocus()
            return
        }
        errorLabel.text = ""
        accepted(trimmed, descriptionInput.text.trim())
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

        width: 440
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

            Item {
                width: parent.width
                height: 52

                Text {
                    anchors {
                        left: parent.left
                        leftMargin: 20
                        verticalCenter: parent.verticalCenter
                    }
                    text: "Новая группа служб"
                    color: Colors.primaryTextColor
                    font.pixelSize: 15
                    font.bold: true
                }

                ActionButton {
                    anchors {
                        right: parent.right
                        rightMargin: 16
                        verticalCenter: parent.verticalCenter
                    }
                    width: 28
                    height: 28
                    compact: true
                    text: "×"
                    onClicked: dialog.cancelled()
                }
            }

            Rectangle {
                width: parent.width
                height: 1
                color: Colors.panelBorderColor
            }

            Column {
                width: parent.width
                padding: 20
                spacing: 12

                Column {
                    width: parent.width - 40
                    spacing: 6

                    Text {
                        text: "Название группы *"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 11
                        font.bold: true
                    }

                    InputField {
                        id: nameInput

                        width: parent.width
                        placeholderText: "Например: Веб-сервер или База данных"
                        onAccepted: dialog.submit()
                    }
                }

                Column {
                    width: parent.width - 40
                    spacing: 6

                    Text {
                        text: "Описание"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 11
                        font.bold: true
                    }

                    InputField {
                        id: descriptionInput

                        width: parent.width
                        placeholderText: "Необязательно"
                        onAccepted: dialog.submit()
                    }
                }

                Text {
                    id: errorLabel

                    width: parent.width - 40
                    visible: text.length > 0
                    color: Colors.dangerColor
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                }

                Row {
                    anchors.right: parent.right
                    anchors.rightMargin: 20
                    spacing: 10

                    ActionButton {
                        text: "Отмена"
                        onClicked: dialog.cancelled()
                    }

                    ActionButton {
                        primary: true
                        text: "Создать"
                        onClicked: dialog.submit()
                    }
                }
            }
        }
    }
}
