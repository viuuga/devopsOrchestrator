pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import "../CommonElements"
import "../../Constants"

// Модальное окно добавления/удаления служб для выбранной группы.
Item {
    id: dialog

    property int groupId: -1
    property string groupName: ""
    property var memberSet: ({})
    property string savedStateFilter: "all"
    property string savedSearchText: ""

    signal membershipToggled(int groupId, string unitName, bool isMember)
    signal closed()

    visible: false

    Shortcut {
        sequence: "Escape"
        enabled: dialog.visible
        onActivated: dialog.close()
    }

    function open(targetGroupId, targetGroupName, members) {
        groupId = targetGroupId
        groupName = targetGroupName
        var map = {}
        if (members) {
            for (var i = 0; i < members.length; ++i)
                map[members[i].unitName] = true
        }
        memberSet = map
        savedStateFilter = serviceManager.stateFilter
        savedSearchText = serviceManager.searchText
        searchField.text = ""
        serviceManager.stateFilter = "all"
        serviceManager.searchText = ""
        visible = true
        searchField.forceActiveFocus()
    }

    function close() {
        visible = false
        serviceManager.stateFilter = savedStateFilter
        serviceManager.searchText = savedSearchText
        closed()
    }

    function setMemberLocal(unitName, added) {
        var copy = Object.assign({}, memberSet)
        if (added)
            copy[unitName] = true
        else
            delete copy[unitName]
        memberSet = copy
    }

    Rectangle {
        anchors.fill: parent
        color: Colors.overlayColor

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            preventStealing: true
            onWheel: function (wheel) { wheel.accepted = true }
            onClicked: dialog.close()
        }
    }

    Rectangle {
        id: card

        width: Math.min(parent.width - 80, 560)
        height: Math.min(parent.height - 80, 580)
        anchors.centerIn: parent
        radius: SizeConsts.panelRadius
        color: Colors.panelColor
        border.width: 1
        border.color: Colors.panelBorderColor
        clip: true

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            preventStealing: true
            onWheel: function (wheel) { wheel.accepted = true }
        }

        Item {
            id: header

            anchors {
                top: parent.top
                left: parent.left
                right: parent.right
            }
            height: 54

            Column {
                anchors {
                    left: parent.left
                    leftMargin: 20
                    right: closeBtn.left
                    rightMargin: 12
                    verticalCenter: parent.verticalCenter
                }
                spacing: 2

                Text {
                    width: parent.width
                    text: "Службы в группе «" + dialog.groupName + "»"
                    color: Colors.primaryTextColor
                    font.pixelSize: 14
                    font.bold: true
                    elide: Text.ElideRight
                }

                Text {
                    text: "Нажмите на службу, чтобы добавить или убрать её из группы"
                    color: Colors.secondaryTextColor
                    font.pixelSize: 10
                }
            }

            ActionButton {
                id: closeBtn

                anchors {
                    right: parent.right
                    rightMargin: 16
                    verticalCenter: parent.verticalCenter
                }
                height: 28
                compact: true
                text: "Готово"
                primary: true
                onClicked: dialog.close()
            }
        }

        Rectangle {
            id: divider

            anchors {
                top: header.bottom
                left: parent.left
                right: parent.right
            }
            height: 1
            color: Colors.panelBorderColor
        }

        SearchField {
            id: searchField

            anchors {
                top: divider.bottom
                topMargin: 12
                left: parent.left
                right: parent.right
                leftMargin: 16
                rightMargin: 16
            }
            height: 34
            placeholderText: "Поиск службы по имени или описанию..."
            onTextChanged: serviceManager.searchText = text
        }

        ListView {
            id: serviceList

            anchors {
                top: searchField.bottom
                topMargin: 10
                left: parent.left
                right: parent.right
                bottom: parent.bottom
                leftMargin: 16
                rightMargin: 16
                bottomMargin: 16
            }
            clip: true
            spacing: 6
            ScrollBar.vertical: AppScrollBar {}
            model: serviceManager.services

            delegate: Rectangle {
                id: row

                required property var model

                readonly property bool isMember: dialog.memberSet[model.unitName] === true

                width: ListView.view.width - 14
                height: 52
                radius: 8
                color: {
                    if (isMember)
                        return Colors.itemSelectedColor
                    if (rowMouse.containsMouse)
                        return Colors.panelHoverColor
                    return Colors.inputColor
                }
                border.width: 1
                border.color: isMember
                              ? Colors.accentColor
                              : (rowMouse.containsMouse ? Colors.accentColor
                                                        : Colors.panelBorderColor)

                MouseArea {
                    id: rowMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        var next = !row.isMember
                        dialog.setMemberLocal(row.model.unitName, next)
                        dialog.membershipToggled(dialog.groupId, row.model.unitName, next)
                    }
                }

                Rectangle {
                    id: checkBox

                    anchors {
                        left: parent.left
                        leftMargin: 12
                        verticalCenter: parent.verticalCenter
                    }
                    width: 18
                    height: 18
                    radius: 4
                    color: row.isMember ? Colors.accentColor : "transparent"
                    border.width: 1.5
                    border.color: row.isMember ? Colors.accentColor : Colors.secondaryTextColor

                    Text {
                        anchors.centerIn: parent
                        visible: row.isMember
                        text: "✓"
                        color: Colors.buttonTextColor
                        font.pixelSize: 11
                        font.bold: true
                    }
                }

                Column {
                    anchors {
                        left: checkBox.right
                        leftMargin: 10
                        right: stateLabel.left
                        rightMargin: 10
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: 2

                    Text {
                        width: parent.width
                        text: row.model.unitName
                        color: Colors.primaryTextColor
                        font.pixelSize: 12
                        font.bold: row.isMember
                        elide: Text.ElideRight
                    }

                    Text {
                        width: parent.width
                        text: row.model.description && row.model.description.length > 0
                              ? row.model.description
                              : "Описание отсутствует"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 9
                        elide: Text.ElideRight
                    }
                }

                Text {
                    id: stateLabel

                    anchors {
                        right: parent.right
                        rightMargin: 12
                        verticalCenter: parent.verticalCenter
                    }
                    text: row.model.activeState
                    color: ServiceState.stateColor(row.model.activeState)
                    font.pixelSize: 10
                    font.bold: true
                }
            }
        }
    }
}
