pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

// Основная кнопка приложения в стиле Stitch (Dark & Light).
// Варианты: `primary` — акцентное действие, `danger` — разрушительное,
// `compact` — компактный размер.
Rectangle {
    id: control

    property string text: ""
    property bool primary: false
    property bool danger: false
    property bool compact: false

    signal clicked()

    readonly property color baseColor: danger
                                        ? Colors.dangerButtonColor
                                        : (primary ? Colors.accentColor
                                                   : Colors.buttonColor)

    readonly property color hoverColor: danger
                                         ? Colors.dangerBgColor
                                         : (primary ? Qt.lighter(Colors.accentColor, 1.08)
                                                    : Colors.panelHoverColor)

    readonly property color accentBorder: danger ? Colors.dangerColor
                                                 : Colors.accentColor

    implicitWidth: label.implicitWidth + (compact ? 18 : 28)
    implicitHeight: compact ? 28 : 34
    radius: compact ? 6 : 8
    opacity: enabled ? 1.0 : 0.65

    color: {
        if (!enabled)
            return Colors.buttonDisabledColor
        if (pointerArea.pressed)
            return Qt.darker(control.baseColor, 1.08)
        if (pointerArea.containsMouse)
            return control.hoverColor
        return control.baseColor
    }

    border.width: primary ? 0 : 1
    border.color: {
        if (!enabled)
            return Colors.panelBorderColor
        if (control.danger)
            return Colors.dangerColor
        if (pointerArea.containsMouse || pointerArea.pressed)
            return Colors.accentColor
        return Colors.panelBorderColor
    }

    scale: enabled && pointerArea.pressed ? 0.98 : 1.0

    Text {
        id: label

        anchors.centerIn: parent
        text: control.text
        color: {
            if (!control.enabled)
                return Colors.secondaryTextColor
            if (control.primary)
                return Colors.buttonTextColor
            if (control.danger)
                return Colors.dangerColor
            return Colors.primaryTextColor
        }
        font.pixelSize: control.compact ? 11 : 13
        font.weight: control.primary ? Font.DemiBold : Font.Medium
        elide: Text.ElideRight
        width: parent.width - 12
        horizontalAlignment: Text.AlignHCenter
    }

    MouseArea {
        id: pointerArea

        anchors.fill: parent
        hoverEnabled: true
        enabled: control.enabled
        cursorShape: control.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: control.clicked()
    }

    Behavior on color {
        ColorAnimation { duration: 120 }
    }

    Behavior on border.color {
        ColorAnimation { duration: 120 }
    }

    Behavior on scale {
        NumberAnimation { duration: 100; easing.type: Easing.OutCubic }
    }
}
