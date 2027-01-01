import QtQuick
import "qml/CommonElements"
import "qml/WindowComponents"
import "qml/Pages"
import "qml/Scripts"
import "qml/Containers"
import "Constants"

Rectangle {
    id: rootWindow
    width: 1180
    height: 760
    color: Colors.rootWindowColor

    // Текущий раздел. При запуске открывается страница выбора вкладок.
    property string currentPage: "home"

    // Выбранная сущность для отдельных страниц.
    property int scriptDetailsId: 0
    property string containerDetailsId: ""

    readonly property int cornerRadius: 10
    readonly property bool windowDecorated: Window.window ? Window.window.visibility
                                                            !== Window.FullScreen
                                                            && Window.window.visibility
                                                            !== Window.Maximized : true

    radius: windowDecorated ? cornerRadius : 0

    layer.enabled: true
    layer.samples: 8

    TopWindowToolbar {
        id: topWindowToolbar

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
        }

        onSudoLoginRequested: sudoPasswordDialog.open()
    }

    HomePage {
        id: homePage

        visible: rootWindow.currentPage === "home"

        anchors {
            top: topWindowToolbar.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        onOpenServices: rootWindow.currentPage = "services"
        onOpenScripts: rootWindow.currentPage = "scripts"
        onOpenContainers: rootWindow.currentPage = "containers"
    }

    ServicesPage {
        id: servicesPage

        visible: rootWindow.currentPage === "services"

        anchors {
            top: topWindowToolbar.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        onHomeRequested: rootWindow.currentPage = "home"
    }

    ScriptsPage {
        id: scriptsPage

        visible: rootWindow.currentPage === "scripts"

        anchors {
            top: topWindowToolbar.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        onHomeRequested: rootWindow.currentPage = "home"
        onOpenScriptRequested: function (scriptId) {
            rootWindow.scriptDetailsId = scriptId
            rootWindow.currentPage = "scriptDetails"
        }
    }

    ScriptDetailsPage {
        id: scriptDetailsPage

        visible: rootWindow.currentPage === "scriptDetails"

        anchors {
            top: topWindowToolbar.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        scriptId: rootWindow.scriptDetailsId

        onBackRequested: rootWindow.currentPage = "scripts"
    }

    ContainersPage {
        id: containersPage

        visible: rootWindow.currentPage === "containers"

        anchors {
            top: topWindowToolbar.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        onHomeRequested: rootWindow.currentPage = "home"
        onOpenContainerRequested: function (id) {
            rootWindow.containerDetailsId = id
            rootWindow.currentPage = "containerDetails"
        }
    }

    ContainerDetailsPage {
        id: containerDetailsPage

        visible: rootWindow.currentPage === "containerDetails"

        anchors {
            top: topWindowToolbar.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        containerId: rootWindow.containerDetailsId

        onBackRequested: rootWindow.currentPage = "containers"
    }

    SudoPasswordDialog {
        id: sudoPasswordDialog

        anchors.fill: parent
        z: 100
        busy: sudoSession.busy
        onAccepted: function (password, remember) {
            sudoSession.authenticate(password, remember)
        }
        onCancelled: sudoPasswordDialog.close()
    }

    Connections {
        target: sudoSession

        function onAuthenticatedChanged() {
            if (!sudoSession.authenticated)
                return

            sudoPasswordDialog.close()
            // После авторизации запускаем фоновый опрос, который был
            // отложен до появления пароля.
            serviceManager.refresh()
            containerService.refresh()
        }

        function onAuthenticationFailed(message) {
            if (!sudoPasswordDialog.visible)
                sudoPasswordDialog.open()
            sudoPasswordDialog.showError(message)
        }
    }

    Component.onCompleted: {
        // callLater: окно уже показано, и поле пароля получает фокус.
        // Если идёт автопроверка сохранённого пароля (busy), диалог не открываем.
        if (sudoSession.required && !sudoSession.authenticated && !sudoSession.busy)
            Qt.callLater(function () { sudoPasswordDialog.open() })
    }

    WindowResizebleItem {
        visible: windowDecorated
    }

    SequentialAnimation {
        id: hideToolbar

        ScriptAction {
            script: topWindowToolbar.hideButtons()
        }

        PauseAnimation {
            duration: 100
        }

        ParallelAnimation {
            NumberAnimation {
                target: topWindowToolbar
                property: "opacity"
                duration: 450
                easing.type: Easing.InOutQuad

                to: 0
            }

            NumberAnimation {
                target: topWindowToolbar
                property: "height"
                duration: 500
                easing.type: Easing.InOutQuad

                to: 0
            }
        }
    }

    ParallelAnimation {
        id: showToolbar

        ParallelAnimation {
            NumberAnimation {
                target: topWindowToolbar
                property: "opacity"
                duration: 450
                easing.type: Easing.InOutQuad

                to: 1
            }

            NumberAnimation {
                target: topWindowToolbar
                property: "height"
                duration: 500
                easing.type: Easing.InOutQuad
                to: SizeConsts.windowTopToolbarHeight
            }
        }

        SequentialAnimation {

            PauseAnimation {
                duration: 200
            }

            ScriptAction {
                script: topWindowToolbar.showButtons()
            }
        }
    }

    Shortcut {
        sequence: "F11"
        onActivated: {
            var w = rootWindow.Window.window
            if (!w)
                return
            if (w.visibility === Window.FullScreen) {
                w.showNormal()
                showToolbar.start()
            } else {
                w.showFullScreen()
                hideToolbar.start()
            }
        }
    }
}
