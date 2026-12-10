pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

// Стартовая страница приложения: выбор раздела.
//
// Три вкладки не просто стоят по центру: они делят экран на три равные
// вертикальные части. Наведение на часть плавно расширяет её за счёт соседей,
// оставляя общую ширину экрана неизменной.
Item {
    id: homePage

    signal openServices()
    signal openScripts()
    signal openContainers()

    property int hoveredIndex: -1

    // Доля ширины экрана для панели `index`.
    // Без наведения — треть каждой; при наведении — активная растёт,
    // две остальные сужаются. Сумма всегда равна 1.
    function share(index) {
        if (homePage.hoveredIndex < 0)
            return 1.0 / 3.0
        if (homePage.hoveredIndex === index)
            return 0.46
        return 0.27
    }

    function openSection(page) {
        if (page === "services")
            homePage.openServices()
        else if (page === "scripts")
            homePage.openScripts()
        else
            homePage.openContainers()
    }

    Row {
        id: sections

        anchors.fill: parent

        Repeater {
            model: [
                {
                    "title": "Службы Linux",
                    "subtitle": "systemd: запуск, остановка, перезапуск, "
                               + "состояние и история статусов",
                    "details": "systemctl · PostgreSQL · история переходов",
                    "badge": "С",
                    "page": "services",
                    "tint": "#141A2A"
                },
                {
                    "title": "Bash-скрипты",
                    "subtitle": "Группы с каталогом запуска, создание "
                               + "скриптов и их выполнение",
                    "details": "группы · скрипты · запуск с логами",
                    "badge": "Б",
                    "page": "scripts",
                    "tint": "#16172C"
                },
                {
                    "title": "Контейнеры",
                    "subtitle": "Docker и Podman: запущенные и "
                               + "остановленные контейнеры, управление",
                    "details": "docker · podman · образы · привязка скриптов",
                    "badge": "К",
                    "page": "containers",
                    "tint": "#171A30"
                }
            ]

            delegate: Rectangle {
                id: panel

                required property var modelData
                required property int index

                readonly property bool hovered: homePage.hoveredIndex === panel.index
                readonly property color baseTint: panel.modelData.tint

                width: homePage.width * homePage.share(panel.index)
                height: homePage.height
                clip: true

                color: panel.hovered ? Qt.lighter(panel.baseTint, 1.15)
                                     : panel.baseTint

                border.width: 1
                border.color: panel.hovered ? Colors.accentColor
                                            : Colors.panelBorderColor

                Behavior on width {
                    NumberAnimation {
                        duration: 320
                        easing.type: Easing.OutCubic
                    }
                }

                Behavior on color {
                    ColorAnimation { duration: 220 }
                }

                Behavior on border.color {
                    ColorAnimation { duration: 220 }
                }

                // Тонкий акцентный штрих по верхнему краю наведённой части.
                Rectangle {
                    anchors {
                        top: parent.top
                        left: parent.left
                        right: parent.right
                    }

                    height: 3
                    color: Colors.accentColor
                    opacity: panel.hovered ? 1 : 0.25

                    Behavior on opacity {
                        NumberAnimation { duration: 220 }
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

                Column {
                    id: content

                    anchors {
                        left: parent.left
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                        leftMargin: 32
                        rightMargin: 32
                    }

                    spacing: 14

                    Rectangle {
                        id: badge

                        width: 52
                        height: 52
                        radius: 14

                        color: panel.hovered ? Colors.accentColor
                                              : Colors.chipColor
                        border.width: 1
                        border.color: panel.hovered ? Colors.accentColor
                                                    : Colors.panelBorderColor

                        Behavior on color {
                            ColorAnimation { duration: 220 }
                        }

                        Text {
                            anchors.centerIn: parent
                            text: panel.modelData.badge
                            color: panel.hovered ? Colors.buttonTextColor
                                                 : Colors.accentColor
                            font.pixelSize: 20
                            font.bold: true
                        }
                    }

                    Text {
                        width: parent.width
                        text: panel.modelData.title
                        color: Colors.primaryTextColor
                        font.pixelSize: 24
                        font.bold: true
                        wrapMode: Text.Wrap
                    }

                    Text {
                        width: parent.width
                        text: panel.modelData.subtitle
                        color: Colors.secondaryTextColor
                        font.pixelSize: 12
                        lineHeight: 1.25
                        wrapMode: Text.Wrap
                    }

                    Text {
                        width: parent.width
                        text: panel.modelData.details
                        color: Colors.inactiveColor
                        font.pixelSize: 10
                        wrapMode: Text.Wrap
                        visible: panel.width > 320
                        opacity: panel.hovered ? 1 : 0.75

                        Behavior on opacity {
                            NumberAnimation { duration: 220 }
                        }
                    }

                    Text {
                        text: "Открыть →"
                        color: Colors.accentColor
                        font.pixelSize: 12
                        font.bold: true
                    }
                }

                // Подпись приложения в первой части сверху.
                Text {
                    anchors {
                        top: parent.top
                        left: parent.left
                        margins: 24
                    }

                    visible: panel.index === 0
                    text: StringConsts.title
                    color: Colors.secondaryTextColor
                    font.pixelSize: 11
                    font.bold: true
                }
            }
        }
    }
}
