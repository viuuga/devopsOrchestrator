pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import "../CommonElements"
import "../Containers"
import "../Services"
import "../../Constants"

// Страница управления контейнерами Docker и Podman.
//
// Список читается из PostgreSQL (таблица CONTAINER). Опрос docker/podman и
// действия над контейнерами выполняются в фоновом потоке ContainerWorker.
Item {
    id: containersPage

    property string notificationText: ""
    property bool notificationIsError: false

    signal homeRequested()
    signal openContainerRequested(string id)

    function showNotification(text, isError) {
        if (!text)
            return
        notificationText = text
        notificationIsError = isError
        notificationTimer.restart()
    }

    onVisibleChanged: {
        if (visible)
            containerService.refresh()
    }

    Connections {
        target: containerService

        function onLastErrorChanged() {
            if (containerService.lastError.length > 0)
                containersPage.showNotification(containerService.lastError, true)
        }

        function onContainersChanged() {
            if (containerService.containers.length === 0
                    && containerService.databaseAvailable
                    && !containerService.busy) {
                // Пустой список — это нормальное состояние: движков может не
                // быть или контейнеров нет. Ничего не показываем.
            }
        }
    }

    Timer {
        id: notificationTimer

        interval: 6000
        onTriggered: containersPage.notificationText = ""
    }

    Item {
        id: toolbar

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            margins: SizeConsts.pageMargin
        }

        height: 40

        ActionButton {
            id: homeButton

            anchors {
                left: parent.left
                verticalCenter: parent.verticalCenter
            }

            height: 34
            text: "← Главная"
            onClicked: containersPage.homeRequested()
        }

        Column {
            anchors {
                left: homeButton.right
                leftMargin: 12
                verticalCenter: parent.verticalCenter
            }

            spacing: 2

            Text {
                text: "Контейнеры"
                color: Colors.primaryTextColor
                font.pixelSize: 20
                font.bold: true
            }

            Text {
                text: containerService.containers.length + " шт. · "
                      + (containerService.dockerAvailable ? "docker" : "docker: нет")
                      + " · "
                      + (containerService.podmanAvailable ? "podman" : "podman: нет")
                color: (containerService.dockerAvailable
                        || containerService.podmanAvailable)
                       ? Colors.secondaryTextColor : Colors.warningColor
                font.pixelSize: 10
            }
        }

        Row {
            anchors {
                right: parent.right
                verticalCenter: parent.verticalCenter
            }

            spacing: 8

            ActionButton {
                height: 34
                text: "Создать контейнер"
                primary: true
                onClicked: createContainerDialog.open()
            }

            ActionButton {
                height: 34
                text: containerService.busy ? "Опрос..." : "Обновить"
                enabled: !containerService.busy
                onClicked: containerService.refresh()
            }
        }
    }

    Rectangle {
        id: panel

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

                text: "Контейнеры (docker и podman)"
                color: Colors.secondaryTextColor
                font.pixelSize: 10
                font.bold: true
            }
        }

        ListView {
            id: containerList

            anchors {
                top: listHeader.bottom
                left: parent.left
                right: parent.right
                bottom: parent.bottom
            }

            clip: true
            spacing: 8
            model: containerService.containers
            ScrollBar.vertical: AppScrollBar {}

            delegate: ContainerDelegate {
                width: ListView.view.width

                onActionRequested: function (id, action) {
                    containerService.containerAction(id, action)
                }
                onOpenRequested: function (id) {
                    containersPage.openContainerRequested(id)
                }
                onAttachScriptGroupRequested: function (id, groupId) {
                    containerService.attachScriptGroup(id, groupId)
                }
                onDetachScriptGroupRequested: function (id, groupId) {
                    containerService.detachScriptGroup(id, groupId)
                }
            }
        }

        Text {
            anchors.centerIn: parent
            width: parent.width - 60
            visible: containerList.count === 0
            text: !containerService.databaseAvailable
                  ? (containerService.databaseError.length > 0
                     ? "Нет подключения к PostgreSQL: "
                       + containerService.databaseError
                     : "Нет подключения к PostgreSQL.")
                  : (!containerService.dockerAvailable
                     && !containerService.podmanAvailable
                     ? "docker и podman не найдены в PATH.\n"
                       + "Установите движок контейнеров и нажмите «Обновить»."
                     : "Контейнеров нет (в том числе остановленных).")
            color: Colors.secondaryTextColor
            font.pixelSize: 11
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }
    }

    CreateContainerDialog {
        id: createContainerDialog

        anchors.fill: parent

        onCreateRequested: function (engine, image, name, dockerfilePath, buildContext) {
            containerService.createContainer(engine, image, name, dockerfilePath, buildContext)
        }

        onPullRequested: function (engine, image) {
            containerService.pullImage(engine, image)
        }

        onRefreshImagesRequested: containerService.refreshImages()

        onCancelled: createContainerDialog.close()
    }

    Connections {
        target: containerService

        function onContainerCreated(success, message) {
            containersPage.showNotification(message, !success)
            if (success)
                createContainerDialog.close()
            else
                createContainerDialog.showError(message)
        }

        function onImagePulled(success, message) {
            containersPage.showNotification(message, !success)
        }
    }

    NotificationBanner {
        id: notification

        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: SizeConsts.pageMargin + 8
        }

        width: Math.min(720, containersPage.width - 64)
        text: containersPage.notificationText
        isError: containersPage.notificationIsError
        onDismissed: containersPage.notificationText = ""
    }
}
