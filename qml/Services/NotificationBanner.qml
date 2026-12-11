pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

// Всплывающее уведомление о результате действия или ошибке.
Rectangle {
    id: banner

    property string text: ""
    property bool isError: false

    signal dismissed()

    height: notificationLabel.implicitHeight + 22
    radius: 10
    visible: opacity > 0
    opacity: banner.text.length > 0 ? 1 : 0

    color: banner.isError ? Colors.dangerBgColor : Colors.successBgColor
    border.width: 1
    border.color: banner.isError ? Colors.dangerColor : Colors.successColor

    Behavior on opacity {
        NumberAnimation { duration: 180 }
    }

    // Цветная полоса слева.
    Rectangle {
        anchors {
            left: parent.left
            top: parent.top
            bottom: parent.bottom
            margins: 6
        }

        width: 3
        radius: 2
        color: banner.isError ? Colors.dangerColor : Colors.successColor
    }

    Text {
        id: notificationLabel

        anchors {
            left: parent.left
            leftMargin: 18
            right: parent.right
            rightMargin: 30
            verticalCenter: parent.verticalCenter
        }

        text: banner.text
        color: Colors.primaryTextColor
        font.pixelSize: 11
        wrapMode: Text.Wrap
    }

    Text {
        anchors {
            right: parent.right
            rightMargin: 10
            top: parent.top
            topMargin: 6
        }

        text: "×"
        color: Colors.secondaryTextColor
        font.pixelSize: 14
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: banner.dismissed()
    }
}
