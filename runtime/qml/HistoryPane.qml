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

    component ConversationMenuItem: MenuItem {
        id: menuEntry
        property string iconName: ""
        property bool destructive: false
        readonly property color foregroundColor: destructive
            ? (pane.dark ? "#e69095" : "#b33e48") : pane.foreground
        implicitWidth: menuLabel.implicitWidth + 44
        implicitHeight: 32
        hoverEnabled: true
        leftPadding: 10
        rightPadding: 10
        topPadding: 6
        bottomPadding: 6
        contentItem: RowLayout {
            spacing: 8
            MessageIcon {
                name: menuEntry.iconName
                color: menuEntry.foregroundColor
                Layout.preferredWidth: 14
                Layout.preferredHeight: 14
            }
            Label {
                id: menuLabel
                Layout.fillWidth: true
                text: menuEntry.text
                color: menuEntry.foregroundColor
                font.pixelSize: 12
                elide: Text.ElideRight
            }
        }
        background: Rectangle {
            radius: 12
            color: menuEntry.down ? (pane.dark ? "#404040" : "#e8e9ed")
                 : menuEntry.highlighted || menuEntry.hovered
                   ? (pane.dark ? "#383838" : "#eff0f2") : "transparent"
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
                rightPadding: 36
                readonly property bool current: modelData.id === pane.agent.activeSessionId
                property bool renaming: false
                property bool renamePending: false
                function beginRename() {
                    titleEditor.text = entry.text
                    renaming = true
                    titleEditor.forceActiveFocus()
                    titleEditor.selectAll()
                }
                hoverEnabled: true
                enabled: !pane.agent.running && !pane.agent.savePending
                text: modelData.title.replace(/[\r\n\u2028\u2029]+/g, " ")
                Accessible.name: text
                ToolTip {
                    id: hint
                    delay: 600
                    visible: !entry.renaming && entry.hovered && !more.hovered && !actions.visible &&
                             (title.truncated || !!entry.modelData.folder || entry.modelData.pending)
                    text: entry.text + (entry.modelData.folder ? "\n" + entry.modelData.folder : "") +
                          (entry.modelData.pending ? "\n" + qsTr("Pending") : "")
                    contentItem: Label { text: hint.text; textFormat: Text.PlainText }
                }
                onClicked: if (!renaming && !current) pane.agent.selectSession(modelData.id)
                background: Rectangle {
                    color: entry.current || entry.down ? pane.selectedSurface
                        : entry.hovered || more.hovered || actions.visible ? pane.hoverSurface : "transparent"
                    radius: 6
                    border.width: entry.visualFocus ? 1 : 0
                    border.color: pane.focusColor
                }
                contentItem: Label {
                    id: title
                    visible: !entry.renaming
                    color: pane.foreground
                    text: entry.text
                    textFormat: Text.PlainText
                    font.pixelSize: 14
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.NoWrap
                    maximumLineCount: 1
                    elide: Text.ElideRight
                }
                TextField {
                    id: titleEditor
                    objectName: "chatTitleEditor"
                    anchors { left: parent.left; right: parent.right; margins: 5; verticalCenter: parent.verticalCenter }
                    height: 26; padding: 5; topPadding: 0; bottomPadding: 0
                    visible: entry.renaming; selectByMouse: true; maximumLength: 128
                    font.pixelSize: 13; color: pane.foreground
                    Accessible.name: qsTr("Rename conversation")
                    background: Rectangle { radius: 3; color: pane.color; border.color: pane.focusColor }
                    function finish(save) {
                        if (!entry.renaming) return
                        const name = text.trim()
                        entry.renaming = false
                        if (save && name && name !== entry.text) pane.agent.renameSession(entry.modelData.id, name)
                    }
                    onAccepted: finish(true)
                    onEditingFinished: finish(true)
                    Keys.onEscapePressed: { finish(false); entry.forceActiveFocus() }
                }
                ActionButton {
                    id: more
                    objectName: "chatActions"
                    anchors.right: parent.right; anchors.rightMargin: 4
                    anchors.verticalCenter: parent.verticalCenter
                    width: 28; height: 28; padding: 6
                    iconName: "runtime-more"
                    text: qsTr("Chat actions")
                    visible: !entry.renaming && !entry.modelData.pending
                    opacity: entry.hovered || entry.current || entry.activeFocus || hovered || activeFocus || actions.visible ? 1 : 0
                    onClicked: actions.open()
                    Menu {
                        id: actions
                        objectName: "chatActionsMenu"
                        x: more.width - width; y: more.height + 4
                        width: Math.max(144, renameAction.implicitWidth + 8, deleteAction.implicitWidth + 8)
                        padding: 4; spacing: 2; margins: 8
                        onClosed: if (entry.renamePending) { entry.renamePending = false; Qt.callLater(entry.beginRename) }
                        background: Rectangle {
                            radius: 16; color: pane.dark ? "#303030" : "#fafbfc"
                            border.color: pane.dark ? "#404040" : "#dedee2"
                        }
                        ConversationMenuItem {
                            id: renameAction
                            objectName: "renameChat"
                            iconName: "pencil"; text: qsTr("Rename")
                            onTriggered: entry.renamePending = true
                        }
                        ConversationMenuItem {
                            id: deleteAction
                            iconName: "trash"; destructive: true; text: qsTr("Delete")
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
