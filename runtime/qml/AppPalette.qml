import QtQuick

QtObject {
    property bool darkTheme: true
    readonly property color page: darkTheme ? "#141414" : "#ffffff"
    readonly property color sidebar: darkTheme ? "#1b1b1b" : "#f8f9fa"
    readonly property color panel: darkTheme ? "#242424" : "#ffffff"
    readonly property color input: darkTheme ? "#2e2e2e" : "#f5f6f7"
    readonly property color hover: darkTheme ? "#383838" : "#f0f1f3"
    readonly property color selected: darkTheme ? "#333333" : "#ecedef"
    readonly property color pressed: darkTheme ? "#414141" : "#e5e6e9"
    readonly property color border: darkTheme ? "#404040" : "#e3e4e7"
    readonly property color divider: darkTheme ? "#303030" : "#e8e8eb"
    readonly property color foreground: darkTheme ? "#ededed" : "#202124"
    readonly property color secondary: darkTheme ? "#a6a6a6" : "#737983"
    readonly property color muted: darkTheme ? "#8c8c8c" : "#969ba4"
    readonly property color accent: darkTheme ? "#7399e6" : "#5684df"
    readonly property color accentHover: darkTheme ? "#86a7eb" : "#4775d2"
    readonly property color accentPressed: darkTheme ? "#597bc2" : "#3b66bd"
    readonly property color selection: darkTheme ? "#3b5077" : "#dbe7ff"
}
