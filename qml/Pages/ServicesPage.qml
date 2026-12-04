import QtQuick
import "../Services"
import "../../Constants"

Item {
    id: servicesPage

    property string selectedUnit: ""
    property var selectedInfo: ({})
    property string notificationText: ""
    property bool notificationIsError: false

    // Кнопка «← Главная» в заголовке: возврат к выбору разделов.
    signal homeRequested()

    function showNotification(text, isError) {
        if (!text)
            return
        notificationText = text
        notificationIsError = isError
        notificationTimer.restart()
    }

    function reloadSelectedService() {
        if (selectedUnit.length === 0) {
            selectedInfo = ({})
            return
        }

        selectedInfo = serviceManager.serviceInfo(selectedUnit)
    }

    function reloadSelectedHistory() {
        if (selectedUnit.length === 0) {
            detailsPanel.history = []
            return
        }

        detailsPanel.history = serviceManager.historyForService(selectedUnit)
    }

    onSelectedUnitChanged: {
        reloadSelectedService()
        reloadSelectedHistory()
    }

    Connections {
        target: serviceManager

        function onServicesUpdated() {
            servicesPage.reloadSelectedService()
            servicesPage.reloadSelectedHistory()
        }

        function onActionFinished(unitName, action, success, message) {
            if (success) {
                servicesPage.showNotification("Служба " + unitName + ": действие «"
                                              + ServiceState.actionLabel(action)
                                              + "» выполнено", false)
            } else {
                servicesPage.showNotification("Служба " + unitName + ": " + message,
                                              true)
            }
        }

        function onLastErrorChanged() {
            if (serviceManager.lastError.length > 0)
                servicesPage.showNotification(serviceManager.lastError, true)
        }

        function onDatabaseChanged() {
            // Без БД показывать нечего: закрываем карточку службы, данные
            // которой больше не подтверждены PostgreSQL.
            if (!serviceManager.databaseAvailable)
                servicesPage.selectedUnit = ""
        }
    }

    Timer {
        id: notificationTimer

        interval: 6000
        onTriggered: servicesPage.notificationText = ""
    }

    ServicesToolbar {
        id: toolbar

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            margins: SizeConsts.pageMargin
        }

        onHomeRequested: servicesPage.homeRequested()
    }

    StateFilterBar {
        id: filterBar

        anchors {
            top: toolbar.bottom
            topMargin: 12
            left: parent.left
            right: parent.right
            leftMargin: SizeConsts.pageMargin
            rightMargin: SizeConsts.pageMargin
        }
    }

    Item {
        id: content

        anchors {
            top: filterBar.bottom
            topMargin: 12
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            leftMargin: SizeConsts.pageMargin
            rightMargin: SizeConsts.pageMargin
            bottomMargin: SizeConsts.pageMargin
        }

        ServiceListPanel {
            id: listPanel

            anchors {
                top: parent.top
                left: parent.left
                bottom: parent.bottom
            }

            width: detailsPanel.visible
                   ? parent.width - detailsPanel.width - 12
                   : parent.width
            selectedUnit: servicesPage.selectedUnit

            onUnitSelected: function (unit) {
                servicesPage.selectedUnit = unit
            }

            onActionRequested: function (unit, action) {
                serviceManager.performAction(unit, action)
            }
        }

        ServiceDetailsPanel {
            id: detailsPanel

            anchors {
                top: parent.top
                right: parent.right
                bottom: parent.bottom
            }

            width: 320
            visible: servicesPage.selectedUnit.length > 0
            unitInfo: servicesPage.selectedInfo
            onCloseRequested: servicesPage.selectedUnit = ""
        }
    }

    NotificationBanner {
        id: notification

        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: SizeConsts.pageMargin + 8
        }

        width: Math.min(720, servicesPage.width - 64)
        text: servicesPage.notificationText
        isError: servicesPage.notificationIsError
        onDismissed: servicesPage.notificationText = ""
    }
}
