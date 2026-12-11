pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window

import "../CommonElements"
import "../../Constants"

Rectangle {
    id: topWindowToolbar

    signal sudoLoginRequested()

    color: Colors.topToolbarColor

    topLeftRadius: SizeConsts.panelRadius
    topRightRadius: SizeConsts.panelRadius
    height: SizeConsts.windowTopToolbarHeight

    Behavior on color {
        ColorAnimation { duration: 150 }
    }

    MouseArea {
        anchors.fill: parent
        onPressed: function (event) {
            Window.window.startSystemMove()
        }
    }

    // Левая часть: иконка терминала + заголовок приложения.
    Row {
        id: leftHeader

        spacing: 10
        anchors {
            left: parent.left
            leftMargin: 16
            verticalCenter: parent.verticalCenter
        }

        Rectangle {
            width: 24
            height: 24
            radius: 6
            color: Colors.accentColor
            anchors.verticalCenter: parent.verticalCenter

            Text {
                anchors.centerIn: parent
                text: ">_"
                color: Colors.buttonTextColor
                font.family: "monospace"
                font.pixelSize: 11
                font.bold: true
            }
        }

        Text {
            id: titleLabel

            text: StringConsts.title
            color: Colors.primaryTextColor
            font.pixelSize: 14
            font.weight: Font.DemiBold
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    // Правая часть: статус sudo, переключатель темы, кнопки окна.
    Row {
        id: rightControls

        spacing: 8
        anchors {
            right: parent.right
            rightMargin: 12
            verticalCenter: parent.verticalCenter
        }

        // Пилюля статуса Sudo.
        Rectangle {
            id: sudoPill

            visible: sudoSession.required
            height: 26
            width: sudoRow.implicitWidth + 20
            radius: 13
            anchors.verticalCenter: parent.verticalCenter

            readonly property bool auth: sudoSession.authenticated
            color: auth ? Colors.successBgColor : Colors.warningBgColor
            border.width: 1
            border.color: auth ? Colors.successColor : Colors.warningColor

            opacity: sudoMouse.containsMouse ? 0.88 : 1.0

            Row {
                id: sudoRow

                anchors.centerIn: parent
                spacing: 6

                Rectangle {
                    width: 7
                    height: 7
                    radius: 4
                    anchors.verticalCenter: parent.verticalCenter
                    color: sudoPill.auth ? Colors.successColor : Colors.warningColor
                }

                Text {
                    text: sudoPill.auth ? "Sudo: Авторизован" : "Sudo: Войти"
                    color: sudoPill.auth ? Colors.successColor : Colors.warningColor
                    font.pixelSize: 11
                    font.weight: Font.Medium
                    anchors.verticalCenter: parent.verticalCenter
                }
            }

            MouseArea {
                id: sudoMouse

                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: topWindowToolbar.sudoLoginRequested()
            }
        }

        // Кнопка переключения тёмной/светлой темы.
        Rectangle {
            id: themeToggle

            width: 30
            height: 30
            radius: 8
            anchors.verticalCenter: parent.verticalCenter
            color: themeMouse.containsMouse ? Colors.panelHoverColor : Colors.panelColor
            border.width: 1
            border.color: Colors.panelBorderColor

            Text {
                anchors.centerIn: parent
                text: Colors.isDark ? "☀" : "☾"
                color: Colors.secondaryTextColor
                font.pixelSize: 14
            }

            MouseArea {
                id: themeMouse

                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: Colors.toggleTheme()
            }
        }

        // Разделитель перед системными кнопками окна.
        Rectangle {
            width: 1
            height: 18
            color: Colors.panelBorderColor
            anchors.verticalCenter: parent.verticalCenter
        }

        Row {
            id: windowButtons

            spacing: 4
            anchors.verticalCenter: parent.verticalCenter

            Repeater {
                model: ["minimizeWindowAction", "maximizeWindowAction", "closeWindowAction"]

                Item {
                    required property string modelData
                    width: 28
                    height: 28

                    ButtonToolbarWindow {
                        anchors.centerIn: parent
                        state: parent.modelData
                    }
                }
            }
        }
    }

    // Нижняя граница тулбара.
    Rectangle {
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        height: 1
        color: Colors.panelBorderColor
    }

    function hideButtons() {
        hideButtonsAnimation.start()
    }

    function showButtons() {
        showButtonsAnimation.start()
    }

    NumberAnimation {
        id: hideButtonsAnimation

        target: windowButtons
        property: "opacity"
        duration: 300
        easing.type: Easing.InOutQuad
        to: 0
    }

    NumberAnimation {
        id: showButtonsAnimation

        target: windowButtons
        property: "opacity"
        duration: 300
        easing.type: Easing.InOutQuad
        to: 1
    }
}
