import QtQuick
import "qml/WindowComponents"
import "qml/Pages"
import "Constants"

Rectangle {
    id: rootWindow
    width: 1180
    height: 760
    color: Colors.rootWindowColor

    // Текущий раздел. При запуске открывается страница выбора вкладок.
    property string currentPage: "home"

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
