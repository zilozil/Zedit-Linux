pragma Singleton
import QtQuick

QtObject {
    property bool light: false
    property bool highContrast: false

    readonly property color bg: light ? "#f4f4f6" : "#181a1f"
    readonly property color panel: light ? "#e8e9ec" : "#21242b"
    readonly property color panelAlt: light ? "#dcdde1" : "#282c34"
    readonly property color border: light ? "#b8bac0" : "#3a3f4a"
    readonly property color text: light ? (highContrast ? "#000000" : "#1c1e22") : (highContrast ? "#ffffff" : "#e2e4e9")
    readonly property color dimText: light ? "#55585f" : "#9aa0ab"
    readonly property color accent: "#4f8cff"
    readonly property color accentDim: "#3563b8"
    readonly property color keyframe: "#ffbe3d"
    readonly property color playhead: "#ff5252"
    readonly property color marker: "#ffc83c"
    readonly property color selection: "#2d5fbf"
    readonly property color wave: "#3fa96f"
    readonly property int headerH: 32
    readonly property int rowH: 34
    readonly property int rulerH: 26
}
