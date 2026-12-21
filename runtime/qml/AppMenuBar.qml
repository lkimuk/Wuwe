import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

MenuBar {
    id: bar
    required property var shell
    required property var agent
    spacing: 0
    padding: 0
    background: null
    delegate: MenuBarItem {
        id: entry
        implicitHeight: 30
        implicitWidth: contentItem.implicitWidth + 20
        padding: 0
        hoverEnabled: true
        contentItem: Label {
            text: entry.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: 13
            renderType: Text.NativeRendering
        }
        background: Rectangle {
            radius: 6
            color: entry.hovered || entry.highlighted ? (bar.shell.dark ? "#333333" : "#ecedef") : "transparent"
        }
    }

    component CompactMenu: Menu {
        id: popup
        padding: 6
        spacing: 2
        margins: 5
        width: 250
        dim: false
        background: Rectangle {
            radius: 12
            color: bar.shell.dark ? "#222224" : "#ffffff"
            border.color: bar.shell.dark ? "#414144" : "#d9dade"
        }
        delegate: MenuItem {
            id: item
            implicitHeight: 30
            horizontalPadding: 10
            verticalPadding: 2
            contentItem: RowLayout {
                spacing: 12
                opacity: item.enabled ? 1 : 0.46
                Label { text: item.text; Layout.fillWidth: true; elide: Text.ElideRight }
                Label {
                    color: palette.placeholderText
                    text: item.action && item.action.shortcut ? item.action.shortcut.toString() : ""
                }
            }
            background: Rectangle {
                radius: 7
                color: item.highlighted ? (bar.shell.dark ? "#38383a" : "#e9edf5") : "transparent"
            }
        }
    }
    CompactMenu {
        objectName: "fileMenu"
        title: qsTr("File")
        Action {
            text: qsTr("New chat"); shortcut: "Ctrl+N"
            enabled: !bar.agent.running && bar.shell.commandsEnabled
            onTriggered: bar.shell.newChat()
        }
        Action {
            text: qsTr("Open folder…"); shortcut: "Ctrl+O"
            enabled: !bar.agent.running && bar.shell.commandsEnabled
            onTriggered: bar.shell.chooseFolder()
        }
        MenuSeparator { }
        Action { text: qsTr("Quit"); onTriggered: bar.shell.close() }
    }
    CompactMenu {
        objectName: "viewMenu"
        title: qsTr("View")
        Action {
            text: bar.shell.sidebarHidden ? qsTr("Show sidebar") : qsTr("Hide sidebar")
            shortcut: "Ctrl+B"; enabled: bar.shell.commandsEnabled
            onTriggered: bar.shell.toggleSidebar()
        }
        Action {
            text: bar.shell.dark ? qsTr("Light theme") : qsTr("Dark theme")
            onTriggered: bar.shell.toggleTheme()
        }
    }
    CompactMenu {
        title: qsTr("Navigation")
        Action {
            text: qsTr("Search chats"); shortcut: "Ctrl+K"; enabled: bar.shell.commandsEnabled
            onTriggered: bar.shell.searchChats()
        }
        Action {
            text: qsTr("Focus prompt"); shortcut: "Ctrl+I"
            enabled: bar.shell.commandsEnabled && !bar.agent.running
            onTriggered: bar.shell.focusPrompt()
        }
    }
    CompactMenu {
        title: qsTr("Workspace")
        Action {
            text: qsTr("Open in a new chat…")
            enabled: !bar.agent.running
            onTriggered: bar.shell.chooseFolder()
        }
        Action {
            text: bar.agent.workspaceConnected ? qsTr("Disconnect workspace") : qsTr("Reconnect workspace…")
            enabled: !!bar.agent.workspace && !bar.agent.running
            onTriggered: bar.shell.changeConnection()
        }
    }
    CompactMenu {
        title: qsTr("Options")
        Action {
            text: qsTr("Model settings…"); shortcut: "Ctrl+,"
            enabled: bar.shell.commandsEnabled && !bar.agent.running && !!bar.shell.settings
            onTriggered: bar.shell.configure()
        }
    }
    CompactMenu {
        title: qsTr("Help")
        Action { text: qsTr("Getting started"); shortcut: "F1"; enabled: bar.shell.commandsEnabled; onTriggered: bar.shell.showGuide() }
        Action { text: qsTr("About Wuwe Runtime"); onTriggered: bar.shell.showAbout() }
    }
}
