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
        cascade: true
        background: Rectangle {
            radius: 12
            color: bar.shell.dark ? "#222224" : "#ffffff"
            border.color: bar.shell.dark ? "#414144" : "#d9dade"
        }
        delegate: MenuItem {
            id: item
            implicitHeight: 30
            indicator: null
            arrow: null
            horizontalPadding: 10
            verticalPadding: 2
            contentItem: RowLayout {
                spacing: 12
                opacity: item.enabled ? 1 : 0.46
                Label { text: item.text; Layout.fillWidth: true; elide: Text.ElideRight }
                Label {
                    color: palette.placeholderText
                    text: item.subMenu ? "›" : item.checked ? "✓"
                        : item.action && item.action.shortcut ? item.action.shortcut.toString() : ""
                    font.pixelSize: item.subMenu ? 19 : 13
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
        CompactMenu {
            objectName: "preferencesMenu"
            title: qsTr("Preferences")
            width: 196
            Action {
                objectName: "preferencesAction"
                text: qsTr("Settings"); shortcut: "Ctrl+,"
                enabled: bar.shell.commandsEnabled && !bar.agent.running && !!bar.shell.settings
                onTriggered: bar.shell.configure()
            }
            MenuSeparator { }
            CompactMenu {
                objectName: "themeMenu"
                title: qsTr("Theme")
                width: 162
                ActionGroup { id: themes }
                Action {
                    objectName: "darkTheme"; text: qsTr("Dark")
                    ActionGroup.group: themes; checkable: true; checked: bar.shell.themeMode === "dark"
                    onTriggered: bar.shell.themeMode = "dark"
                }
                Action {
                    objectName: "lightTheme"; text: qsTr("Light")
                    ActionGroup.group: themes; checkable: true; checked: bar.shell.themeMode === "light"
                    onTriggered: bar.shell.themeMode = "light"
                }
                Action {
                    objectName: "systemTheme"; text: qsTr("System")
                    ActionGroup.group: themes; checkable: true; checked: bar.shell.themeMode === "system"
                    onTriggered: bar.shell.themeMode = "system"
                }
            }
            CompactMenu {
                objectName: "languageMenu"
                title: qsTr("Language")
                width: 162
                ActionGroup { id: languages }
                Action {
                    objectName: "englishLanguage"; text: qsTr("English")
                    ActionGroup.group: languages; checkable: true; checked: bar.shell.languageMode === "en_US"
                    onTriggered: bar.shell.languageMode = "en_US"
                }
                Action {
                    objectName: "chineseLanguage"; text: qsTr("Simplified Chinese")
                    ActionGroup.group: languages; checkable: true; checked: bar.shell.languageMode === "zh_CN"
                    onTriggered: bar.shell.languageMode = "zh_CN"
                }
                Action {
                    objectName: "systemLanguage"; text: qsTr("System")
                    ActionGroup.group: languages; checkable: true; checked: bar.shell.languageMode === "system"
                    onTriggered: bar.shell.languageMode = "system"
                }
            }
        }
        MenuSeparator { }
        Action { text: qsTr("Quit"); onTriggered: bar.shell.close() }
    }
    CompactMenu {
        title: qsTr("Help")
        Action { text: qsTr("Getting started"); shortcut: "F1"; enabled: bar.shell.commandsEnabled; onTriggered: bar.shell.showGuide() }
        Action { text: qsTr("About Wuwe Runtime"); onTriggered: bar.shell.showAbout() }
    }
}
