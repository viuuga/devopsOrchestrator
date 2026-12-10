pragma Singleton
import QtQuick

// Тёмная цветовая гамма DevOps Orchestrator.
//
// Палитра намеренно строится вокруг тёмно-синих / сланцевых тонов,
// вайолетового акцента и мягких полутонов. Зеленоватые оттенки не используются.
//
// Формат 8-значных hex-цветов Qt: #AARRGGBB.
QtObject {
    // --- Окно и поверхности ---
    property color rootWindowColor: "#0B0F1A"      // глубокий почти-чёрный фон
    property color topToolbarColor: "#0E1322"      // полоса окна
    property color panelColor: "#141A2A"           // карточки / панели
    property color panelBorderColor: "#2A3350"     // тонкие границы
    property color listHeaderColor: "#1B2236"      // шапки списков
    property color inputColor: "#10162A"           // поля ввода
    property color chipColor: "#1F2236"            // чипы / вторичные блоки
    property color buttonColor: "#242C44"          // обычные кнопки
    property color buttonDisabledColor: "#1A1F2E"
    property color buttonToolbarWindowColor: "#3D4156"

    // --- Акценты ---
    property color accentColor: "#8B7CFF"          // вайолетовый акцент
    property color itemHoverColor: "#24FFFFFF"     // подсветка строк
    property color itemSelectedColor: "#3D8B7CFF"  // выделение (альфа + accent)
    property color chipActiveColor: "#4D8B7CFF"
    property color dangerButtonColor: "#7AF06C7D"

    // --- Текст ---
    property color primaryTextColor: "#E8ECF4"
    property color secondaryTextColor: "#8B95AD"
    property color inactiveColor: "#5B6478"
    property color buttonTextColor: "#0B0F1A"      // текст на акцентных кнопках
    property color dividerColor: "#1F2A44"

    // --- Семантика ---
    property color successColor: "#4FC3F7"         // «активно» — холодный голубой
    property color warningColor: "#E8B34B"
    property color dangerColor: "#F06C7D"
}
