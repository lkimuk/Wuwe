pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

AbstractButton {
    id: root
    objectName: "contextIndicator"
    required property var agent
    required property bool dark
    readonly property var usage: agent.contextUsage
    readonly property real ratio: usage.used / usage.window
    readonly property color level: ratio >= 0.95 ? (dark ? "#ff8888" : "#b52f32")
        : ratio >= 0.90 ? (dark ? "#f09959" : "#bd570f")
        : ratio >= 0.80 ? (dark ? "#efbc72" : "#945711")
        : ratio >= 0.60 ? (dark ? "#48bd9b" : "#00775c") : colors.accent
    readonly property string hint: usage.compacting ? qsTr("Compacting context…")
        : qsTr("Context: %1% used (estimated)").arg(Math.round(ratio * 100))
    AppPalette { id: colors; darkTheme: root.dark }
    implicitWidth: 34; implicitHeight: 30
    hoverEnabled: true
    Accessible.name: hint
    ToolTip.visible: hovered && !panel.visible
    ToolTip.text: hint
    ToolTip.delay: 350
    background: Rectangle {
        radius: 6; color: root.hovered || panel.visible ? colors.hover : "transparent"
        border.width: root.visualFocus ? 1 : 0; border.color: colors.accent
    }
    contentItem: Item {
        Rectangle {
            anchors.centerIn: parent
            width: 23; height: 10; radius: 5; color: colors.border
            Rectangle {
                anchors.left: parent.left; anchors.leftMargin: 2; anchors.verticalCenter: parent.verticalCenter
                width: root.usage.compacting ? 19 : Math.max(3, 19 * Math.min(1, root.ratio))
                height: 6; radius: 3; color: root.level
            }
        }
    }
    onClicked: panel.visible ? panel.close() : panel.open()
    Connections {
        target: root.agent
        function onActiveSessionChanged() { panel.close() }
    }
    ContextPopup {
        id: panel
        agent: root.agent
        theme: colors
        x: root.width - width; y: -height - 6
        width: Math.min(372, Overlay.overlay ? Overlay.overlay.width - 24 : 372)
        height: Math.min(implicitHeight, Overlay.overlay ? Overlay.overlay.height - 92 : 580)
    }
}
