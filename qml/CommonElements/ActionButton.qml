pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

// Основная кнопка приложения.
//
// Варианты: `primary` — акцентное действие, `danger` — разрушительное,
// `compact` — компактный размер. Плавная подсветка при наведении/нажатии.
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

    readonly property color accentBorder: danger ? Colors.dangerColor
                                                 : Colors.accentColor

    implicitWidth: label.implicitWidth + (compact ? 18 : 28)
    implicitHeight: compact ? 26 : 34
    radius: compact ? 6 : 8
    opacity: enabled ? 1 : 0.38

    color: {
        if (!enabled)
            return Colors.buttonDisabledColor
        if (pointerArea.pressed)
            return Qt.darker(control.baseColor, 1.25)
        if (pointerArea.containsMouse)
            return Qt.lighter(control.baseColor, 1.14)
        return control.baseColor
    }

    border.width: 1
    border.color: {
        if (!enabled)
            return Colors.panelBorderColor
        if (pointerArea.containsMouse || pointerArea.pressed)
            return control.accentBorder
        if (control.primary || control.danger)
            return control.accentBorder
        return Colors.panelBorderColor
    }

    scale: enabled && pointerArea.pressed ? 0.97 : 1.0

    Text {
        id: label

        anchors.centerIn: parent
        text: control.text
        color: control.primary ? Colors.buttonTextColor : Colors.primaryTextColor
        font.pixelSize: control.compact ? 10 : 12
        font.bold: control.primary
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
        ColorAnimation { duration: 140 }
    }

    Behavior on border.color {
        ColorAnimation { duration: 140 }
    }

    Behavior on scale {
        NumberAnimation { duration: 100; easing.type: Easing.OutCubic }
    }
}
