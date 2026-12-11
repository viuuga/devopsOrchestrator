pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import "../CommonElements"
import "../../Constants"

// Модальное окно создания bash-скрипта (Stitch Dark & Light).
Item {
    id: dialog

    property string groupName: ""

    signal accepted(string name, string body, string description)
    signal cancelled()

    visible: false

    function open(groupName) {
        dialog.groupName = groupName
        nameInput.text = ""
        bodyInput.text = ""
        descriptionInput.text = ""
        errorLabel.text = ""
        visible = true
        nameInput.forceActiveFocus()
    }

    function close() {
        visible = false
    }

    function showError(message) {
        errorLabel.text = message
    }

    Rectangle {
        anchors.fill: parent
        color: Colors.overlayColor

        MouseArea {
            anchors.fill: parent
            onClicked: dialog.cancelled()
        }
    }

    Rectangle {
        id: card

        width: 580
        height: mainCol.implicitHeight
        anchors.centerIn: parent
        radius: SizeConsts.panelRadius
        color: Colors.panelColor
        border.width: 1
        border.color: Colors.panelBorderColor
        clip: true

        MouseArea {
            anchors.fill: parent
        }

        Column {
            id: mainCol

            width: parent.width

            // Шапка.
            Item {
                width: parent.width
                height: 54

                Row {
                    anchors {
                        left: parent.left
                        leftMargin: 20
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: 10

                    Text {
                        text: "Новый bash-скрипт"
                        color: Colors.primaryTextColor
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Rectangle {
                        height: 22
                        width: groupBadgeText.implicitWidth + 16
                        radius: 6
                        color: Colors.chipColor
                        anchors.verticalCenter: parent.verticalCenter

                        Text {
                            id: groupBadgeText
                            anchors.centerIn: parent
                            text: dialog.groupName.length > 0 ? dialog.groupName : "—"
                            color: Colors.chipTextColor
                            font.pixelSize: 11
                            font.weight: Font.Medium
                        }
                    }
                }

                Rectangle {
                    width: 28
                    height: 28
                    radius: 6
                    anchors {
                        right: parent.right
                        rightMargin: 14
                        verticalCenter: parent.verticalCenter
                    }
                    color: closeMouse.containsMouse ? Colors.panelHoverColor : "transparent"

                    Text {
                        anchors.centerIn: parent
                        text: "×"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 18
                    }

                    MouseArea {
                        id: closeMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: dialog.cancelled()
                    }
                }

                Rectangle {
                    anchors {
                        left: parent.left
                        right: parent.right
                        bottom: parent.bottom
                    }
                    height: 1
                    color: Colors.dividerColor
                }
            }

            // Тело формы.
            Column {
                width: parent.width
                padding: 20
                spacing: 12

                Column {
                    width: parent.width - 40
                    spacing: 6

                    Text {
                        text: "Название"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    InputField {
                        id: nameInput
                        width: parent.width
                        placeholderText: "Например: бэкап базы"
                    }
                }

                Column {
                    width: parent.width - 40
                    spacing: 6

                    Item {
                        width: parent.width
                        height: 28

                        Text {
                            anchors {
                                left: parent.left
                                verticalCenter: parent.verticalCenter
                            }
                            text: "Тело скрипта"
                            color: Colors.secondaryTextColor
                            font.pixelSize: 12
                            font.weight: Font.Medium
                        }

                        ActionButton {
                            anchors {
                                right: parent.right
                                verticalCenter: parent.verticalCenter
                            }
                            height: 26
                            compact: true
                            text: "Загрузить из файла…"
                            onClicked: scriptFileDialog.open()
                        }
                    }

                    FileDialog {
                        id: scriptFileDialog
                        title: "Выберите bash-скрипт"
                        nameFilters: ["Shell scripts (*.sh)", "All files (*)"]
                        onAccepted: {
                            var fileUrl = String(scriptFileDialog.selectedFile)
                            var xhr = new XMLHttpRequest()
                            xhr.open("GET", fileUrl, false)
                            xhr.send()
                            if (xhr.status === 200 || xhr.status === 0) {
                                bodyInput.text = xhr.responseText
                                if (nameInput.text.trim().length === 0) {
                                    var path = decodeURIComponent(fileUrl.replace(/^file:\/\//, ""))
                                    var base = path.split("/").pop().replace(/\.sh$/i, "")
                                    if (base.length > 0)
                                        nameInput.text = base
                                }
                            } else {
                                dialog.showError("Не удалось прочитать выбранный файл.")
                            }
                        }
                    }

                    Rectangle {
                        id: bodyBox

                        width: parent.width
                        height: 210
                        radius: 8
                        color: Colors.inputColor
                        border.width: 1
                        border.color: bodyInput.activeFocus ? Colors.accentColor
                                                             : Colors.panelBorderColor
                        clip: true

                        Flickable {
                            id: bodyFlickable

                            anchors {
                                fill: parent
                                margins: 10
                            }

                            clip: true
                            flickableDirection: Flickable.VerticalFlick
                            contentWidth: width - 12
                            contentHeight: Math.max(height, bodyInput.height + 4)
                            ScrollBar.vertical: AppScrollBar {}

                            TextEdit {
                                id: bodyInput

                                width: bodyFlickable.width
                                height: Math.max(bodyFlickable.height,
                                                 bodyInput.contentHeight + 4)

                                color: Colors.primaryTextColor
                                selectionColor: Colors.accentColor
                                selectedTextColor: Colors.buttonTextColor
                                font.family: "monospace"
                                font.pixelSize: 12
                                wrapMode: TextEdit.Wrap
                                selectByMouse: true
                                clip: true
                            }

                            Rectangle {
                                width: 4
                                radius: 2
                                color: Colors.panelBorderColor
                                opacity: bodyFlickable.contentHeight > bodyFlickable.height
                                         ? 0.8 : 0

                                anchors {
                                    right: parent.right
                                    rightMargin: -6
                                }

                                height: bodyFlickable.height
                                         * (bodyFlickable.height
                                            / Math.max(bodyFlickable.contentHeight, 1))
                                y: bodyFlickable.contentY
                                    * (bodyFlickable.height
                                       / Math.max(bodyFlickable.contentHeight, 1))
                            }
                        }

                        Text {
                            anchors {
                                left: parent.left
                                top: parent.top
                                margins: 12
                            }

                            visible: bodyInput.text.length === 0 && !bodyInput.activeFocus
                            text: "#!/bin/bash\nset -e\n\n# тело скрипта"
                            color: Colors.inactiveColor
                            font.family: "monospace"
                            font.pixelSize: 12
                        }
                    }

                    Text {
                        width: parent.width
                        text: "Файл будет сохранён в " + scriptService.scriptDirectory
                              + ", в БД запишется только путь к нему."
                        color: Colors.inactiveColor
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }
                }

                Column {
                    width: parent.width - 40
                    spacing: 6

                    Text {
                        text: "Описание (необязательно)"
                        color: Colors.secondaryTextColor
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }

                    InputField {
                        id: descriptionInput
                        width: parent.width
                        placeholderText: "Комментарий для истории"
                    }
                }

                Rectangle {
                    width: parent.width - 40
                    height: errorLabel.implicitHeight + 16
                    radius: 8
                    color: Colors.dangerBgColor
                    border.width: 1
                    border.color: Colors.dangerColor
                    visible: errorLabel.text.length > 0

                    Text {
                        id: errorLabel
                        anchors {
                            left: parent.left
                            right: parent.right
                            verticalCenter: parent.verticalCenter
                            margins: 10
                        }
                        text: ""
                        color: Colors.dangerColor
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                    }
                }
            }

            // Футер.
            Item {
                width: parent.width
                height: 58

                Rectangle {
                    anchors {
                        left: parent.left
                        right: parent.right
                        top: parent.top
                    }
                    height: 1
                    color: Colors.dividerColor
                }

                Row {
                    anchors {
                        right: parent.right
                        rightMargin: 20
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: 8

                    ActionButton {
                        text: "Отмена"
                        onClicked: dialog.cancelled()
                    }

                    ActionButton {
                        text: "Создать"
                        primary: true
                        enabled: nameInput.text.trim().length > 0
                        onClicked: dialog.accepted(nameInput.text, bodyInput.text,
                                                   descriptionInput.text)
                    }
                }
            }
        }
    }
}
