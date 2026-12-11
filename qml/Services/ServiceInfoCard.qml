import QtQuick
import "../../Constants"

// Карточка с текущими атрибутами выбранной службы.
Rectangle {
    id: infoCard

    property var unitInfo: ({})

    readonly property string activeState: unitInfo.activeState !== undefined
                                          ? unitInfo.activeState : ""
    readonly property string subState: unitInfo.subState !== undefined
                                       ? unitInfo.subState : ""

    height: infoColumn.height + 20
    radius: 8
    color: Colors.inputColor
    border.width: 1
    border.color: Colors.dividerColor

    Column {
        id: infoColumn

        anchors {
            top: parent.top
            topMargin: 10
            left: parent.left
            leftMargin: 12
            right: parent.right
            rightMargin: 12
        }

        spacing: 7

        Text {
            width: parent.width
            text: "Состояние: " + ServiceState.stateLabel(
                      infoCard.activeState, infoCard.subState)
            color: ServiceState.stateColor(infoCard.activeState)
            font.pixelSize: 11
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            text: "Автозапуск: " + ServiceState.fileStateLabel(
                      infoCard.unitInfo.unitFileState !== undefined
                      ? infoCard.unitInfo.unitFileState : "")
            color: Colors.secondaryTextColor
            font.pixelSize: 10
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            text: "Загрузка: " + (infoCard.unitInfo.loadState !== undefined
                                  ? infoCard.unitInfo.loadState : "—")
            color: Colors.secondaryTextColor
            font.pixelSize: 10
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            text: "Статус: " + (infoCard.unitInfo.status !== undefined
                                ? infoCard.unitInfo.status : "—")
            color: Colors.secondaryTextColor
            font.pixelSize: 10
            elide: Text.ElideRight
        }
    }
}
