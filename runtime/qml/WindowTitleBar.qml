import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Rectangle {
    id: root
    required property var shell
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
    MouseArea {
        id: drag
        objectName: "titleDragArea"
        // The sidebar title is draggable too. Its buttons sit above this hit area.
        anchors { fill: parent; leftMargin: -root.x }
        enabled: root.customFrame
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        property point origin
        property bool moving: false
        onDoubleClicked: mouse => { if (mouse.button === Qt.LeftButton) root.toggleMaximized() }
        onPressed: mouse => {
            origin = Qt.point(mouse.x, mouse.y)
            moving = false
            if (mouse.button === Qt.RightButton) root.systemMenu(origin)
        }
        onPositionChanged: mouse => {
            if (moving || !(mouse.buttons & Qt.LeftButton) ||
                Math.abs(mouse.x - origin.x) + Math.abs(mouse.y - origin.y) < Qt.styleHints.startDragDistance) return
            moving = true
            if (root.maximized) {
                const cursor = mapToGlobal(mouse.x, mouse.y)
                const ratio = origin.x / width
                root.shell.showNormal()
                root.shell.x = Math.round(cursor.x - root.shell.width * ratio)
                root.shell.y = Math.round(cursor.y - Math.min(origin.y, 16))
            }
            root.shell.startSystemMove()
        }
    }
    RowLayout {
        anchors.fill: parent
        spacing: 0
        Item { Layout.fillWidth: true }
        AgentButton {
            objectName: "titleThemeButton"
            text: qsTr("Switch theme")
            symbol: root.shell.dark ? "sun" : "moon"
            onClicked: root.shell.toggleTheme()
        }
        Rectangle {
            Layout.leftMargin: 8; Layout.rightMargin: 8
            implicitWidth: 1; implicitHeight: 12; color: root.shell.dark ? "#383838" : "#dedee2"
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
    // Resize handles span the full window, including the sidebar and footer.
    Repeater {
        parent: root.parent
        model: root.customFrame ? [Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge, Qt.BottomEdge,
            Qt.LeftEdge | Qt.TopEdge, Qt.RightEdge | Qt.TopEdge,
            Qt.LeftEdge | Qt.BottomEdge, Qt.RightEdge | Qt.BottomEdge] : []
        delegate: WindowResizeHandle {
            required property int modelData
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
