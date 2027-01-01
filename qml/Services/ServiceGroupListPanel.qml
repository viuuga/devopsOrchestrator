pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import "../CommonElements"
import "../../Constants"

// Панель со списком групп служб.
Rectangle {
    id: panel

    property var groups: []
    property int selectedGroupId: -1
    property string searchText: ""

    signal groupSelected(int groupId)
    signal createGroupRequested()
    signal removeGroupRequested(int groupId)

    readonly property var filteredGroups: {
        var q = searchText.trim().toLowerCase()
        if (q.length === 0)
            return groups
        var out = []
        for (var i = 0; i < groups.length; ++i) {
            var g = groups[i]
            var name = (g.name || "").toLowerCase()
            var desc = (g.description || "").toLowerCase()
            if (name.indexOf(q) !== -1 || desc.indexOf(q) !== -1)
                out.push(g)
        }
        return out
    }

    color: Colors.panelColor
    radius: SizeConsts.panelRadius
    border.width: 1
    border.color: Colors.panelBorderColor
    clip: true

    Rectangle {
        id: header

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
        }
        height: 44
        color: Colors.listHeaderColor

        Text {
            anchors {
                left: parent.left
                leftMargin: 16
                verticalCenter: parent.verticalCenter
            }
            text: "Группы служб (" + panel.filteredGroups.length + ")"
            color: Colors.primaryTextColor
            font.pixelSize: 12
            font.bold: true
        }

        ActionButton {
            anchors {
                right: parent.right
                rightMargin: 12
                verticalCenter: parent.verticalCenter
            }
            height: 28
            compact: true
            primary: true
            text: "+ Группа"
            onClicked: panel.createGroupRequested()
        }
    }

    ListView {
        id: groupList

        anchors {
            top: header.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            margins: 10
        }
        clip: true
        spacing: 8
        ScrollBar.vertical: AppScrollBar {}
        model: panel.filteredGroups

        delegate: Rectangle {
            id: card

            required property var modelData

            readonly property bool isSelected: panel.selectedGroupId === modelData.id

            width: ListView.view.width
            height: 76
            radius: 8
            color: {
                if (isSelected)
                    return Colors.itemSelectedColor
                if (cardMouse.containsMouse)
                    return Colors.panelHoverColor
                return Colors.inputColor
            }
            border.width: 1
            border.color: isSelected
                          ? Colors.accentColor
                          : (cardMouse.containsMouse ? Colors.accentColor
                                                     : Colors.panelBorderColor)

            Behavior on color {
                ColorAnimation { duration: 130 }
            }

            MouseArea {
                id: cardMouse

                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: panel.groupSelected(card.modelData.id)
            }

            Column {
                anchors {
                    left: parent.left
                    leftMargin: 14
                    right: countColumn.left
                    rightMargin: 10
                    verticalCenter: parent.verticalCenter
                }
                spacing: 3

                Text {
                    width: parent.width
                    text: card.modelData.name
                    color: Colors.primaryTextColor
                    font.pixelSize: 13
                    font.bold: card.isSelected
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    text: card.modelData.description && card.modelData.description.length > 0
                          ? card.modelData.description
                          : "Без описания"
                    color: Colors.secondaryTextColor
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    text: card.modelData.serviceCount + " служб · "
                          + card.modelData.activeCount + " акт."
                          + (card.modelData.failedCount > 0
                             ? " · " + card.modelData.failedCount + " с ош."
                             : "")
                    color: card.modelData.failedCount > 0
                           ? Colors.dangerColor
                           : Colors.secondaryTextColor
                    font.pixelSize: 9
                    elide: Text.ElideRight
                }
            }

            Column {
                id: countColumn

                anchors {
                    right: removeBtn.left
                    rightMargin: 10
                    verticalCenter: parent.verticalCenter
                }
                spacing: 1

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: String(card.modelData.serviceCount)
                    color: Colors.accentColor
                    font.pixelSize: 14
                    font.bold: true
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "сл."
                    color: Colors.secondaryTextColor
                    font.pixelSize: 8
                }
            }

            Rectangle {
                id: removeBtn

                anchors {
                    right: parent.right
                    rightMargin: 10
                    verticalCenter: parent.verticalCenter
                }
                width: 24
                height: 24
                radius: 6
                color: removeMouse.containsMouse ? Colors.dangerBgColor : "transparent"

                Text {
                    anchors.centerIn: parent
                    text: "×"
                    color: removeMouse.containsMouse
                           ? Colors.dangerColor
                           : Colors.secondaryTextColor
                    font.pixelSize: 15
                    font.bold: true
                }

                MouseArea {
                    id: removeMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: function (mouse) {
                        mouse.accepted = true
                        panel.removeGroupRequested(card.modelData.id)
                    }
                }
            }
        }
    }

    Text {
        anchors.centerIn: parent
        width: parent.width - 40
        visible: panel.filteredGroups.length === 0
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: Colors.secondaryTextColor
        font.pixelSize: 12
        text: {
            if (!serviceManager.databaseAvailable) {
                return serviceManager.databaseError.length > 0
                       ? "Нет подключения к SQLite: " + serviceManager.databaseError
                       : "Нет подключения к SQLite."
            }
            if (panel.groups.length === 0)
                return "Группы служб пока не созданы.\nНажмите «+ Группа», чтобы объединить службы."
            return "По вашему запросу группы не найдены."
        }
    }
}
