import QtQuick
import "../../Constants"

// Фильтры по состоянию и компактный статус источника данных.
Item {
    id: filterBar

    height: 28

    Row {
        anchors.fill: parent
        spacing: 8

        Repeater {
            model: ServiceState.filters

            delegate: Rectangle {
                id: filterChip

                required property var modelData

                readonly property string filterValue: modelData.value
                readonly property string filterLabel: modelData.label

                width: chipLabel.implicitWidth + 24
                height: 26
                radius: 13
                color: serviceManager.stateFilter === filterChip.filterValue
                       ? Colors.chipActiveColor
                       : Colors.chipColor
                border.width: 1
                border.color: serviceManager.stateFilter === filterChip.filterValue
                              ? Colors.accentColor
                              : "transparent"

                Text {
                    id: chipLabel

                    anchors.centerIn: parent
                    text: filterChip.filterLabel
                    color: serviceManager.stateFilter === filterChip.filterValue
                           ? Colors.primaryTextColor
                           : Colors.secondaryTextColor
                    font.pixelSize: 10
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: serviceManager.stateFilter = filterChip.filterValue
                }
            }
        }

        Text {
            height: parent.height
            verticalAlignment: Text.AlignVCenter
            text: serviceManager.databaseAvailable
                  ? "Данные: PostgreSQL (" + serviceManager.databaseName + ")"
                  : "Нет подключения к PostgreSQL"
            color: serviceManager.databaseAvailable
                   ? Colors.secondaryTextColor
                   : Colors.warningColor
            font.pixelSize: 10
        }

        Text {
            height: parent.height
            verticalAlignment: Text.AlignVCenter
            text: serviceManager.busy
                  ? "Выполняется: " + serviceManager.actionInProgress
                  : ""
            color: Colors.accentColor
            font.pixelSize: 10
        }
    }
}
