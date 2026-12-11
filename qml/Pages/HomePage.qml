pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

// Стартовая страница приложения в стиле Stitch (Dark & Light):
// три равноширинные карточки с отступами и плавной подсветкой при наведении.
Rectangle {
    id: homePage

    color: Colors.rootWindowColor

    signal openServices()
    signal openScripts()
    signal openContainers()

    property int hoveredIndex: -1

    function openSection(page) {
        if (page === "services")
            homePage.openServices()
        else if (page === "scripts")
            homePage.openScripts()
        else
            homePage.openContainers()
    }

    Behavior on color {
        ColorAnimation { duration: 150 }
    }

    Row {
        id: sections

        anchors {
            fill: parent
            margins: SizeConsts.pageMargin
        }
        spacing: 16

        Repeater {
            model: [
                {
                    "title": "Службы Linux",
                    "subtitle": "systemd: запуск, остановка, перезапуск, состояние и история статусов",
                    "details": "systemctl · PostgreSQL · история переходов",
                    "badge": "С",
                    "page": "services"
                },
                {
                    "title": "Bash-скрипты",
                    "subtitle": "Группы с каталогом запуска, создание скриптов и их выполнение",
                    "details": "группы · скрипты · запуск с логами",
                    "badge": "Б",
                    "page": "scripts"
                },
                {
                    "title": "Контейнеры",
                    "subtitle": "Docker и Podman: запущенные и остановленные контейнеры, управление",
                    "details": "docker · podman · образы · привязка скриптов",
                    "badge": "К",
                    "page": "containers"
                }
            ]

            delegate: Rectangle {
                id: panel

                required property var modelData
                required property int index

                readonly property bool hovered: homePage.hoveredIndex === panel.index

                width: (sections.width - sections.spacing * 2) / 3.0
                height: sections.height
                radius: SizeConsts.panelRadius
                clip: true

                color: panel.hovered ? Colors.panelHoverColor : Colors.panelColor

                border.width: 1
                border.color: panel.hovered ? Colors.accentColor : Colors.panelBorderColor

                Behavior on color {
                    ColorAnimation { duration: 140 }
                }

                Behavior on border.color {
                    ColorAnimation { duration: 140 }
                }

                // Верхний акцентный штрих при наведении.
                Rectangle {
                    anchors {
                        top: parent.top
                        left: parent.left
                        right: parent.right
                    }

                    height: 4
                    color: Colors.accentColor
                    opacity: panel.hovered ? 1.0 : 0.0

                    Behavior on opacity {
                        NumberAnimation { duration: 140 }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor

                    onEntered: homePage.hoveredIndex = panel.index
                    onExited: {
                        if (homePage.hoveredIndex === panel.index)
                            homePage.hoveredIndex = -1
                    }
                    onClicked: homePage.openSection(panel.modelData.page)
                }

                // Верхняя часть карточки: бейдж + заголовок + описание.
                Column {
                    anchors {
                        top: parent.top
                        left: parent.left
                        right: parent.right
                        margins: 28
                    }

                    spacing: 20

                    Rectangle {
                        id: badge

                        width: 48
                        height: 48
                        radius: 10

                        color: panel.hovered ? Colors.accentColor : Colors.chipColor
                        border.width: 1
                        border.color: panel.hovered ? Colors.accentColor : Colors.panelBorderColor

                        Behavior on color {
                            ColorAnimation { duration: 140 }
                        }

                        Text {
                            anchors.centerIn: parent
                            text: panel.modelData.badge
                            color: panel.hovered ? Colors.buttonTextColor : Colors.chipTextColor
                            font.pixelSize: 18
                            font.bold: true
                        }
                    }

                    Column {
                        width: parent.width
                        spacing: 10

                        Text {
                            width: parent.width
                            text: panel.modelData.title
                            color: Colors.primaryTextColor
                            font.pixelSize: 28
                            font.bold: true
                            wrapMode: Text.Wrap
                        }

                        Text {
                            width: parent.width
                            text: panel.modelData.subtitle
                            color: Colors.secondaryTextColor
                            font.pixelSize: 14
                            lineHeight: 1.35
                            wrapMode: Text.Wrap
                        }

                        Text {
                            width: parent.width
                            text: panel.modelData.details
                            color: Colors.inactiveColor
                            font.pixelSize: 12
                            font.family: "monospace"
                            wrapMode: Text.Wrap
                        }
                    }
                }

                // Футер карточки с разделителем.
                Item {
                    anchors {
                        left: parent.left
                        right: parent.right
                        bottom: parent.bottom
                        leftMargin: 28
                        rightMargin: 28
                        bottomMargin: 24
                    }
                    height: 40

                    Rectangle {
                        anchors {
                            top: parent.top
                            left: parent.left
                            right: parent.right
                        }
                        height: 1
                        color: Colors.dividerColor
                    }

                    Text {
                        anchors {
                            left: parent.left
                            bottom: parent.bottom
                        }
                        text: "Открыть →"
                        color: Colors.accentColor
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }
                }
            }
        }
    }
}
