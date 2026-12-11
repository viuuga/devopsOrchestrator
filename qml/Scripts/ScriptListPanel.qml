pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import "../CommonElements"
import "../../Constants"

// Панель со списком скриптов выбранной группы.
Rectangle {
    id: scriptPanel

    signal runRequested(int scriptId)
    signal removeRequested(int scriptId)
    signal openRequested(int scriptId)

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
                right: parent.right
                rightMargin: 16
                verticalCenter: parent.verticalCenter
            }

            text: scriptService.selectedGroupId > 0
                  ? scriptService.selectedGroupName + "  ·  "
                    + (scriptService.selectedGroupWorkDirectory.length > 0
                       ? scriptService.selectedGroupWorkDirectory
                       : "каталог запуска не задан")
                  : "Все скрипты"
            color: Colors.secondaryTextColor
            font.pixelSize: 10
            font.bold: true
            elide: Text.ElideMiddle
        }
    }

    ListView {
        id: scriptList

        anchors {
            top: listHeader.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        clip: true
        spacing: 8
        model: scriptService.scripts
        ScrollBar.vertical: AppScrollBar {}

        delegate: ScriptDelegate {
            width: ListView.view.width

            onRunRequested: function (scriptId) {
                scriptPanel.runRequested(scriptId)
            }

            onRemoveRequested: function (scriptId) {
                scriptPanel.removeRequested(scriptId)
            }

            onOpenRequested: function (scriptId) {
                scriptPanel.openRequested(scriptId)
            }
        }
    }

    Text {
        anchors.centerIn: parent
        width: parent.width - 40
        visible: scriptList.count === 0
        text: !scriptService.databaseAvailable
              ? (scriptService.databaseError.length > 0
                 ? "Нет подключения к PostgreSQL: " + scriptService.databaseError
                 : "Нет подключения к PostgreSQL.")
              : (scriptService.selectedGroupId === 0
                 ? "Скриптов пока нет.\nВыберите группу слева и создайте скрипт."
                 : "В группе нет скриптов.\nНажмите «Новый скрипт», чтобы добавить.")
        color: Colors.secondaryTextColor
        font.pixelSize: 11
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
    }
}
