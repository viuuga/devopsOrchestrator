pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import "../CommonElements"
import "../../Constants"

// Панель со списком групп скриптов: заголовок, ListView и пустое состояние.
Rectangle {
    id: groupPanel

    property int selectedGroupId: 0

    signal groupSelected(int groupId)
    signal createRequested()
    signal removeRequested(int groupId)

    color: Colors.panelColor
    radius: SizeConsts.panelRadius
    border.width: 1
    border.color: Colors.panelBorderColor
    clip: true

    Rectangle {
        id: listHeader

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
        }

        height: 34
        color: Colors.listHeaderColor

        Text {
            anchors {
                left: parent.left
                leftMargin: 16
                verticalCenter: parent.verticalCenter
            }

            text: "Группы"
            color: Colors.secondaryTextColor
            font.pixelSize: 10
            font.bold: true
        }

        Text {
            anchors {
                right: parent.right
                rightMargin: 16
                verticalCenter: parent.verticalCenter
            }

            text: "+ новая"
            color: Colors.accentColor
            font.pixelSize: 10
            font.bold: true

            MouseArea {
                anchors.fill: parent
                anchors.margins: -6
                cursorShape: Qt.PointingHandCursor
                onClicked: groupPanel.createRequested()
            }
        }
    }

    ListView {
        id: groupList

        anchors {
            top: listHeader.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        clip: true
        spacing: 8
        model: scriptService.groups
        ScrollBar.vertical: AppScrollBar {}

        delegate: GroupDelegate {
            width: ListView.view.width
            isSelected: groupPanel.selectedGroupId === modelData.id

            onSelected: function (groupId) {
                groupPanel.groupSelected(groupId)
            }

            onRemoveRequested: function (groupId) {
                groupPanel.removeRequested(groupId)
            }
        }
    }

    Text {
        anchors.centerIn: parent
        width: parent.width - 40
        visible: groupList.count === 0
        text: !scriptService.databaseAvailable
              ? (scriptService.databaseError.length > 0
                 ? "Нет подключения к PostgreSQL: " + scriptService.databaseError
                 : "Нет подключения к PostgreSQL.")
              : "Группы не созданы.\nНажмите «+ новая», чтобы задать группу и каталог запуска."
        color: Colors.secondaryTextColor
        font.pixelSize: 11
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
    }
}
