pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

// Стартовая страница приложения: выбор раздела.
//
// При запуске открывается она, а не страница служб.
Item {
    id: homePage

    signal openServices()
    signal openScripts()
    signal openContainers()

    Column {
        id: contentColumn

        anchors.centerIn: parent
        spacing: 32

        Column {
            id: header

            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 6

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: StringConsts.title
                color: Colors.primaryTextColor
                font.pixelSize: 26
                font.bold: true
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Выберите раздел"
                color: Colors.secondaryTextColor
                font.pixelSize: 13
            }
        }

        Row {
            id: cards

            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 24

            Repeater {
                model: [
                    {
                        "title": "Службы Linux",
                        "subtitle": "systemd: запуск, остановка, перезапуск, "
                                   + "состояние и история статусов",
                        "page": "services"
                    },
                    {
                        "title": "Bash-скрипты",
                        "subtitle": "Группы с каталогом запуска, создание "
                                   + "скриптов и их выполнение",
                        "page": "scripts"
                    },
                    {
                        "title": "Контейнеры",
                        "subtitle": "Docker и Podman: запущенные и "
                                   + "остановленные контейнеры, управление",
                        "page": "containers"
                    }
                ]

                delegate: Rectangle {
                    id: card

                    required property var modelData

                    width: 320
                    height: 170
                    radius: SizeConsts.panelRadius
                    color: cardArea.containsMouse ? Colors.itemSelectedColor
                                                  : Colors.panelColor
                    border.width: 1
                    border.color: cardArea.containsMouse ? Colors.accentColor
                                                         : Colors.panelBorderColor

                    Behavior on color {
                        ColorAnimation {
                            duration: 150
                        }
                    }

                    MouseArea {
                        id: cardArea

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor

                        onClicked: {
                            if (card.modelData.page === "services")
                                homePage.openServices()
                            else if (card.modelData.page === "scripts")
                                homePage.openScripts()
                            else
                                homePage.openContainers()
                        }
                    }

                    Column {
                        anchors {
                            left: parent.left
                            right: parent.right
                            verticalCenter: parent.verticalCenter
                            margins: 24
                        }

                        spacing: 8

                        Text {
                            width: parent.width
                            text: card.modelData.title
                            color: Colors.primaryTextColor
                            font.pixelSize: 18
                            font.bold: true
                        }

                        Text {
                            width: parent.width
                            text: card.modelData.subtitle
                            color: Colors.secondaryTextColor
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                        }

                        Text {
                            text: "Открыть →"
                            color: Colors.accentColor
                            font.pixelSize: 11
                            font.bold: true
                        }
                    }
                }
            }
        }
    }
}
