pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

// Строка группы скриптов: название, каталог запуска, счётчик скриптов.
Rectangle {
    id: groupDelegate

    // ListView передаёт объект модели в обязательное свойство.
    required property var modelData

    property bool isSelected: false

    signal selected(int groupId)
    signal removeRequested(int groupId)

    height: 68
    radius: 8

    color: {
        if (isSelected)
            return Qt.lighter(Colors.panelColor, 1.22)
        if (hoverArea.containsMouse)
            return Qt.lighter(Colors.panelColor, 1.12)
        return Colors.chipColor
    }

    border.width: 1
    border.color: isSelected ? Colors.accentColor
                             : (hoverArea.containsMouse ? Colors.panelBorderColor
                                                        : Colors.dividerColor)

    Behavior on color {
        ColorAnimation { duration: 130 }
    }

    MouseArea {
        id: hoverArea

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor

        onClicked: groupDelegate.selected(groupDelegate.modelData.id)
    }

    Text {
        id: countValue

        anchors {
            right: removeButton.left
            rightMargin: 10
            bottom: parent.verticalCenter
            bottomMargin: 1
        }

        width: 36
        horizontalAlignment: Text.AlignRight
        text: String(groupDelegate.modelData.scriptCount)
        color: Colors.accentColor
        font.pixelSize: 13
        font.bold: true
    }

    Text {
        anchors {
            top: countValue.bottom
            topMargin: 1
            horizontalCenter: countValue.horizontalCenter
        }

        text: "скр."
        color: Colors.secondaryTextColor
        font.pixelSize: 8
    }

    Column {
        id: infoColumn

        anchors {
            left: parent.left
            leftMargin: 16
            right: countValue.left
            rightMargin: 12
            verticalCenter: parent.verticalCenter
        }

        spacing: 3

        Text {
            width: parent.width
            text: groupDelegate.modelData.name
            color: Colors.primaryTextColor
            font.pixelSize: 12
            font.bold: groupDelegate.isSelected
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            text: groupDelegate.modelData.workDirectory.length > 0
                  ? groupDelegate.modelData.workDirectory
                  : "каталог запуска не задан"
            color: Colors.secondaryTextColor
            font.pixelSize: 9
            elide: Text.ElideMiddle
        }
    }

    Text {
        id: removeButton

        anchors {
            right: parent.right
            rightMargin: 14
            verticalCenter: parent.verticalCenter
        }

        text: "×"
        color: Colors.dangerColor
        font.pixelSize: 16
        visible: hoverArea.containsMouse || groupDelegate.isSelected

        MouseArea {
            anchors.fill: parent
            anchors.margins: -6
            cursorShape: Qt.PointingHandCursor

            onClicked: groupDelegate.removeRequested(groupDelegate.modelData.id)
        }
    }
}
