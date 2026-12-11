pragma Singleton
import QtQuick

// Двухтемная цветовая система DevOps Orchestrator (Dark & Light),
// основанная на токенах дизайна Stitch.
QtObject {
    property bool isDark: true

    function toggleTheme() {
        isDark = !isDark
    }

    // --- Окно и поверхности ---
    property color rootWindowColor: isDark ? "#0B0F1A" : "#F4F6FA"
    property color topToolbarColor: isDark ? "#0E1322" : "#FFFFFF"
    property color panelColor: isDark ? "#141A2A" : "#FFFFFF"
    property color panelHoverColor: isDark ? "#1A2236" : "#F1F5F9"
    property color panelBorderColor: isDark ? "#2A3350" : "#E2E8F0"
    property color listHeaderColor: isDark ? "#1A2236" : "#F1F5F9"
    property color inputColor: isDark ? "#10162A" : "#F8FAFC"
    property color chipColor: isDark ? "#1E1D3B" : "#EEF0FF"
    property color chipTextColor: isDark ? "#C9C2FF" : "#3B2DB8"
    property color buttonColor: isDark ? "#141A2A" : "#FFFFFF"
    property color buttonDisabledColor: isDark ? "#10162A" : "#F1F5F9"
    property color buttonToolbarWindowColor: isDark ? "#2A3350" : "#CBD5E1"
    property color overlayColor: isDark ? "#99050811" : "#660F172A"

    // --- Акценты ---
    property color accentColor: isDark ? "#8B7CFF" : "#6C5CE7"
    property color itemHoverColor: isDark ? "#1A2236" : "#F1F5F9"
    property color itemSelectedColor: isDark ? "#2E8B7CFF" : "#1F6C5CE7"
    property color chipActiveColor: isDark ? "#4D8B7CFF" : "#336C5CE7"
    property color dangerButtonColor: isDark ? "#2D161E" : "#FFE4E6"

    // --- Текст ---
    property color primaryTextColor: isDark ? "#E8ECF4" : "#0F172A"
    property color secondaryTextColor: isDark ? "#8B95AD" : "#475569"
    property color inactiveColor: isDark ? "#5B6478" : "#94A3B8"
    property color buttonTextColor: isDark ? "#0B0F1A" : "#FFFFFF"
    property color dividerColor: isDark ? "#2A3350" : "#E2E8F0"

    // --- Семантика статусов ---
    property color successColor: isDark ? "#4FC3F7" : "#0284C7"
    property color successBgColor: isDark ? "#0F293A" : "#E0F2FE"
    property color warningColor: isDark ? "#E8B34B" : "#D97706"
    property color warningBgColor: isDark ? "#2B2212" : "#FEF3C7"
    property color dangerColor: isDark ? "#F06C7D" : "#E11D48"
    property color dangerBgColor: isDark ? "#2D161E" : "#FFE4E6"
}
