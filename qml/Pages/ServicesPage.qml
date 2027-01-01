import QtQuick
import "../Services"
import "../../Constants"

Item {
    id: servicesPage

    property string activeView: "groups" // "groups" (по умолчанию) | "services"
    property int selectedGroupId: -1
    property string selectedUnit: ""
    property var selectedInfo: ({})
    property string notificationText: ""
    property bool notificationIsError: false

    readonly property var selectedGroup: {
        var list = serviceManager.serviceGroups
        for (var i = 0; i < list.length; ++i) {
            if (list[i].id === selectedGroupId)
                return list[i]
        }
        return null
    }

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
            // которой больше не подтверждены SQLite.
            if (!serviceManager.databaseAvailable) {
                servicesPage.selectedUnit = ""
                servicesPage.selectedGroupId = -1
            }
        }

        function onServiceGroupsChanged() {
            // Если выбранная группа была удалена, сбрасываем выбор.
            if (servicesPage.selectedGroupId > 0 && servicesPage.selectedGroup === null)
                servicesPage.selectedGroupId = -1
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

        activeView: servicesPage.activeView
        onHomeRequested: servicesPage.homeRequested()
        onViewChanged: function (view) {
            servicesPage.activeView = view
            if (view === "groups")
                serviceManager.searchText = ""
        }
    }

    // =========================================================================
    // Вкладка «Группы» (открывается по умолчанию)
    // =========================================================================
    Item {
        id: groupsContent

        visible: servicesPage.activeView === "groups"

        anchors {
            top: toolbar.bottom
            topMargin: 12
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            leftMargin: SizeConsts.pageMargin
            rightMargin: SizeConsts.pageMargin
            bottomMargin: SizeConsts.pageMargin
        }

        ServiceGroupListPanel {
            id: groupListPanel

            anchors {
                top: parent.top
                left: parent.left
                bottom: parent.bottom
            }
            width: 340
            groups: serviceManager.serviceGroups
            selectedGroupId: servicesPage.selectedGroupId
            searchText: toolbar.groupSearchText

            onGroupSelected: function (groupId) {
                servicesPage.selectedGroupId = groupId
            }

            onCreateGroupRequested: createGroupDialog.open()

            onRemoveGroupRequested: function (groupId) {
                if (serviceManager.removeServiceGroup(groupId)) {
                    if (servicesPage.selectedGroupId === groupId)
                        servicesPage.selectedGroupId = -1
                    servicesPage.showNotification("Группа служб удалена", false)
                }
            }
        }

        ServiceGroupDetailsPanel {
            id: groupDetailsPanel

            anchors {
                top: parent.top
                left: groupListPanel.right
                leftMargin: 12
                right: parent.right
                bottom: parent.bottom
            }
            groupInfo: servicesPage.selectedGroup

            onGroupActionRequested: function (groupId, action) {
                serviceManager.performGroupAction(groupId, action)
            }

            onAddServicesRequested: function (groupId) {
                var grp = servicesPage.selectedGroup
                if (grp)
                    addServicesDialog.open(groupId, grp.name, grp.members)
            }

            onRemoveServiceRequested: function (groupId, unitName) {
                serviceManager.removeServiceFromGroup(groupId, unitName)
            }

            onServiceActionRequested: function (unitName, action) {
                serviceManager.performAction(unitName, action)
            }

            onOpenAllServicesRequested: servicesPage.activeView = "services"
        }
    }

    // =========================================================================
    // Вкладка «Все службы»
    // =========================================================================
    StateFilterBar {
        id: filterBar

        visible: servicesPage.activeView === "services"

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

        visible: servicesPage.activeView === "services"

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

    CreateServiceGroupDialog {
        id: createGroupDialog

        anchors.fill: parent
        z: 50

        onAccepted: function (name, description) {
            var newId = serviceManager.createServiceGroup(name, description)
            if (newId > 0) {
                createGroupDialog.close()
                servicesPage.selectedGroupId = newId
                servicesPage.showNotification("Группа «" + name + "» создана", false)
            }
        }

        onCancelled: createGroupDialog.close()
    }

    AddServicesToGroupDialog {
        id: addServicesDialog

        anchors.fill: parent
        z: 50

        onMembershipToggled: function (groupId, unitName, isMember) {
            if (isMember)
                serviceManager.addServiceToGroup(groupId, unitName)
            else
                serviceManager.removeServiceFromGroup(groupId, unitName)
        }
    }
}
