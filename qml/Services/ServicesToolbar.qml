import QtQuick
import "../CommonElements"
import "../../Constants"

// Заголовок страницы: кнопка «Главная», переключение «Группы / Все службы»,
// счётчики, поиск и кнопка обновления.
Item {
    id: toolbar

    property string activeView: "groups" // "groups" | "services"
    property string groupSearchText: ""

    signal homeRequested()
    signal viewChanged(string view)

    onActiveViewChanged: {
        searchField.text = activeView === "groups"
                           ? groupSearchText
                           : serviceManager.searchText
    }

    height: 40

    Row {
        anchors.fill: parent
        spacing: 10

        ActionButton {
            id: homeButton

            width: 96
            height: 34
            anchors.verticalCenter: parent.verticalCenter
            text: "← Главная"
            onClicked: toolbar.homeRequested()
        }

        Column {
            id: titleCol

            width: Math.max(140,
                            parent.width - homeButton.width - viewSwitch.width
                            - searchField.width - refreshButton.width
                            - parent.spacing * 4)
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
                text: toolbar.activeView === "groups"
                      ? (serviceManager.serviceGroups.length + " групп · "
                         + serviceManager.serviceCount + " служб")
                      : (serviceManager.serviceCount + " служб · "
                         + serviceManager.activeCount + " активных · "
                         + serviceManager.failedCount + " с ошибками")
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                elide: Text.ElideRight
            }
        }

        // Переключатель режима: «Группы» (по умолчанию) <-> «Все службы».
        Rectangle {
            id: viewSwitch

            width: switchRow.implicitWidth + 6
            height: 34
            anchors.verticalCenter: parent.verticalCenter
            radius: 8
            color: Colors.inputColor
            border.width: 1
            border.color: Colors.panelBorderColor

            Row {
                id: switchRow

                anchors.centerIn: parent
                spacing: 4

                ActionButton {
                    compact: true
                    primary: toolbar.activeView === "groups"
                    text: "Группы"
                    onClicked: toolbar.viewChanged("groups")
                }

                ActionButton {
                    compact: true
                    primary: toolbar.activeView === "services"
                    text: "Все службы"
                    onClicked: toolbar.viewChanged("services")
                }
            }
        }

        SearchField {
            id: searchField

            width: 230
            height: 34
            anchors.verticalCenter: parent.verticalCenter
            placeholderText: toolbar.activeView === "groups"
                             ? "Поиск группы..."
                             : "Поиск по имени или описанию"
            onTextChanged: {
                if (toolbar.activeView === "groups")
                    toolbar.groupSearchText = text
                else
                    serviceManager.searchText = text
            }
        }

        ActionButton {
            id: refreshButton

            width: 108
            height: 34
            anchors.verticalCenter: parent.verticalCenter
            text: serviceManager.refreshing ? "Обновление..." : "Обновить"
            enabled: !serviceManager.refreshing
            onClicked: serviceManager.refresh()
        }
    }
}
