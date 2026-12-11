pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import "../../Constants"

// Полоса быстрой вертикальной прокрутки в стиле Stitch (Dark & Light).
ScrollBar {
    id: control

    policy: ScrollBar.AsNeeded
    width: 10
    padding: 2

    contentItem: Rectangle {
        implicitWidth: 6
        radius: 3
        color: control.pressed
               ? Colors.accentColor
               : (control.hovered ? Colors.secondaryTextColor : Colors.panelBorderColor)
        opacity: control.active || control.hovered || control.pressed ? 0.95 : 0.65

        Behavior on color {
            ColorAnimation { duration: 120 }
        }
    }

    background: Rectangle {
        implicitWidth: 10
        color: "transparent"
    }
}
