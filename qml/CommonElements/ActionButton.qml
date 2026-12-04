import QtQuick
import "../../Constants"

Rectangle {
    id: control

    property string text: ""
    property bool primary: false
    property bool danger: false
    property bool compact: false

    signal clicked()

    readonly property color baseColor: danger
                                        ? Colors.dangerButtonColor
                                        : (primary ? Colors.accentColor : Colors.buttonColor)

    implicitWidth: label.implicitWidth + (compact ? 18 : 28)
    implicitHeight: compact ? 26 : 34
    radius: 7
    opacity: enabled ? 1 : 0.38

    color: {
        if (!enabled)
            return Colors.buttonDisabledColor
        if (pointerArea.pressed)
            return Qt.darker(baseColor, 1.25)
        if (pointerArea.containsMouse)
            return Qt.lighter(baseColor, 1.15)
        return baseColor
    }

    border.width: primary || danger ? 0 : 1
    border.color: Colors.panelBorderColor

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
        ColorAnimation {
            duration: 120
        }
    }
}
