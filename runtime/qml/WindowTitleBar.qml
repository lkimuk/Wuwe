import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Rectangle {
    id: root
    required property var shell
    required property var agent
    // Windows can report a borderless maximized surface as FullScreen when the taskbar is hidden.
    readonly property bool maximized: shell.visibility === Window.Maximized || shell.visibility === Window.FullScreen
    readonly property bool customFrame: shell.customFrame
    implicitHeight: 32
    color: shell.dark ? (shell.active ? "#1b1b1b" : "#191919") : (shell.active ? "#f8f9fa" : "#f3f4f5")
    Shortcut { sequence: "Alt+Space"; enabled: root.customFrame && root.shell.commandsEnabled; onActivated: root.systemMenu(Qt.point(0, root.height)) }
    function toggleMaximized() {
        if (maximized) shell.showNormal()
        else shell.showMaximized()
    }
    function systemMenu(point) {
        if (typeof windowChrome !== "undefined") windowChrome.showSystemMenu(shell, point)
    }
    Rectangle {
        width: parent.width; height: 1; anchors.bottom: parent.bottom
        color: root.shell.dark ? "#303030" : "#e3e4e7"
    }
    RowLayout {
        anchors.fill: parent
        spacing: 0
        Image {
            id: brand
            Layout.leftMargin: 12
            Layout.preferredWidth: 16; Layout.preferredHeight: 16
            readonly property string asset: root.shell.dark ? "favicon-dark.png" : "favicon-light.png"
            source: (Qt.resolvedUrl(".").toString().startsWith("qrc:") ? "qrc:/brand/" : "../../docs/assets/brand/") + asset
            mipmap: true
            MouseArea {
                anchors.fill: parent
                enabled: root.customFrame
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: root.systemMenu(Qt.point(brand.x, root.height))
                onDoubleClicked: root.shell.close()
            }
        }
        AppMenuBar {
            objectName: "appMenuBar"
            Layout.leftMargin: 8
            shell: root.shell
            agent: root.agent
        }
        MouseArea {
            id: drag
            objectName: "titleDragArea"
            Layout.fillWidth: true; Layout.fillHeight: true
            enabled: root.customFrame
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            property point origin
            property bool moving: false
            onDoubleClicked: mouse => { if (mouse.button === Qt.LeftButton) root.toggleMaximized() }
            onPressed: mouse => {
                origin = Qt.point(mouse.x, mouse.y)
                moving = false
                if (mouse.button === Qt.RightButton) root.systemMenu(mapToItem(root, origin))
            }
            onPositionChanged: mouse => {
                if (moving || !(mouse.buttons & Qt.LeftButton) ||
                    Math.abs(mouse.x - origin.x) + Math.abs(mouse.y - origin.y) < Qt.styleHints.startDragDistance) return
                moving = true
                if (root.maximized) {
                    const cursor = mapToGlobal(mouse.x, mouse.y)
                    const ratio = (x + origin.x) / root.width
                    root.shell.showNormal()
                    root.shell.x = Math.round(cursor.x - root.shell.width * ratio)
                    root.shell.y = Math.round(cursor.y - Math.min(origin.y, 16))
                }
                root.shell.startSystemMove()
            }
        }
        ToolButton {
            objectName: "titleHomeButton"
            Layout.preferredWidth: 32; Layout.preferredHeight: 26
            display: AbstractButton.IconOnly
            icon.source: "icons/runtime-home.svg"
            icon.width: 16; icon.height: 16; icon.color: palette.placeholderText
            text: qsTr("Home")
            ToolTip.text: text; ToolTip.visible: hovered; ToolTip.delay: 450
            background: Rectangle { color: parent.hovered ? parent.palette.button : "transparent"; radius: 6 }
            enabled: !root.agent.running
            onClicked: root.shell.newChat()
        }
        ToolButton {
            id: assistant
            objectName: "titleAgentButton"
            Layout.leftMargin: 8; Layout.rightMargin: 12
            Layout.preferredWidth: 76; Layout.preferredHeight: 26
            icon.source: "icons/agent.svg"; icon.color: "transparent"
            icon.width: 20; icon.height: 20
            spacing: 5; padding: 0
            text: "Agent"; font.pixelSize: 12; font.weight: Font.DemiBold
            palette.buttonText: root.shell.dark ? "#d9e5ff" : "#315ea5"
            background: Rectangle {
                radius: 8
                color: root.shell.dark ? "#304466" : "#dce7fc"
                border.color: root.shell.dark ? "#4d6693" : "#b3c7ee"
            }
            ToolTip.text: qsTr("Focus prompt") + " (Ctrl+I)"; ToolTip.visible: hovered; ToolTip.delay: 450
            enabled: !root.agent.running
            onClicked: root.shell.focusPrompt()
        }
        AgentButton {
            objectName: "titleThemeButton"
            text: qsTr("Switch theme")
            symbol: root.shell.dark ? "sun" : "moon"
            onClicked: root.shell.toggleTheme()
        }
        Rectangle {
            Layout.leftMargin: 8; Layout.rightMargin: 8
            width: 1; height: 12; color: root.shell.dark ? "#383838" : "#dedee2"
            visible: root.customFrame
        }
        WindowTitleButton {
            objectName: "minimizeWindow"; visible: root.customFrame; darkTheme: root.shell.dark
            buttonType: "minimize"; text: qsTr("Minimize"); onClicked: root.shell.showMinimized()
        }
        WindowTitleButton {
            objectName: "maximizeWindow"; visible: root.customFrame; darkTheme: root.shell.dark
            buttonType: root.maximized ? "restore" : "maximize"
            text: root.maximized ? qsTr("Restore") : qsTr("Maximize")
            onClicked: root.toggleMaximized()
        }
        WindowTitleButton {
            objectName: "closeWindow"; visible: root.customFrame; darkTheme: root.shell.dark
            buttonType: "close"; text: qsTr("Close"); onClicked: root.shell.close()
        }
    }
    // Use the window surface, not the content area between header and footer.
    Repeater {
        model: root.customFrame ? [Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge, Qt.BottomEdge,
            Qt.LeftEdge | Qt.TopEdge, Qt.RightEdge | Qt.TopEdge,
            Qt.LeftEdge | Qt.BottomEdge, Qt.RightEdge | Qt.BottomEdge] : []
        delegate: WindowResizeHandle {
            required property int modelData
            parent: root.parent
            z: 100
            targetWindow: root.shell
            edges: modelData
            maximized: root.maximized
            readonly property bool side: !!(edges & (Qt.LeftEdge | Qt.RightEdge))
            readonly property bool horizontal: !!(edges & (Qt.TopEdge | Qt.BottomEdge))
            width: side ? (horizontal ? 7 : 4) : root.shell.width
            height: horizontal ? (side ? 7 : 4) : root.shell.height
            x: edges & Qt.RightEdge ? root.shell.width - width : 0
            y: edges & Qt.BottomEdge ? root.shell.height - height : 0
            cursorShape: !side ? Qt.SizeVerCursor : !horizontal ? Qt.SizeHorCursor :
                (edges === (Qt.TopEdge | Qt.LeftEdge) || edges === (Qt.BottomEdge | Qt.RightEdge)) ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
        }
    }
}
