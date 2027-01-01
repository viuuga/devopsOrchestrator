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
                return (Window.window && Window.window.visibility === Window.Maximized)
                       ? "❐" : "□"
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
        var w = Window.window
        if (!w)
            return
        if (state === "minimizeWindowAction") {
            w.showMinimized()
        } else if (state === "maximizeWindowAction") {
            if (w.visibility === Window.Maximized)
                w.showNormal()
            else
                w.showMaximized()
        } else {
            w.close()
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
