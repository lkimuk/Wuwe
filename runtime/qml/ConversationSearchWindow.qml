pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    objectName: "agentConversationSearchWindow"
    required property var history
    required property bool dark
    readonly property bool running: history.running || history.savePending
    readonly property bool customFrame: Qt.platform.os === "windows"
    readonly property color foreground: dark ? "#ededed" : "#202124"
    readonly property color secondary: dark ? "#a0a0a0" : "#737983"
    readonly property color surface: dark ? "#333333" : "#f0f1f3"
    readonly property color panelColor: dark ? "#242424" : "#ffffff"
    readonly property color focusColor: "#7399e6"
    property var matches: []
    property var projectNames: ({})
    function refresh() {
        const query = queryField.text.trim()
        const rows = history.searchChats(query)
        // A sidebar alias is not a filesystem rename, so the controller only
        // knows the original folder. Include matching aliases without duplicates.
        const paths = query ? Object.keys(projectNames).filter(path =>
            projectNames[path].toLowerCase().includes(query.toLowerCase())) : []
        if (paths.length) {
            const found = new Set(rows.map(row => row.id))
            matches = rows.concat(history.searchChats("").filter(row => paths.includes(row.workspace) && !found.has(row.id)))
        } else matches = rows
        results.currentIndex = matches.length ? 0 : -1
        results.positionViewAtBeginning()
    }
    Timer { id: debounce; interval: 100; onTriggered: window.refresh() }
    title: qsTr("Search conversations")
    width: 560
    height: 500
    minimumWidth: 380
    minimumHeight: 260
    flags: Qt.Dialog | (customFrame ? Qt.FramelessWindowHint
                                  : Qt.WindowTitleHint | Qt.WindowCloseButtonHint)
    modality: Qt.NonModal
    color: customFrame ? "transparent" : panelColor
    background: Rectangle {
        objectName: "searchPanelBackground"
        radius: window.customFrame ? 20 : 0
        color: window.panelColor
        border.width: 1
        border.color: window.dark ? "#404040" : "#e5e5e8"
    }
    font.family: Qt.platform.os === "windows" ? "Microsoft YaHei UI" : "sans-serif"
    function openSearch() {
        if (!visible && transientParent) {
            x = transientParent.x + (transientParent.width - width) / 2
            y = transientParent.y + (transientParent.height - height) / 2
        }
        refresh()
        show()
        raise()
        requestActivate()
        queryField.forceActiveFocus()
        queryField.selectAll()
    }
    signal resultOpened()
    function openResult(index) {
        if (!running && index >= 0 && index < matches.length && history.selectSession(matches[index].id)) {
            resultOpened()
            close()
            if (transientParent) transientParent.requestActivate()
        }
    }
    Connections {
        target: window.history
        function onSessionsChanged() { if (window.visible) debounce.restart() }
    }
    Shortcut { sequence: "Escape"; onActivated: window.close() }
    MouseArea {
        anchors.fill: parent
        enabled: window.customFrame
        onPressed: window.startSystemMove()
    }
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
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        anchors.bottomMargin: 18
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Label {
                Layout.fillWidth: true
                text: qsTr("Search conversations")
                color: window.foreground
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }
            AbstractButton {
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                padding: 8
                hoverEnabled: true
                Accessible.name: qsTr("Close")
                contentItem: MessageIcon { name: "close"; color: window.secondary }
                background: Rectangle { radius: 14; color: (parent as AbstractButton).hovered ? window.surface : "transparent" }
                onClicked: window.close()
            }
        }
        TextField {
            id: queryField
            objectName: "queryField"
            Layout.fillWidth: true
            Layout.preferredHeight: 44
            font.pixelSize: 13
            color: window.foreground
            selectionColor: window.dark ? "#3b5077" : "#dbe7ff"
            selectedTextColor: window.foreground
            leftPadding: 14
            Accessible.name: qsTr("Search conversations")
            rightPadding: 36
            selectByMouse: true
            background: Rectangle {
                radius: 12
                color: window.dark ? "#2e2e2e" : "#f5f5f5"
                border.width: 1
                border.color: queryField.activeFocus
                    ? (window.dark ? "#666666" : "#b8bbc2")
                    : (window.dark ? "#414141" : "#e5e5e8")
            }
            Label {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: queryField.leftPadding
                anchors.rightMargin: queryField.rightPadding
                anchors.verticalCenter: parent.verticalCenter
                visible: queryField.text.length === 0
                text: qsTr("Search titles, folders or messages")
                color: window.secondary
                font: queryField.font
                elide: Text.ElideRight
            }
            onTextChanged: debounce.restart()
            onAccepted: {
                if (debounce.running) {
                    debounce.stop()
                    window.refresh()
                }
                window.openResult(results.currentIndex)
            }
            Keys.onDownPressed: {
                if (results.count) results.currentIndex = Math.min(results.count - 1, results.currentIndex + 1)
                results.positionViewAtIndex(results.currentIndex, ListView.Contain)
            }
            Keys.onUpPressed: {
                if (results.count) results.currentIndex = Math.max(0, results.currentIndex - 1)
                results.positionViewAtIndex(results.currentIndex, ListView.Contain)
            }
            AbstractButton {
                anchors.right: parent.right; anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                width: 30; height: 30; padding: 8
                visible: queryField.text.length > 0
                Accessible.name: qsTr("Clear search")
                contentItem: MessageIcon { name: "close"; color: window.secondary }
                hoverEnabled: true
                background: Rectangle { radius: 15; color: (parent as AbstractButton).hovered ? window.surface : "transparent" }
                onClicked: { queryField.clear(); queryField.forceActiveFocus() }
            }
        }
        Label {
            text: qsTr("%1 conversations").arg(results.count)
            color: window.secondary; font.pixelSize: 11
        }
        ListView {
            id: results
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            boundsBehavior: Flickable.StopAtBounds
            boundsMovement: Flickable.StopAtBounds
            model: window.matches
            currentIndex: count ? 0 : -1
            keyNavigationEnabled: true
            Keys.onReturnPressed: window.openResult(currentIndex)
            Keys.onEnterPressed: window.openResult(currentIndex)
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: ItemDelegate {
                id: resultRow
                required property var modelData
                required property int index
                width: results.width
                height: resultRow.modelData.snippet ? 78 : 62
                padding: 12
                enabled: !window.running && !debounce.running
                highlighted: results.currentIndex === index
                Accessible.name: modelData.title
                onClicked: window.openResult(index)
                contentItem: ColumnLayout {
                    spacing: 5
                    Label {
                        Layout.fillWidth: true
                        text: resultRow.modelData.title
                        textFormat: Text.PlainText
                        font.pixelSize: 13
                        color: window.foreground
                        elide: Text.ElideRight
                    }
                    RowLayout {
                        Label {
                            Layout.fillWidth: true
                            readonly property string path: resultRow.modelData.workspace || ""
                            text: window.projectNames[path] ? window.projectNames[path] + "  ·  " + path : path || qsTr("Chat")
                            textFormat: Text.PlainText
                            font.pixelSize: 11; color: window.secondary
                            elide: Text.ElideMiddle
                        }
                        Label {
                            text: resultRow.modelData.updatedAt ? new Date(resultRow.modelData.updatedAt).toLocaleDateString(Qt.locale(), "MMM d") : ""
                            font.pixelSize: 11; color: window.secondary
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: !!resultRow.modelData.snippet
                        text: resultRow.modelData.snippet || ""
                        textFormat: Text.PlainText
                        font.pixelSize: 11
                        color: window.secondary
                        elide: Text.ElideRight
                    }
                }
                background: Rectangle {
                    radius: 10
                    color: resultRow.highlighted ? (window.dark ? "#353535" : "#eeeeef")
                         : resultRow.hovered ? window.surface : "transparent"
                    border.width: resultRow.visualFocus ? 1 : 0
                    border.color: window.focusColor
                }
            }
            Label {
                anchors.centerIn: parent
                visible: results.count === 0
                text: queryField.text.trim().length ? qsTr("No matching conversations") : qsTr("No conversations yet")
                color: window.secondary; font.pixelSize: 12
            }
        }
        Label {
            Layout.fillWidth: true
            text: window.history.operationError ? window.history.operationError
                : window.running ? qsTr("Wait for the current response to finish")
                : qsTr("↑ ↓ Select    Enter Open    Esc Close")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: window.history.operationError
                ? (window.dark ? "#e69095" : "#b33e48") : window.secondary
            font.pixelSize: 11
        }
    }
}
