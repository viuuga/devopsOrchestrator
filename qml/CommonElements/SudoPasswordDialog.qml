pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

// Модальный запрос пароля sudo на текущую сессию приложения (Stitch Dark & Light).
Item {
    id: dialog

    property bool busy: false
    property bool rememberPassword: false
    property string errorText: ""

    signal accepted(string password, bool remember)
    signal cancelled()

    visible: false

    Shortcut {
        sequence: "Escape"
        enabled: dialog.visible && !dialog.busy
        onActivated: dialog.cancelled()
    }

    function open() {
        passwordInput.text = ""
        errorText = ""
        rememberPassword = sudoSession.rememberPassword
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
        accepted(passwordInput.text, rememberPassword)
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
        }
    }

    Rectangle {
        id: card

        width: 460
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

            // Шапка диалога.
            Item {
                width: parent.width
                height: 54

                Row {
                    anchors {
                        left: parent.left
                        leftMargin: 20
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: 10

                    Rectangle {
                        width: 28
                        height: 28
                        radius: 7
                        color: Colors.chipColor
                        border.width: 1
                        border.color: Colors.panelBorderColor
                        anchors.verticalCenter: parent.verticalCenter

                        Text {
                            anchors.centerIn: parent
                            text: "#"
                            color: Colors.chipTextColor
                            font.family: "monospace"
                            font.pixelSize: 13
                            font.bold: true
                        }
                    }

                    Text {
                        text: "Авторизация sudo"
                        color: Colors.primaryTextColor
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        anchors.verticalCenter: parent.verticalCenter
                    }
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
                    visible: !dialog.busy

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

            // Тело диалога.
            Column {
                width: parent.width
                padding: 20
                spacing: 12

                Text {
                    width: parent.width - 40
                    text: "Введите пароль для команд systemctl, docker, podman и bash. Без галочки пароль хранится только в памяти до закрытия приложения."
                    color: Colors.secondaryTextColor
                    font.pixelSize: 12
                    lineHeight: 1.35
                    wrapMode: Text.Wrap
                }

                Column {
                    width: parent.width - 40
                    spacing: 6

                    Text {
                        text: "Пароль пользователя"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    InputField {
                        id: passwordInput

                        width: parent.width
                        enabled: !dialog.busy
                        echoMode: TextInput.Password
                        placeholderText: "Введите пароль sudo..."
                        onAccepted: dialog.submit()
                    }
                }

                // Чекбокс «Запомнить пароль».
                Item {
                    width: parent.width - 40
                    height: 24

                    MouseArea {
                        anchors.fill: parent
                        enabled: !dialog.busy
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: dialog.rememberPassword = !dialog.rememberPassword
                    }

                    Row {
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 8

                        Rectangle {
                            width: 18
                            height: 18
                            radius: 4
                            anchors.verticalCenter: parent.verticalCenter
                            color: dialog.rememberPassword ? Colors.accentColor : "transparent"
                            border.width: 1.5
                            border.color: dialog.rememberPassword
                                          ? Colors.accentColor
                                          : Colors.secondaryTextColor

                            Text {
                                anchors.centerIn: parent
                                visible: dialog.rememberPassword
                                text: "✓"
                                color: Colors.buttonTextColor
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "Запомнить пароль (в профиле пользователя)"
                            color: Colors.primaryTextColor
                            font.pixelSize: 12
                        }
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

            // Футер с кнопками.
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
                        enabled: !dialog.busy
                        onClicked: dialog.cancelled()
                    }

                    ActionButton {
                        text: dialog.busy ? "Проверка..." : "Войти"
                        primary: true
                        enabled: !dialog.busy && passwordInput.text.length > 0
                        onClicked: dialog.submit()
                    }
                }
            }
        }
    }
}
