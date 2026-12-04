pragma Singleton

import QtQuick
import "."

// Презентационные правила для состояния служб: подписи, цвета и фильтры.
// Держим их отдельно от палитры Colors.qml, чтобы цвета не превращались
// в свалку из бизнес-логики.
QtObject {
    readonly property var filters: [
        { label: "Все", value: "all" },
        { label: "Активные", value: "active" },
        { label: "Остановленные", value: "inactive" },
        { label: "С ошибками", value: "failed" }
    ]

    function stateColor(activeState) {
        if (activeState === "active")
            return Colors.successColor
        if (activeState === "failed")
            return Colors.dangerColor
        if (activeState === "activating"
                || activeState === "deactivating"
                || activeState === "reloading")
            return Colors.warningColor
        return Colors.inactiveColor
    }

    function stateLabel(activeState, subState) {
        if (activeState === "active") {
            if (subState === "running")
                return "работает"
            if (subState === "exited")
                return "завершена"
            return "активна (" + subState + ")"
        }
        if (activeState === "failed")
            return "ошибка"
        if (activeState === "inactive")
            return "остановлена"
        if (activeState === "activating")
            return "запускается"
        if (activeState === "deactivating")
            return "останавливается"
        if (activeState === "reloading")
            return "перезапускается"
        return activeState
    }

    function fileStateLabel(state) {
        var labels = {
            "enabled": "включён",
            "enabled-runtime": "включён (runtime)",
            "disabled": "выключен",
            "disabled-runtime": "выключен (runtime)",
            "static": "статический",
            "masked": "замаскирован",
            "masked-runtime": "замаскирован (runtime)",
            "indirect": "косвенный",
            "generated": "сгенерирован",
            "alias": "алиас",
            "linked": "ссылка",
            "not-loaded": "не загружен"
        }
        if (labels[state] !== undefined)
            return labels[state]
        if (!state || state.length === 0)
            return "неизвестно"
        return state
    }

    function actionLabel(action) {
        var labels = {
            "start": "запуск",
            "stop": "остановка",
            "restart": "перезапуск",
            "reload": "перезагрузка",
            "enable": "включение автозапуска",
            "disable": "выключение автозапуска"
        }
        return labels[action] !== undefined ? labels[action] : action
    }
}
