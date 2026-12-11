pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import "../CommonElements"
import "../../Constants"

// Панель со списком служб: заголовок таблицы, ListView и пустое состояние.
Rectangle {
    id: listPanel

    property string selectedUnit: ""

    signal unitSelected(string unitName)
    signal actionRequested(string unitName, string action)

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
                leftMargin: 36
                verticalCenter: parent.verticalCenter
            }

            text: "Служба"
            color: Colors.secondaryTextColor
            font.pixelSize: 10
            font.bold: true
        }

        Text {
            anchors {
                right: parent.right
                rightMargin: 190
                verticalCenter: parent.verticalCenter
            }

            text: "Состояние"
            color: Colors.secondaryTextColor
            font.pixelSize: 10
            font.bold: true
        }

        Text {
            anchors {
                right: parent.right
                rightMargin: 24
                verticalCenter: parent.verticalCenter
            }

            text: "Действия"
            color: Colors.secondaryTextColor
            font.pixelSize: 10
            font.bold: true
        }
    }

    ListView {
        id: serviceList

        anchors {
            top: listHeader.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        clip: true
        spacing: 8
        ScrollBar.vertical: AppScrollBar {}
        model: serviceManager.services

        delegate: ServiceDelegate {
            width: ListView.view.width
            unitName: model.unitName
            description: model.description
            activeState: model.activeState
            subState: model.subState
            unitFileState: model.unitFileState
            loadState: model.loadState
            canStart: model.canStart
            canStop: model.canStop
            canReload: model.canReload
            isSelected: listPanel.selectedUnit === model.unitName

            onSelected: function (unit) {
                listPanel.unitSelected(unit)
            }

            onActionRequested: function (unit, action) {
                listPanel.actionRequested(unit, action)
            }
        }
    }

    Text {
        anchors.centerIn: parent
        width: parent.width - 40
        visible: serviceList.count === 0
        text: !serviceManager.databaseAvailable
              ? (serviceManager.databaseError.length > 0
                 ? "Нет подключения к PostgreSQL: " + serviceManager.databaseError
                 : "Нет подключения к PostgreSQL.")
              : (serviceManager.lastError.length > 0
                 ? serviceManager.lastError
                 : (serviceManager.searchText.length > 0
                    || serviceManager.stateFilter !== "all"
                    ? "Службы по заданному фильтру не найдены."
                    : "Службы не найдены."))
        color: Colors.secondaryTextColor
        font.pixelSize: 11
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
    }
}
