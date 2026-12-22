import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: pane
    required property var agent
    required property bool dark
    property bool collapsed: false
    property bool searching: false
    signal configure()
    function searchChats() {
        collapsed = false
        searching = true
        filter.forceActiveFocus()
        filter.selectAll()
    }
    signal newChat()
    signal deleteChat(string id)
    color: dark ? "#1b1b1b" : "#f8f9fa"
    readonly property var rows: agent.sessions.filter(item => {
        const query = filter.text.trim().toLowerCase()
        return (item.messageCount || item.folder || item.pending) &&
            (!query || (item.title + " " + item.folder).toLowerCase().includes(query))
    })
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 42
            Label {
                visible: !pane.collapsed
                Layout.leftMargin: 8
                Layout.fillWidth: true
                text: "Wuwe Runtime"
                font.pixelSize: 16
                font.weight: Font.Bold
            }
            AgentButton {
                objectName: "toggleHistory"
                text: pane.collapsed ? qsTr("Show sidebar") : qsTr("Hide sidebar")
                symbol: "sidebar"
                onClicked: pane.collapsed = !pane.collapsed
            }
        }
        AgentButton {
            objectName: "newChat"
            Layout.topMargin: 12
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            text: qsTr("New chat")
            symbol: "plus"
            filled: true
            enabled: !pane.agent.running
            onClicked: pane.newChat()
            contentItem: RowLayout {
                spacing: 9
                Label { text: "+"; font.pixelSize: 19; Layout.leftMargin: pane.collapsed ? 2 : 6 }
                Label { visible: !pane.collapsed; text: qsTr("New chat"); Layout.fillWidth: true }
            }
        }
        RowLayout {
            Layout.topMargin: 20
            Layout.fillWidth: true
            visible: !pane.collapsed
            Label {
                Layout.leftMargin: 10
                Layout.fillWidth: true
                text: qsTr("Chats")
                color: palette.placeholderText
                font.pixelSize: 12
            }
            AgentButton {
                objectName: "searchChats"
                symbol: pane.searching ? "close" : "search"
                text: qsTr("Search chats")
                onClicked: {
                    pane.searching = !pane.searching
                    if (pane.searching) filter.forceActiveFocus()
                    else filter.clear()
                }
            }
        }
        TextField {
            id: filter
            Layout.fillWidth: true
            Layout.bottomMargin: 6
            visible: pane.searching && !pane.collapsed
            placeholderText: qsTr("Search titles and folders")
            Keys.onEscapePressed: { clear(); pane.searching = false }
        }
        ListView {
            objectName: "chatHistoryList"
            Layout.leftMargin: -4
            Layout.rightMargin: -4
            spacing: 2
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !pane.collapsed
            clip: true
            model: pane.rows
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { }
            Label {
                x: 10; y: 10
                visible: !pane.rows.length
                width: parent.width - 18
                wrapMode: Text.Wrap
                color: palette.placeholderText
                text: filter.text ? qsTr("No matching chats") : qsTr("No recent chats")
            }
            delegate: AbstractButton {
                id: entry
                required property var modelData
                width: ListView.view.width
                height: 32
                leftPadding: 10
                rightPadding: more.visible ? 34 : 10
                hoverEnabled: true
                enabled: !pane.agent.running
                text: modelData.title.replace(/[\r\n\u2028\u2029]+/g, " ")
                Accessible.name: text
                ToolTip {
                    id: hint
                    delay: 600
                    visible: entry.hovered && !more.hovered && !actions.visible &&
                             (title.truncated || !!entry.modelData.folder || entry.modelData.pending)
                    text: entry.text + (entry.modelData.folder ? "\n" + entry.modelData.folder : "") +
                          (entry.modelData.pending ? "\n" + qsTr("Pending") : "")
                    contentItem: Label { text: hint.text; textFormat: Text.PlainText }
                }
                onClicked: if (modelData.id !== pane.agent.activeSessionId) pane.agent.selectSession(modelData.id)
                background: Rectangle {
                    color: entry.modelData.id === pane.agent.activeSessionId ? entry.palette.mid
                        : entry.hovered || more.hovered || actions.visible ? entry.palette.button : "transparent"
                    radius: 7
                    border.width: entry.visualFocus ? 1 : 0
                    border.color: entry.palette.highlight
                }
                contentItem: Label {
                    id: title
                    text: entry.text
                    textFormat: Text.PlainText
                    font.pixelSize: 14
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.NoWrap
                    maximumLineCount: 1
                    elide: Text.ElideRight
                }
                AbstractButton {
                    id: more
                    anchors.right: parent.right
                    anchors.rightMargin: 3
                    anchors.verticalCenter: parent.verticalCenter
                    width: 28; height: 26
                    hoverEnabled: true
                    visible: !entry.modelData.pending && (entry.hovered || hovered || entry.visualFocus || activeFocus || actions.visible)
                    Accessible.name: qsTr("Chat actions")
                    Row {
                        spacing: 2
                        anchors.centerIn: parent
                        Repeater {
                            model: 3
                            Rectangle { width: 3; height: 3; radius: 1.5; color: entry.palette.text }
                        }
                    }
                    background: Rectangle {
                        radius: 5
                        color: more.hovered || more.visualFocus ? entry.palette.mid : "transparent"
                    }
                    onClicked: actions.open()
                    Menu {
                        id: actions
                        x: more.width - width
                        y: more.height + 2
                        MenuItem {
                            text: qsTr("Delete chat")
                            onTriggered: pane.deleteChat(entry.modelData.id)
                        }
                    }
                }
            }
        }
        Item { visible: pane.collapsed; Layout.fillHeight: true }
        RowLayout {
            Layout.fillWidth: true
            spacing: 0
            AgentButton {
                id: settingsButton
                objectName: "providerSettings"
                symbol: "settings"; text: qsTr("Settings")
                enabled: !pane.agent.running
                onClicked: pane.configure()
            }
            AbstractButton {
                visible: !pane.collapsed
                Layout.fillWidth: true
                Layout.preferredHeight: 32
                leftPadding: 4
                enabled: settingsButton.enabled
                text: settingsButton.text
                onClicked: pane.configure()
                contentItem: Label { text: settingsButton.text; verticalAlignment: Text.AlignVCenter }
            }
        }
    }
}
