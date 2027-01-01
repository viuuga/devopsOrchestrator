pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import "../CommonElements"
import "../../Constants"

// Список переходов статуса выбранной службы.
Item {
    id: historyList

    property var history: []

    ListView {
        id: listView

        anchors.fill: parent
        clip: true
        model: historyList.history
        spacing: 6
        ScrollBar.vertical: AppScrollBar {}

        delegate: Rectangle {
            id: historyEntry

            required property var modelData

            readonly property string previousStatus: modelData.previous !== undefined
                                                    ? modelData.previous : "—"
            readonly property string currentStatus: modelData.current !== undefined
                                                   ? modelData.current : "—"
            readonly property var timeValue: modelData.time

            width: listView.width - 14
            height: 54
            radius: 8
            color: historyArea.containsMouse ? Colors.panelHoverColor
                                             : Colors.inputColor
            border.width: 1
            border.color: historyArea.containsMouse ? Colors.panelBorderColor
                                                    : Colors.dividerColor

            MouseArea { id: historyArea; anchors.fill: parent; hoverEnabled: true }

            Column {
                anchors {
                    left: parent.left
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                    margins: 8
                }

                spacing: 3

                Text {
                    width: parent.width
                    text: historyEntry.previousStatus + "  →  "
                          + historyEntry.currentStatus
                    color: Colors.primaryTextColor
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    text: historyEntry.timeValue !== undefined
                          ? Qt.formatDateTime(historyEntry.timeValue,
                                              "dd.MM.yyyy HH:mm:ss")
                          : ""
                    color: Colors.secondaryTextColor
                    font.pixelSize: 9
                }
            }
        }

        Text {
            anchors.centerIn: parent
            width: parent.width - 20
            visible: listView.count === 0
            text: serviceManager.databaseAvailable
                  ? "Изменений статуса пока не было."
                  : "История недоступна без подключения к SQLite."
            color: Colors.secondaryTextColor
            font.pixelSize: 10
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }
    }
}
