import QtQuick
import "../CommonElements"
import "../../Constants"

// Заголовок страницы: кнопка «Главная», название, счётчики, поиск и кнопка
// обновления.
Item {
    id: toolbar

    signal homeRequested()

    height: 40

    Row {
        anchors.fill: parent
        spacing: 12

        ActionButton {
            id: homeButton

            width: 96
            height: 34
            anchors.verticalCenter: parent.verticalCenter
            text: "← Главная"
            onClicked: toolbar.homeRequested()
        }

        Column {
            width: parent.width - homeButton.width - searchField.width
                   - refreshButton.width - parent.spacing * 3

            anchors.verticalCenter: parent.verticalCenter
            spacing: 2

            Text {
                text: "Службы Linux"
                color: Colors.primaryTextColor
                font.pixelSize: 20
                font.bold: true
            }

            Text {
                width: parent.width
                text: serviceManager.serviceCount + " служб · "
                      + serviceManager.activeCount + " активных · "
                      + serviceManager.failedCount + " с ошибками"
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                elide: Text.ElideRight
            }
        }

        SearchField {
            id: searchField

            width: 270
            height: 34
            anchors.verticalCenter: parent.verticalCenter
            placeholderText: "Поиск по имени или описанию"
            onTextChanged: serviceManager.searchText = text
        }

        ActionButton {
            id: refreshButton

            width: 112
            height: 34
            anchors.verticalCenter: parent.verticalCenter
            text: serviceManager.refreshing ? "Обновление..." : "Обновить"
            enabled: !serviceManager.refreshing
            onClicked: serviceManager.refresh()
        }
    }
}
