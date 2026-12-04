import QtQuick
import "../CommonElements"
import "../Services"
import "../../Constants"

Rectangle {
    id: detailsPanel

    property var unitInfo: ({})
    property var history: []

    signal closeRequested()

    color: Colors.panelColor
    radius: SizeConsts.panelRadius
    border.width: 1
    border.color: Colors.panelBorderColor

    Item {
        id: header

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            margins: 16
        }

        height: headerContent.height

        Column {
            id: headerContent

            width: parent.width - closeButton.width - 8
            spacing: 4

            Text {
                width: parent.width
                text: detailsPanel.unitInfo.unitName !== undefined
                      ? detailsPanel.unitInfo.unitName
                      : ""
                color: Colors.primaryTextColor
                font.pixelSize: 14
                font.bold: true
                elide: Text.ElideRight
            }

            Text {
                width: parent.width
                text: detailsPanel.unitInfo.description !== undefined
                      ? detailsPanel.unitInfo.description
                      : ""
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                wrapMode: Text.Wrap
                maximumLineCount: 3
            }
        }

        ActionButton {
            id: closeButton

            anchors {
                top: parent.top
                right: parent.right
            }

            width: 28
            height: 26
            compact: true
            text: "×"
            onClicked: detailsPanel.closeRequested()
        }
    }

    ServiceInfoCard {
        id: infoCard

        anchors {
            top: header.bottom
            topMargin: 14
            left: parent.left
            leftMargin: 16
            right: parent.right
            rightMargin: 16
        }

        unitInfo: detailsPanel.unitInfo
    }

    Text {
        id: historyTitle

        anchors {
            top: infoCard.bottom
            topMargin: 14
            left: parent.left
            leftMargin: 16
        }

        text: "История изменений"
        color: Colors.primaryTextColor
        font.pixelSize: 12
        font.bold: true
    }

    ServiceHistoryList {
        id: historyList

        anchors {
            top: historyTitle.bottom
            topMargin: 8
            left: parent.left
            leftMargin: 16
            right: parent.right
            rightMargin: 16
            bottom: databaseStatus.top
            bottomMargin: 10
        }

        history: detailsPanel.history
    }

    Text {
        id: databaseStatus

        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            margins: 16
        }

        text: serviceManager.databaseAvailable
              ? (serviceManager.databaseError.length > 0
                 ? "PostgreSQL: " + serviceManager.databaseError
                 : (serviceManager.databaseWarning.length > 0
                    ? "PostgreSQL: " + serviceManager.databaseWarning
                    : "Данные из PostgreSQL ("
                      + serviceManager.databaseName + ")"))
              : (serviceManager.databaseError.length > 0
                 ? "Нет подключения к PostgreSQL: "
                   + serviceManager.databaseError
                 : "Нет подключения к PostgreSQL")
        color: serviceManager.databaseAvailable
               ? Colors.secondaryTextColor
               : Colors.warningColor
        font.pixelSize: 9
        wrapMode: Text.Wrap
        maximumLineCount: 4
    }
}
