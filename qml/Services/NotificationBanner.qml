import QtQuick
import "../../Constants"

// Всплывающее уведомление о результате действия или ошибке.
Rectangle {
    id: banner

    property string text: ""
    property bool isError: false

    signal dismissed()

    height: notificationLabel.implicitHeight + 20
    radius: 8
    visible: opacity > 0
    opacity: banner.text.length > 0 ? 1 : 0
    color: banner.isError ? "#DE6B3232" : "#DE24503F"
    border.width: 1
    border.color: banner.isError ? Colors.dangerColor : Colors.successColor

    Behavior on opacity {
        NumberAnimation {
            duration: 180
        }
    }

    Text {
        id: notificationLabel

        anchors {
            left: parent.left
            leftMargin: 14
            right: parent.right
            rightMargin: 14
            verticalCenter: parent.verticalCenter
        }

        text: banner.text
        color: Colors.primaryTextColor
        font.pixelSize: 11
        wrapMode: Text.Wrap
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: banner.dismissed()
    }
}
