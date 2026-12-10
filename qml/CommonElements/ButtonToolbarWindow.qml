pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import "../../Constants"

Rectangle {
    id: buttonToolbarWindow

    readonly property real baseHeight: parent.height / 1.5

    // state: closeWindowAction / minimizeWindowAction / maximizeWindowAction
    height: {
        if (buttonToolbarWindowArea.pressed)
            return baseHeight * 1.3
        if (buttonToolbarWindowArea.containsMouse)
            return baseHeight * 1.2
        return baseHeight
    }
    width: height * 1.5

    radius: height / 3

    color: {
        if (buttonToolbarWindowArea.pressed)
            return Qt.darker(Colors.buttonToolbarWindowColor, 1.2)
        if (buttonToolbarWindowArea.containsMouse)
            return Qt.lighter(Colors.buttonToolbarWindowColor, 1.3)
        return Colors.buttonToolbarWindowColor
    }

    // Сохраняем совместимость: TopWindowToolbar задаёт `state`.
    // QML `state` — встроенное свойство Item; используем его как режим действия.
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

    state: "closeWindowAction"

    MouseArea {
        id: buttonToolbarWindowArea

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: buttonToolbarWindow.trigger()
    }

    Behavior on height {
        NumberAnimation {
            duration: 150
            easing.type: Easing.OutQuad
        }
    }

    Behavior on color {
        ColorAnimation {
            duration: 150
            easing.type: Easing.OutQuad
        }
    }
}
