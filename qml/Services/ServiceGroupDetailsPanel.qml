pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import "../CommonElements"
import "../../Constants"

// Детали выбранной группы служб: общие действия над всеми службами группы
// и список входящих в группу служб.
Rectangle {
    id: details

    property var groupInfo: null

    signal groupActionRequested(int groupId, string action)
    signal addServicesRequested(int groupId)
    signal removeServiceRequested(int groupId, string unitName)
    signal serviceActionRequested(string unitName, string action)
    signal openAllServicesRequested()

    readonly property bool hasGroup: groupInfo !== null && groupInfo !== undefined
    readonly property var members: hasGroup && groupInfo.members ? groupInfo.members : []

    color: Colors.panelColor
    radius: SizeConsts.panelRadius
    border.width: 1
    border.color: Colors.panelBorderColor
    clip: true

    // Заглушка, если группа не выбрана.
    Column {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 380)
        spacing: 12
        visible: !details.hasGroup

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "Выберите группу слева"
            color: Colors.primaryTextColor
            font.pixelSize: 15
            font.bold: true
        }

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: "Здесь появятся общие действия для всех служб группы (запуск, остановка, перезапуск, автозапуск) и список её участников."
            color: Colors.secondaryTextColor
            font.pixelSize: 11
        }

        ActionButton {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "Перейти ко всем службам"
            onClicked: details.openAllServicesRequested()
        }
    }

    // Содержимое выбранной группы.
    Item {
        anchors.fill: parent
        visible: details.hasGroup

        Item {
            id: header

            anchors {
                top: parent.top
                left: parent.left
                right: parent.right
                margins: 16
            }
            height: headerCol.implicitHeight

            Column {
                id: headerCol

                anchors {
                    left: parent.left
                    right: addBtn.left
                    rightMargin: 12
                    top: parent.top
                }
                spacing: 4

                Text {
                    width: parent.width
                    text: details.hasGroup ? details.groupInfo.name : ""
                    color: Colors.primaryTextColor
                    font.pixelSize: 16
                    font.bold: true
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    visible: text.length > 0
                    text: details.hasGroup && details.groupInfo.description
                          ? details.groupInfo.description : ""
                    color: Colors.secondaryTextColor
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                }

                Text {
                    width: parent.width
                    text: details.hasGroup
                          ? (details.groupInfo.serviceCount + " служб · "
                             + details.groupInfo.activeCount + " активных · "
                             + details.groupInfo.failedCount + " с ошибками")
                          : ""
                    color: Colors.secondaryTextColor
                    font.pixelSize: 10
                }
            }

            ActionButton {
                id: addBtn

                anchors {
                    top: parent.top
                    right: parent.right
                }
                height: 32
                primary: true
                text: "+ Добавить службы"
                onClicked: {
                    if (details.hasGroup)
                        details.addServicesRequested(details.groupInfo.id)
                }
            }
        }

        // Панель общих действий над группой.
        Rectangle {
            id: actionsBox

            anchors {
                top: header.bottom
                topMargin: 14
                left: parent.left
                right: parent.right
                leftMargin: 16
                rightMargin: 16
            }
            height: actionsCol.implicitHeight + 20
            radius: 8
            color: Colors.inputColor
            border.width: 1
            border.color: Colors.panelBorderColor

            Column {
                id: actionsCol

                anchors {
                    left: parent.left
                    right: parent.right
                    top: parent.top
                    margins: 10
                }
                spacing: 8

                Text {
                    text: "Общие действия для группы"
                    color: Colors.secondaryTextColor
                    font.pixelSize: 10
                    font.bold: true
                }

                Flow {
                    width: parent.width
                    spacing: 8

                    readonly property bool canAct: details.members.length > 0

                    ActionButton {
                        compact: true
                        primary: true
                        enabled: parent.canAct
                        text: "Запустить все"
                        onClicked: details.groupActionRequested(details.groupInfo.id, "start")
                    }

                    ActionButton {
                        compact: true
                        danger: true
                        enabled: parent.canAct
                        text: "Остановить все"
                        onClicked: details.groupActionRequested(details.groupInfo.id, "stop")
                    }

                    ActionButton {
                        compact: true
                        enabled: parent.canAct
                        text: "Перезапустить все"
                        onClicked: details.groupActionRequested(details.groupInfo.id, "restart")
                    }

                    ActionButton {
                        compact: true
                        enabled: parent.canAct
                        text: "Перечитать все"
                        onClicked: details.groupActionRequested(details.groupInfo.id, "reload")
                    }

                    ActionButton {
                        compact: true
                        enabled: parent.canAct
                        text: "В автозапуск"
                        onClicked: details.groupActionRequested(details.groupInfo.id, "enable")
                    }

                    ActionButton {
                        compact: true
                        enabled: parent.canAct
                        text: "Из автозапуска"
                        onClicked: details.groupActionRequested(details.groupInfo.id, "disable")
                    }
                }
            }
        }

        Text {
            id: membersTitle

            anchors {
                top: actionsBox.bottom
                topMargin: 14
                left: parent.left
                leftMargin: 16
            }
            text: "Службы в группе (" + details.members.length + ")"
            color: Colors.primaryTextColor
            font.pixelSize: 12
            font.bold: true
        }

        ListView {
            id: membersList

            anchors {
                top: membersTitle.bottom
                topMargin: 8
                left: parent.left
                right: parent.right
                bottom: parent.bottom
                leftMargin: 16
                rightMargin: 16
                bottomMargin: 16
            }
            clip: true
            spacing: 8
            ScrollBar.vertical: AppScrollBar {}
            model: details.members

            delegate: Rectangle {
                id: memberRow

                required property var modelData

                width: ListView.view.width - 14
                height: 60
                radius: 8
                color: memberMouse.containsMouse ? Colors.panelHoverColor : Colors.inputColor
                border.width: 1
                border.color: memberMouse.containsMouse
                              ? Colors.accentColor
                              : Colors.panelBorderColor

                MouseArea {
                    id: memberMouse

                    anchors.fill: parent
                    hoverEnabled: true
                }

                Rectangle {
                    id: dot

                    width: 8
                    height: 8
                    radius: 4
                    color: ServiceState.stateColor(memberRow.modelData.activeState || "inactive")
                    anchors {
                        left: parent.left
                        leftMargin: 14
                        verticalCenter: parent.verticalCenter
                    }
                }

                Column {
                    anchors {
                        left: dot.right
                        leftMargin: 10
                        right: stateTag.left
                        rightMargin: 10
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: 2

                    Text {
                        width: parent.width
                        text: memberRow.modelData.unitName
                        color: Colors.primaryTextColor
                        font.pixelSize: 12
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    Text {
                        width: parent.width
                        text: memberRow.modelData.description && memberRow.modelData.description.length > 0
                              ? memberRow.modelData.description
                              : "Описание отсутствует"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }

                Rectangle {
                    id: stateTag

                    anchors {
                        right: quickActions.left
                        rightMargin: 10
                        verticalCenter: parent.verticalCenter
                    }
                    width: stateText.implicitWidth + 16
                    height: 22
                    radius: 6
                    color: Qt.alpha(
                               ServiceState.stateColor(
                                   memberRow.modelData.activeState || "inactive"),
                               0.14)

                    Text {
                        id: stateText

                        anchors.centerIn: parent
                        text: (memberRow.modelData.activeState || "inactive")
                              + "/" + (memberRow.modelData.subState || "dead")
                        color: ServiceState.stateColor(memberRow.modelData.activeState || "inactive")
                        font.pixelSize: 9
                        font.bold: true
                    }
                }

                Row {
                    id: quickActions

                    anchors {
                        right: parent.right
                        rightMargin: 28
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: 6

                    ActionButton {
                        compact: true
                        text: memberRow.modelData.canStop ? "Стоп" : "Старт"
                        danger: memberRow.modelData.canStop
                        primary: !memberRow.modelData.canStop && memberRow.modelData.canStart
                        enabled: memberRow.modelData.canStop || memberRow.modelData.canStart
                        onClicked: details.serviceActionRequested(
                                       memberRow.modelData.unitName,
                                       memberRow.modelData.canStop ? "stop" : "start")
                    }
                }

                Text {
                    anchors {
                        top: parent.top
                        topMargin: 4
                        right: parent.right
                        rightMargin: 8
                    }
                    text: "×"
                    color: removeMemberMouse.containsMouse
                           ? Colors.dangerColor
                           : Colors.secondaryTextColor
                    font.pixelSize: 15
                    opacity: memberMouse.containsMouse || removeMemberMouse.containsMouse ? 1.0 : 0.35

                    Behavior on opacity {
                        NumberAnimation { duration: 120 }
                    }

                    MouseArea {
                        id: removeMemberMouse

                        anchors.fill: parent
                        anchors.margins: -5
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: details.removeServiceRequested(
                                       details.groupInfo.id,
                                       memberRow.modelData.unitName)
                    }
                }
            }
        }

        Text {
            anchors {
                top: membersTitle.bottom
                topMargin: 32
                horizontalCenter: parent.horizontalCenter
            }
            width: parent.width - 48
            visible: details.members.length === 0
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: Colors.secondaryTextColor
            font.pixelSize: 12
            text: "В этой группе пока нет служб.\nНажмите «+ Добавить службы», чтобы выбрать их из списка."
        }
    }
}
