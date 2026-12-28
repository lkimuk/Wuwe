import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    readonly property bool customFrame: Qt.platform.os === "windows"
    required property var owner
    readonly property bool frameDarkTheme: owner.dark
    transientParent: owner
    palette: owner.palette
    font: owner.font
    flags: Qt.Dialog | (customFrame ? Qt.FramelessWindowHint
                                  : Qt.WindowTitleHint | Qt.WindowCloseButtonHint)
    color: customFrame ? "transparent" : framePalette.panel
    onVisibleChanged: {
        if (visible && transientParent) {
            x = transientParent.x + (transientParent.width - width) / 2
            y = transientParent.y + Math.max(0, (transientParent.height - height) / 2)
        }
    }

    AppPalette { id: framePalette; darkTheme: window.frameDarkTheme }
    background: Rectangle {
        radius: window.customFrame ? 20 : 0
        color: framePalette.panel
        border.width: 1
        border.color: framePalette.border
    }
    header: Item {
        height: window.customFrame ? 52 : 8
        visible: window.customFrame
        MouseArea {
            anchors.fill: parent
            onPressed: window.startSystemMove()
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 16
            spacing: 12
            Label {
                Layout.fillWidth: true
                text: window.title
                color: framePalette.foreground
                font.pixelSize: 15
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            AbstractButton {
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                padding: 0
                hoverEnabled: true
                Accessible.name: qsTr("Close")
                contentItem: Label { text: "×"; color: framePalette.secondary; font.pixelSize: 18; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle {
                    radius: 14
                    color: parent.hovered ? framePalette.hover : "transparent"
                }
                onClicked: window.close()
            }
        }
    }
    property bool escapeEnabled: true
    Shortcut { sequence: "Escape"; enabled: window.escapeEnabled; onActivated: window.close() }
    Repeater {
        parent: window.contentItem.parent
        model: window.customFrame ? [Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge, Qt.BottomEdge,
            Qt.TopEdge | Qt.LeftEdge, Qt.TopEdge | Qt.RightEdge,
            Qt.BottomEdge | Qt.LeftEdge, Qt.BottomEdge | Qt.RightEdge] : []
        delegate: WindowResizeHandle {
            required property int modelData
            targetWindow: window
            edges: modelData
            maximized: false
            readonly property bool horizontalEdge: (edges & (Qt.LeftEdge | Qt.RightEdge)) !== 0
            readonly property bool verticalEdge: (edges & (Qt.TopEdge | Qt.BottomEdge)) !== 0
            x: (edges & Qt.RightEdge) ? parent.width - width : horizontalEdge ? 0 : 6
            y: (edges & Qt.BottomEdge) ? parent.height - height : verticalEdge ? 0 : 6
            width: horizontalEdge ? 6 : parent.width - 12
            height: verticalEdge ? 6 : parent.height - 12
            z: 11
        }
    }
}
