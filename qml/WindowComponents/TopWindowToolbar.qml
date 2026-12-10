import QtQuick
import QtQuick.Window

import "../CommonElements"
import "../../Constants"

Rectangle {
    id: topWindowToolbar

    signal sudoLoginRequested()

    color: Colors.topToolbarColor

    topLeftRadius: SizeConsts.panelRadius
    topRightRadius: SizeConsts.panelRadius
    height: SizeConsts.windowTopToolbarHeight

    MouseArea {
        anchors.fill: parent
        onPressed: function (event) {
            Window.window.startSystemMove()
        }
    }

    Row {
        id: windowButtons

        spacing: 5
        anchors {
            top: parent.top
            right: parent.right
            bottom: parent.bottom

            leftMargin: spacing
            rightMargin: spacing
        }

        Repeater {
            model: ["minimizeWindowAction", "maximizeWindowAction", "closeWindowAction"]

            Item {
                width: parent.parent.height
                height: parent.parent.height

                ButtonToolbarWindow {
                    anchors.centerIn: parent
                    state: modelData
                }
            }
        }
    }

    Text {
        id: titleLabel

        text: StringConsts.title
        color: Colors.primaryTextColor
        font.pixelSize: 12
        font.bold: true
        verticalAlignment: Text.AlignVCenter

        anchors {
            left: parent.left
            leftMargin: 12
        }

        height: parent.height
    }

    ActionButton {
        id: sudoLoginButton

        visible: sudoSession.required && !sudoSession.authenticated
        anchors {
            left: titleLabel.right
            leftMargin: 12
            verticalCenter: parent.verticalCenter
        }

        height: 22
        compact: true
        text: "Ввести пароль sudo"
        onClicked: topWindowToolbar.sudoLoginRequested()
    }

    function hideButtons() {
        hideButtonsAnimation.start()
    }

    function showButtons() {
        showButtonsAnimation.start()
    }

    NumberAnimation {
        id: hideButtonsAnimation

        target: windowButtons
        property: "opacity"
        duration: 300
        easing.type: Easing.InOutQuad
        to: 0
    }

    NumberAnimation {
        id: showButtonsAnimation

        target: windowButtons
        property: "opacity"
        duration: 300
        easing.type: Easing.InOutQuad
        to: 1
    }
}
