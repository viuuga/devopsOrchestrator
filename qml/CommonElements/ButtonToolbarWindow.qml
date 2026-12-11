pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import "../../Constants"

Rectangle {
    id: buttonToolbarWindow

    // state: closeWindowAction / minimizeWindowAction / maximizeWindowAction
    state: "closeWindowAction"

    width: 28
    height: 28
    radius: 6

    readonly property bool isClose: state === "closeWindowAction"

    color: {
        if (buttonToolbarWindowArea.containsMouse || buttonToolbarWindowArea.pressed)
            return isClose ? Colors.dangerBgColor : Colors.panelHoverColor
        return "transparent"
    }

    Text {
        anchors.centerIn: parent
        text: {
            if (buttonToolbarWindow.state === "minimizeWindowAction")
                return "—"
            if (buttonToolbarWindow.state === "maximizeWindowAction")
                return "□"
            return "×"
        }
        color: {
            if (buttonToolbarWindow.isClose && (buttonToolbarWindowArea.containsMouse || buttonToolbarWindowArea.pressed))
                return Colors.dangerColor
            return Colors.secondaryTextColor
        }
        font.pixelSize: buttonToolbarWindow.isClose ? 16 : 12
        font.weight: Font.Medium
    }

    function trigger() {
        if (state === "minimizeWindowAction") {
            Window.window.showMinimized()
        } else if (state === "maximizeWindowAction") {
            if (Window.window.visibility === Window.Maximized)
                Window.window.showNormal()
            else
                Window.window.showMaximized()
        } else {
            Window.window.close()
        }
    }

    MouseArea {
        id: buttonToolbarWindowArea

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: buttonToolbarWindow.trigger()
    }

    Behavior on color {
        ColorAnimation { duration: 120 }
    }
}
