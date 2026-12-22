import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: pane
    required property var agent
    required property bool dark
    property bool collapsed: false
    signal configure()
    signal newChat()
    signal deleteChat(string id)
    color: dark ? "#1b1b1b" : "#f8f9fa"
    readonly property color foreground: dark ? "#ededed" : "#202124"
    readonly property color secondary: dark ? "#a0a0a0" : "#737983"
    readonly property color hoverSurface: dark ? "#262626" : "#f0f1f3"
    readonly property color selectedSurface: dark ? "#2c2c2c" : "#ecedef"
    readonly property color focusColor: "#7399e6"
    readonly property var rows: agent.sessions.filter(item => item.messageCount || item.folder || item.pending)
    function searchChats() { searchWindow.openSearch() }
    ConversationSearchWindow {
        id: searchWindow
        transientParent: pane.Window.window
        history: pane.agent
        dark: pane.dark
    }
    component ActionButton: AbstractButton {
        id: action
        property string iconName: ""
        implicitWidth: 32
        implicitHeight: 32
        padding: 8
        hoverEnabled: true
        Accessible.name: text
        ToolTip.text: text
        ToolTip.visible: hovered && text.length > 0
        ToolTip.delay: 500
        contentItem: MessageIcon {
            name: action.iconName
            color: action.hovered || action.activeFocus ? pane.foreground : pane.secondary
            opacity: action.enabled ? 1 : 0.4
        }
        background: Rectangle {
            radius: 5
            color: action.down ? pane.selectedSurface
                 : action.hovered ? pane.hoverSurface : "transparent"
            border.width: action.visualFocus ? 1 : 0
            border.color: pane.focusColor
        }
    }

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
            ActionButton {
                id: searchButton
                objectName: "searchChats"
                visible: !pane.collapsed
                iconName: "runtime-search"
                text: qsTr("Search conversations")
                contentItem: Item {
                    Rectangle {
                        x: 1; y: 1; width: 10; height: 10
                        radius: 5
                        color: "transparent"
                        border.width: 1.3
                        border.color: searchButton.hovered ? pane.foreground : pane.secondary
                        antialiasing: true
                    }
                    Rectangle {
                        x: 10; y: 10; width: 6; height: 1.3
                        rotation: 45
                        transformOrigin: Item.Left
                        radius: 0.65
                        color: searchButton.hovered ? pane.foreground : pane.secondary
                        antialiasing: true
                    }
                }
                onClicked: pane.searchChats()
            }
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
                text: qsTr("No recent chats")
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
