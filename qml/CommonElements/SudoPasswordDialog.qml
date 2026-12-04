pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

// Модальный запрос пароля sudo на текущую сессию приложения.
// Пароль не сохраняется на диск и передаётся только в SudoSession.
Item {
    id: dialog

    property bool busy: false
    property string errorText: ""

    signal accepted(string password)
    signal cancelled()

    visible: false

    function open() {
        passwordInput.text = ""
        errorText = ""
        visible = true
        passwordInput.forceActiveFocus()
    }

    function close() {
        visible = false
        passwordInput.text = ""
        errorText = ""
    }

    function showError(message) {
        errorText = message
        passwordInput.text = ""
        passwordInput.forceActiveFocus()
    }

    function submit() {
        if (busy || passwordInput.text.length === 0)
            return
        errorText = ""
        accepted(passwordInput.text)
    }

    Rectangle {
        anchors.fill: parent
        color: "#A0000000"

        // Модальный слой: клики не должны закрывать окно и попадать на страницы.
        MouseArea {
            anchors.fill: parent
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
                text: "Пароль sudo"
                color: Colors.primaryTextColor
                font.pixelSize: 15
                font.bold: true
            }

            Text {
                width: parent.width
                text: "Введите пароль один раз. Он будет храниться только "
                      + "в памяти приложения до выхода и использоваться для "
                      + "команд systemctl, docker, podman и bash."
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                wrapMode: Text.Wrap
            }

            Text {
                width: parent.width
                text: "Пароль пользователя"
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                font.bold: true
            }

            InputField {
                id: passwordInput

                width: parent.width
                enabled: !dialog.busy
                echoMode: TextInput.Password
                placeholderText: "Пароль"
                onAccepted: dialog.submit()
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
                    text: dialog.busy ? "Проверка..." : "Войти"
                    primary: true
                    enabled: !dialog.busy && passwordInput.text.length > 0
                    onClicked: dialog.submit()
                }

                ActionButton {
                    text: "Отмена"
                    enabled: !dialog.busy
                    onClicked: dialog.cancelled()
                }
            }
        }
    }
}
