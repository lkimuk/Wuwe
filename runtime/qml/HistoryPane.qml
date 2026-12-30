pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: pane
    required property var agent
    required property var shell
    required property bool dark
    required property bool collapsed
    signal toggleSidebar()
    readonly property int expandedWidth: Math.round(Math.max(214, Math.min(280, shell.width * 0.22)))
    property real collapseProgress: collapsed ? 1 : 0
    Behavior on collapseProgress { NumberAnimation { duration: 160; easing.type: Easing.InOutCubic } }
    width: Math.round(expandedWidth + (56 - expandedWidth) * collapseProgress)
    property string initialState: ""
    readonly property var projects: sidebarModel.projectList.filter(group => !sidebarModel.hidden.includes(group.path))
    readonly property var currentProject: sidebarModel.catalog.projects.get(agent.workspace)
    signal saveState(string state)
    signal configure()
    signal newChat()
    signal openProject()
    signal newProjectChat(url folder)
    signal deleteChat(string id)

    color: dark ? "#1b1b1b" : "#f8f9fa"
    readonly property color foreground: dark ? "#ededed" : "#202124"
    readonly property color normal: dark ? "#cecece" : "#42464d"
    readonly property color secondary: dark ? "#a0a0a0" : "#656a73"
    readonly property color hoverSurface: dark ? "#262626" : "#eef0f2"
    readonly property color selectedSurface: dark ? "#313131" : "#e5e8ec"
    readonly property color divider: dark ? "#303030" : "#e2e5e9"
    readonly property color focusColor: dark ? "#89adf0" : "#3469bf"
    readonly property bool busy: agent.running || agent.savePending
    readonly property int inset: 11
    readonly property int indent: 43

    HistoryModel {
        id: sidebarModel
        sessions: pane.agent.sessions
        onSave: state => pane.saveState(state)
    }
    // Preserve the viewport when a group changes size, even far down the list.
    function updateGroups(change) {
        const first = historyList.indexAt(1, historyList.contentY + 1)
        const anchor = historyList.itemAtIndex(first)
        const clipped = anchor ? historyList.contentY - anchor.y : 0
        change()
        historyList.forceLayout()
        if (first < 0 || first >= historyList.count) return
        historyList.positionViewAtIndex(first, ListView.Beginning)
        const restored = historyList.itemAtIndex(first)
        if (restored && clipped > 0 && Math.abs(restored.y - historyList.contentY) < 1) {
            historyList.contentY += clipped
            historyList.returnToBounds()
        }
    }
    function revealActive(openGroup = true) {
        const id = agent.activeSessionId
        if (openGroup) {
            sidebarModel.markRead(id)
            sidebarModel.reveal(id)
        }
        const row = sidebarModel.rows.findIndex(item => item.id === id)
        if (row >= 0) {
            historyList.forceLayout()
            historyList.positionViewAtIndex(row, ListView.Contain)
        }
    }
    Component.onCompleted: {
        sidebarModel.restore(initialState)
        const active = sidebarModel.catalog.byId.get(agent.activeSessionId)
        if (active && !sidebarModel.hidden.includes(active.workspace) && !sidebarModel.folded.includes(active.workspace))
            sidebarModel.reveal(active.id)
        Qt.callLater(revealActive, false)
    }
    Connections {
        target: pane.agent
        function onActiveSessionChanged() { Qt.callLater(pane.revealActive) }
    }
    function searchChats() { searchWindow.openSearch() }
    ConversationSearchWindow {
        id: searchWindow
        transientParent: pane.Window.window
        history: pane.agent
        projectNames: sidebarModel.aliases
        dark: pane.dark
        onResultOpened: Qt.callLater(pane.revealActive)
    }

    component Surface: Rectangle {
        required property AbstractButton button
        property bool selected: false
        property bool hot: false
        radius: 7
        color: selected || button.down ? pane.selectedSurface
             : hot || button.hovered ? pane.hoverSurface : "transparent"
        border.width: button.visualFocus ? 1 : 0
        border.color: pane.focusColor
    }
    component ActionButton: AbstractButton {
        id: action
        required property string iconName
        implicitWidth: 28; implicitHeight: 28; padding: 7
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
        background: Surface {
            button: action; radius: 5
            color: action.down || action.hovered ? pane.divider : "transparent"
        }
    }
    component ShortcutRow: AbstractButton {
        id: command
        required property string iconName
        required property string keys
        Layout.fillWidth: true
        Layout.preferredHeight: 36
        hoverEnabled: true
        horizontalPadding: pane.collapsed ? 8 : pane.inset
        Accessible.name: text
        ToolTip.visible: pane.collapsed && hovered
        ToolTip.delay: 400
        ToolTip.text: text + "  " + keys
        background: Surface { button: command }
        contentItem: RowLayout {
            spacing: 10
            opacity: command.enabled ? 1 : 0.45
            MessageIcon {
                Layout.preferredWidth: 16; Layout.preferredHeight: 16
                Layout.alignment: Qt.AlignHCenter
                name: command.iconName; color: pane.normal
            }
            Label {
                visible: !pane.collapsed
                Layout.fillWidth: true
                text: command.text; color: pane.foreground; font.pixelSize: 13
                elide: Text.ElideRight
            }
            Label {
                visible: !pane.collapsed && implicitWidth + 62 + command.fontMetricsWidth < command.width
                text: command.keys; color: pane.secondary; font.pixelSize: 11
            }
        }
        readonly property real fontMetricsWidth: metrics.advanceWidth(text)
        FontMetrics { id: metrics; font: command.font }
    }
    component MenuEntry: MenuItem {
        id: menuEntry
        required property string iconName
        property bool destructive: false
        readonly property color ink: destructive ? (pane.dark ? "#e69095" : "#b33e48") : pane.foreground
        implicitWidth: menuLabel.implicitWidth + 46
        implicitHeight: 32
        hoverEnabled: true
        horizontalPadding: 10
        contentItem: RowLayout {
            spacing: 9
            MessageIcon {
                name: menuEntry.iconName; color: menuEntry.ink
                Layout.preferredWidth: 14; Layout.preferredHeight: 14
            }
            Label {
                id: menuLabel
                Layout.fillWidth: true
                text: menuEntry.text; color: menuEntry.ink; font.pixelSize: 13
                elide: Text.ElideRight
            }
        }
        background: Rectangle {
            radius: 6
            color: menuEntry.highlighted || menuEntry.hovered ? pane.selectedSurface : "transparent"
        }
    }
    component HistoryLoader: Loader {
        required property var modelData
        width: historyList.width
        sourceComponent: {
            switch (modelData.kind) {
            case "pinned": case "projects": case "recent": return heading
            case "more": case "open": case "new": return utilityRow
            default: return historyRow
            }
        }
    }

    Rectangle {
        anchors { top: parent.top; right: parent.right; bottom: parent.bottom }
        width: 1; color: pane.divider
    }
    Item {
        id: sidebarHeader
        objectName: "sidebarHeader"
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 32 + Math.round(34 * pane.collapseProgress)
        AppMenuBar {
            id: menuButton
            objectName: "titleMenuButton"
            x: 10 + Math.round(4 * pane.collapseProgress); y: 2
            width: 28; height: 28
            shell: pane.shell
            agent: pane.agent
        }
        Label {
            objectName: "desktopTitle"
            anchors { left: menuButton.right; leftMargin: 8; right: toggle.left; rightMargin: 8; verticalCenter: menuButton.verticalCenter }
            text: pane.shell.title
            font.pixelSize: 14; font.weight: Font.DemiBold
            color: pane.foreground
            opacity: Math.max(0, 1 - 2 * pane.collapseProgress)
            visible: opacity > 0
            elide: Text.ElideRight
        }
        AgentButton {
            id: toggle
            objectName: "toggleHistory"
            anchors { right: parent.right; rightMargin: 14; bottom: parent.bottom; bottomMargin: 2 }
            width: 28; height: 28
            text: pane.collapsed ? qsTr("Show sidebar") : qsTr("Hide sidebar")
            symbol: "sidebar"
            onClicked: pane.toggleSidebar()
        }
    }
    ColumnLayout {
        anchors { top: sidebarHeader.bottom; bottom: parent.bottom; left: parent.left; right: parent.right }
        anchors.margins: pane.collapsed ? 12 : 8
        anchors.topMargin: 8
        spacing: 0
        ShortcutRow {
            objectName: "newChat"
            text: qsTr("New chat"); iconName: "compose"; keys: "Ctrl+N"
            enabled: !pane.busy
            onClicked: pane.newChat()
        }
        ShortcutRow {
            objectName: "searchChats"
            text: qsTr("Search conversations"); iconName: "search"; keys: "Ctrl+K"
            onClicked: pane.searchChats()
        }
        ActionButton {
            visible: pane.collapsed
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 32; Layout.preferredHeight: 32; padding: 8
            iconName: "folder-add"; text: qsTr("Open project folder")
            enabled: !pane.busy
            onClicked: pane.openProject()
        }
        ListView {
            id: historyList
            objectName: "chatHistoryList"
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.topMargin: 4; Layout.bottomMargin: 8
            visible: !pane.collapsed
            clip: true
            model: sidebarModel.rows
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { }
            delegate: HistoryLoader { }
        }
        Item { visible: pane.collapsed; Layout.fillHeight: true }
        Rectangle {
            Layout.fillWidth: true; Layout.leftMargin: 6; Layout.rightMargin: 6
            Layout.bottomMargin: 6; implicitHeight: 1; color: pane.divider
        }
        ShortcutRow {
            objectName: "providerSettings"
            text: qsTr("Settings"); iconName: "settings"; keys: "Ctrl+,"
            enabled: !pane.agent.running
            onClicked: pane.configure()
        }
    }

    Component {
        id: heading
        Item {
            id: section
            readonly property string kind: (parent as HistoryLoader).modelData.kind
            height: 42
            RowLayout {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: pane.inset; rightMargin: 5 }
                height: 32; spacing: 0
                Label {
                    Layout.fillWidth: true
                    text: section.kind === "projects" ? qsTr("Projects")
                          : section.kind === "pinned" ? qsTr("Pinned") : qsTr("Recent chats")
                    font.pixelSize: 12; font.weight: Font.DemiBold; color: pane.secondary
                }
                ActionButton {
                    objectName: "showHiddenProjects"
                    visible: section.kind === "projects" && sidebarModel.hidden.length > 0
                    iconName: sidebarModel.showHidden ? "hide" : "eye"
                    text: sidebarModel.showHidden ? qsTr("Hide hidden projects") : qsTr("Show hidden projects")
                    onClicked: sidebarModel.showHidden = !sidebarModel.showHidden
                }
                ActionButton {
                    objectName: "openProject"
                    visible: section.kind === "projects"
                    padding: 6; iconName: "folder-add"; text: qsTr("Open project folder")
                    enabled: !pane.busy
                    onClicked: pane.openProject()
                }
            }
        }
    }
    Component {
        id: utilityRow
        AbstractButton {
            id: utility
            readonly property var row: (parent as HistoryLoader).modelData
            readonly property bool more: row.kind === "more"
            objectName: more ? "projectShowMore" : "projectStart"
            height: more ? 28 : 32
            leftPadding: row.kind === "open" ? pane.inset : pane.indent
            hoverEnabled: true; enabled: more || !pane.busy
            text: more ? (row.all ? qsTr("Show less") : qsTr("Show more"))
                       : row.kind === "open" ? qsTr("Open project folder") : qsTr("New chat")
            onClicked: {
                if (more) pane.updateGroups(() => sidebarModel.expanded = sidebarModel.toggle(sidebarModel.expanded, row.path))
                else if (row.kind === "open") pane.openProject()
                else pane.newProjectChat(row.url)
            }
            background: Surface { button: utility }
            contentItem: RowLayout {
                spacing: 7
                MessageIcon {
                    visible: !utility.more
                    Layout.preferredWidth: 14; Layout.preferredHeight: 14
                    name: utility.row.kind === "open" ? "folder" : "plus"; color: pane.secondary
                }
                Label {
                    Layout.fillWidth: true
                    text: utility.text; font.pixelSize: utility.more ? 12 : 13
                    color: utility.hovered ? pane.foreground : pane.secondary
                    elide: Text.ElideRight
                }
            }
        }
    }
    Component {
        id: historyRow
        AbstractButton {
            id: entry
            readonly property var row: (parent as HistoryLoader).modelData
            readonly property bool project: row.kind === "project"
            readonly property bool open: project && !sidebarModel.folded.includes(row.path)
            readonly property bool pinned: project ? sidebarModel.favorites.includes(row.path) : sidebarModel.pinned.includes(row.id)
            readonly property bool hiddenProject: project && sidebarModel.hidden.includes(row.path)
            readonly property bool current: !project && row.id === pane.agent.activeSessionId
            readonly property bool unread: !project && sidebarModel.unread.includes(row.id)
            readonly property bool approval: !!row.pending && row.status === "waiting_for_approval"
            readonly property bool waiting: !!row.pending && row.status === "waiting_for_input"
            readonly property bool working: current && pane.agent.running && !approval && !waiting
            readonly property string statusText: waiting ? qsTr("Waiting for your reply") : approval ? qsTr("Awaiting approval") : working ? qsTr("Working…")
                : row.pending ? qsTr("Pending") : unread ? qsTr("Unread") : ""
            readonly property bool showActions: !renaming && !row.pending &&
                (hovered || activeFocus || more.hovered || more.activeFocus || addChat.hovered || addChat.activeFocus || actions.visible)
            property bool renaming: false
            property bool renamePending: false
            objectName: project ? "projectRow" : "historyChat-" + row.id
            height: project ? 36 : 31
            leftPadding: project ? 8 : row.workspace && !pinned ? pane.indent : pane.inset
            rightPadding: showActions ? (project ? 61 : 33) : statusText ? 27 : 11
            hoverEnabled: true
            enabled: project || !pane.busy
            text: (project ? row.name : row.title).replace(/[\r\n\u2028\u2029]+/g, " ")
            Accessible.name: text
            Accessible.description: project ? row.path : statusText
            Accessible.checkable: project
            Accessible.checked: open
            onClicked: {
                if (renaming) return
                if (project) {
                    pane.updateGroups(() => sidebarModel.folded = sidebarModel.toggle(sidebarModel.folded, row.path))
                    sidebarModel.persist()
                } else if (current || pane.agent.selectSession(row.id)) sidebarModel.markRead(row.id)
            }
            Keys.onMenuPressed: if (more.visible) actions.open()
            Keys.onPressed: event => {
                if (event.key === Qt.Key_F2 && more.visible) { beginRename(); event.accepted = true }
            }
            function beginRename() {
                editor.text = project ? sidebarModel.aliases[row.path] || row.folder : text
                renaming = true
                editor.forceActiveFocus()
                editor.selectAll()
            }
            ToolTip {
                id: hint
                delay: 550
                visible: !entry.renaming && entry.hovered && !more.hovered && !addChat.hovered && !actions.visible &&
                         (entry.project || title.truncated || !!entry.row.workspace || entry.statusText.length > 0)
                text: entry.project ? entry.row.path : entry.text + (entry.row.workspace ? "\n" + entry.row.workspace : "") +
                    (entry.statusText ? "\n" + entry.statusText : "")
                contentItem: Label { text: hint.text; textFormat: Text.PlainText }
            }
            background: Surface {
                button: entry; selected: entry.current
                hot: more.hovered || addChat.hovered || actions.visible
            }
            contentItem: RowLayout {
                visible: !entry.renaming
                spacing: 5
                MessageIcon {
                    visible: entry.project
                    Layout.preferredWidth: 10; Layout.preferredHeight: 10
                    name: "chevron"; rotation: entry.open ? 90 : 0; color: pane.secondary
                }
                MessageIcon {
                    visible: entry.project || entry.pinned
                    Layout.preferredWidth: 15; Layout.preferredHeight: 15
                    name: entry.hiddenProject ? "hide" : entry.project ? (entry.open ? "folder-open" : "folder") : "pin"
                    color: pane.secondary
                }
                Label {
                    id: title
                    Layout.fillWidth: true
                    text: entry.text; textFormat: Text.PlainText
                    color: entry.current || entry.project || entry.hovered || entry.unread ? pane.foreground : pane.normal
                    font.pixelSize: 13
                    font.weight: entry.project || entry.unread ? Font.DemiBold : Font.Normal
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.NoWrap; maximumLineCount: 1
                    elide: entry.project ? Text.ElideMiddle : Text.ElideRight
                }
                MessageIcon {
                    visible: entry.project && entry.pinned
                    Layout.preferredWidth: 12; Layout.preferredHeight: 12
                    name: "pin"; color: pane.secondary
                }
            }
            Rectangle {
                objectName: "chatStatus"
                visible: !entry.showActions && !entry.renaming && entry.statusText.length > 0
                anchors { right: parent.right; rightMargin: 15; verticalCenter: parent.verticalCenter }
                width: entry.working ? 10 : 7; height: width; radius: width / 2
                color: entry.working ? "transparent" : (entry.approval || entry.waiting) ? (pane.dark ? "#efba68" : "#ac610a")
                    : entry.unread ? pane.focusColor : pane.secondary
                border.width: entry.working ? 2 : 0
                border.color: pane.focusColor
            }
            TextField {
                id: editor
                objectName: entry.project ? "projectTitleEditor" : "chatTitleEditor"
                anchors { left: parent.left; right: parent.right; leftMargin: entry.leftPadding - 5; rightMargin: 5; verticalCenter: parent.verticalCenter }
                height: 26; padding: 5; topPadding: 0; bottomPadding: 0
                visible: entry.renaming; selectByMouse: true; maximumLength: 128
                font.pixelSize: 13; color: pane.foreground
                Accessible.name: entry.project ? qsTr("Rename project") : qsTr("Rename conversation")
                background: Rectangle { radius: 5; color: pane.color; border.color: pane.focusColor }
                function finish(save) {
                    if (!entry.renaming) return
                    const name = text.trim()
                    entry.renaming = false
                    if (!save) return
                    if (entry.project) sidebarModel.rename(entry.row.path, name === entry.row.folder ? "" : name)
                    else if (name && name !== entry.text) pane.agent.renameSession(entry.row.id, name)
                }
                onAccepted: finish(true)
                onEditingFinished: finish(true)
                Keys.onEscapePressed: { finish(false); entry.forceActiveFocus() }
            }
            ActionButton {
                id: addChat
                objectName: "newProjectChat"
                anchors { right: more.left; verticalCenter: parent.verticalCenter }
                visible: entry.project && !entry.renaming
                opacity: entry.showActions ? 1 : 0
                iconName: "plus"; text: qsTr("New chat in %1").arg(entry.text)
                enabled: !pane.busy
                onClicked: pane.newProjectChat(entry.row.url)
            }
            ActionButton {
                id: more
                objectName: entry.project ? "projectActions" : "chatActions"
                anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
                iconName: "runtime-more"
                text: entry.project ? qsTr("Project actions") : qsTr("Chat actions")
                visible: !entry.renaming && !entry.row.pending
                opacity: entry.showActions ? 1 : 0
                onClicked: actions.open()
                Menu {
                    id: actions
                    objectName: entry.project ? "projectActionsMenu" : "chatActionsMenu"
                    x: more.width - width; y: more.height + 3
                    width: Math.max(162, pinAction.implicitWidth + 10, renameAction.implicitWidth + 10, lastAction.implicitWidth + 10)
                    padding: 5; spacing: 1; margins: 8
                    onClosed: if (entry.renamePending) { entry.renamePending = false; Qt.callLater(entry.beginRename) }
                    background: Rectangle {
                        radius: 10; color: pane.dark ? "#252525" : "#ffffff"
                        border.color: pane.dark ? "#414141" : "#dedee2"
                    }
                    MenuEntry {
                        id: pinAction
                        objectName: entry.project ? "pinProject" : "pinChat"
                        iconName: "pin"
                        text: entry.project ? (entry.pinned ? qsTr("Unpin project") : qsTr("Pin project"))
                                            : (entry.pinned ? qsTr("Unpin chat") : qsTr("Pin chat"))
                        onTriggered: {
                            if (entry.project) sidebarModel.favorites = sidebarModel.toggle(sidebarModel.favorites, entry.row.path)
                            else sidebarModel.pinned = sidebarModel.toggle(sidebarModel.pinned, entry.row.id)
                            sidebarModel.persist()
                        }
                    }
                    MenuEntry {
                        id: renameAction
                        objectName: entry.project ? "renameProject" : "renameChat"
                        iconName: "pencil"; text: entry.project ? qsTr("Rename project") : qsTr("Rename")
                        onTriggered: entry.renamePending = true
                    }
                    MenuEntry {
                        objectName: "toggleUnread"
                        visible: !entry.project
                        height: visible ? implicitHeight : 0
                        iconName: "dot"; text: entry.unread ? qsTr("Mark as read") : qsTr("Mark as unread")
                        onTriggered: {
                            sidebarModel.unread = sidebarModel.toggle(sidebarModel.unread, entry.row.id)
                            sidebarModel.persist()
                        }
                    }
                    MenuEntry {
                        id: lastAction
                        objectName: entry.project ? "hideProject" : "deleteChat"
                        iconName: entry.project ? (entry.hiddenProject ? "eye" : "hide") : "trash"
                        destructive: !entry.project
                        text: entry.project ? (entry.hiddenProject ? qsTr("Restore project") : qsTr("Hide project")) : qsTr("Delete")
                        onTriggered: {
                            if (!entry.project) { pane.deleteChat(entry.row.id); return }
                            sidebarModel.hidden = sidebarModel.toggle(sidebarModel.hidden, entry.row.path)
                            sidebarModel.showHidden = false
                            sidebarModel.persist()
                        }
                    }
                }
            }
        }
    }
}
