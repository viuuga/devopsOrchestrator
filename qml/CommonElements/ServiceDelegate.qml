pragma ComponentBehavior: Bound

import QtQuick
import "../../Constants"

Rectangle {
    id: serviceDelegate

    // ListView передаёт объект модели в обязательное свойство. Это явное
    // объявление избавляет от неявного контекстного свойства model.
    required property var model

    property string unitName: ""
    property string description: ""
    property string activeState: "inactive"
    property string subState: "dead"
    property string unitFileState: ""
    property string loadState: ""
    property bool canStart: false
    property bool canStop: false
    property bool canReload: false
    property bool isSelected: false

    signal selected(string unitName)
    signal actionRequested(string unitName, string action)

    height: SizeConsts.serviceRowHeight + 8
    radius: 8

    color: {
        if (isSelected)
            return Qt.lighter(Colors.panelColor, 1.22)
        if (hoverArea.containsMouse)
            return Qt.lighter(Colors.panelColor, 1.14)
        return Colors.chipColor
    }

    border.width: 1
    border.color: {
        if (isSelected)
            return Colors.accentColor
        if (hoverArea.containsMouse)
            return Colors.panelBorderColor
        return Colors.dividerColor
    }

    Behavior on color {
        ColorAnimation { duration: 130 }
    }

    Behavior on border.color {
        ColorAnimation { duration: 130 }
    }

    MouseArea {
        id: hoverArea

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: serviceDelegate.selected(serviceDelegate.unitName)
    }

    Rectangle {
        id: statusDot

        width: 8
        height: 8
        radius: 4
        color: ServiceState.stateColor(serviceDelegate.activeState)

        anchors {
            left: parent.left
            leftMargin: 16
            verticalCenter: parent.verticalCenter
        }
    }

    Column {
        id: infoColumn

        anchors {
            left: statusDot.right
            leftMargin: 12
            right: stateColumn.left
            rightMargin: 12
            verticalCenter: parent.verticalCenter
        }

        spacing: 3

        Text {
            width: parent.width
            text: serviceDelegate.unitName
            color: Colors.primaryTextColor
            font.pixelSize: 12
            font.bold: serviceDelegate.isSelected
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            text: serviceDelegate.description.length > 0
                  ? serviceDelegate.description
                  : "Без описания"
            color: Colors.secondaryTextColor
            font.pixelSize: 10
            elide: Text.ElideRight
        }
    }

    Column {
        id: stateColumn

        width: 118

        anchors {
            right: actionRow.left
            rightMargin: 14
            verticalCenter: parent.verticalCenter
        }

        spacing: 3

        Text {
            width: parent.width
            text: ServiceState.stateLabel(serviceDelegate.activeState,
                                    serviceDelegate.subState)
            color: ServiceState.stateColor(serviceDelegate.activeState)
            font.pixelSize: 11
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            text: "автозапуск: " + ServiceState.fileStateLabel(serviceDelegate.unitFileState)
            color: Colors.secondaryTextColor
            font.pixelSize: 9
            elide: Text.ElideRight
        }
    }

    Row {
        id: actionRow

        anchors {
            right: parent.right
            rightMargin: 16
            verticalCenter: parent.verticalCenter
        }

        spacing: 6
        opacity: hoverArea.containsMouse || serviceDelegate.isSelected ? 1 : 0.55

        ActionButton {
            width: 56
            height: 26
            compact: true
            text: "Старт"
            enabled: serviceDelegate.canStart
            onClicked: serviceDelegate.actionRequested(serviceDelegate.unitName,
                                                      "start")
        }

        ActionButton {
            width: 48
            height: 26
            compact: true
            text: "Стоп"
            enabled: serviceDelegate.canStop
            onClicked: serviceDelegate.actionRequested(serviceDelegate.unitName,
                                                      "stop")
        }

        ActionButton {
            width: 64
            height: 26
            compact: true
            text: "Рестарт"
            enabled: serviceDelegate.canStop
            onClicked: serviceDelegate.actionRequested(serviceDelegate.unitName,
                                                      "restart")
        }
    }

}
