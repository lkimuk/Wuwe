pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: bar
    required property var agent
    property var clipboard: null
    required property var projects
    required property var currentProject
    required property var settings
    required property string modelName
    required property bool dark
    signal chooseFolder()
    signal useProject(url folder)
    signal leaveProject()
    signal changeConnection()
    signal configure()
    signal selected()
    readonly property bool busy: agent.running || agent.savePending
    readonly property bool scoped: !!agent.workspace
    readonly property bool connected: scoped && agent.workspaceConnected
    readonly property string branch: connected ? agent.gitBranch : ""
    readonly property string folderName: currentProject ? currentProject.name : agent.workspace.split(/[\\/]/).pop()
    readonly property string scopeText: connected ? qsTr("Files + commands") : qsTr("Disconnected")
    readonly property color ink: dark ? "#d3d3d5" : "#40454e"
    readonly property color muted: dark ? "#aaaab0" : "#666b75"
    readonly property color hover: dark ? "#2b2b2d" : "#eef0f3"
    readonly property color accent: dark ? "#91b4f3" : "#3166b2"
    readonly property color warning: dark ? "#efbc72" : "#945711"
    spacing: 2
    height: 34
    function openProjectMenu() {
        if (busy) return
        if (!scoped && !projects.length) chooseFolder()
        else projectMenu.open()
    }
    function openPermissions() {
        if (connected && permissionButton.enabled) permissions.open()
    }
    function openModels() { modelSelector.openSelector() }
    onBusyChanged: if (busy) { projectMenu.close(); connectionMenu.close(); permissions.close() }
    Connections {
        target: bar.agent
        function onActiveSessionChanged() { projectMenu.close(); connectionMenu.close(); permissions.close() }
    }

    component Field: AbstractButton {
        id: field
        required property string iconName
        required property string hint
        property bool arrow: false
        property bool active: false
        property color ink: bar.ink
        implicitWidth: Math.ceil(caption.implicitWidth) + (arrow ? 49 : 35)
        implicitHeight: 29
        horizontalPadding: 7
        hoverEnabled: true
        Accessible.name: text
        Accessible.description: hint
        ToolTip {
            delay: 450
            visible: field.hovered && !field.active && !!field.hint
            contentItem: Label { text: field.hint; textFormat: Text.PlainText }
        }
        contentItem: RowLayout {
            spacing: 6
            MessageIcon {
                Layout.preferredWidth: 14; Layout.preferredHeight: 14
                name: field.iconName; color: field.ink
            }
            Label {
                id: caption
                Layout.fillWidth: true; Layout.minimumWidth: 0
                text: field.text; textFormat: Text.PlainText
                font.pixelSize: 12; font.weight: Font.Medium
                color: field.ink; elide: Text.ElideMiddle; maximumLineCount: 1
            }
            MessageIcon {
                visible: field.arrow
                Layout.preferredWidth: 9; Layout.preferredHeight: 9
                name: "chevron"; rotation: 90; color: bar.muted
            }
        }
        background: Rectangle {
            radius: 6; color: field.hovered || field.active ? bar.hover : "transparent"
            border.width: field.visualFocus ? 1 : 0; border.color: bar.accent
        }
    }
    component Options: Popup {
        padding: 6; margins: 10; focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        background: Rectangle {
            radius: 11; color: bar.dark ? "#242426" : "#ffffff"
            border.color: bar.dark ? "#424245" : "#dce0e4"
        }
    }
    component Option: ItemDelegate {
        id: option
        required property string iconName
        property string detail: ""
        property bool chosen: false
        implicitHeight: detail ? 49 : 34
        horizontalPadding: 10; hoverEnabled: true
        Accessible.name: text
        Accessible.description: detail
        contentItem: RowLayout {
            spacing: 9
            MessageIcon {
                name: option.iconName; color: option.chosen ? bar.accent : bar.ink
                Layout.preferredWidth: 15; Layout.preferredHeight: 15
            }
            ColumnLayout {
                spacing: 2; Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true; text: option.text; textFormat: Text.PlainText
                    font.pixelSize: 13; color: bar.ink; elide: Text.ElideMiddle; maximumLineCount: 1
                }
                Label {
                    Layout.fillWidth: true; text: option.detail; visible: !!text; textFormat: Text.PlainText
                    font.pixelSize: 11; color: bar.muted; elide: Text.ElideMiddle; maximumLineCount: 1
                }
            }
            MessageIcon {
                visible: option.chosen; name: "check"; color: bar.accent
                Layout.preferredWidth: 14; Layout.preferredHeight: 14
            }
        }
        background: Rectangle {
            radius: 6; color: option.hovered || option.visualFocus ? bar.hover : "transparent"
            border.width: option.visualFocus ? 1 : 0; border.color: bar.accent
        }
    }
    Field {
        id: project
        objectName: "composerProject"
        Layout.maximumWidth: bar.width * (bar.branch ? 0.29 : 0.44)
        Layout.minimumWidth: 88
        iconName: "folder"; arrow: true
        text: bar.scoped ? bar.folderName : qsTr("Choose project")
        hint: bar.scoped ? bar.agent.workspace : qsTr("Choose a local project folder")
        active: projectMenu.visible
        enabled: !bar.busy
        onClicked: {
            if (projectMenu.visible) projectMenu.close()
            else bar.openProjectMenu()
        }
        Options {
            y: -height - 5
            id: projectMenu
            objectName: "composerProjectMenu"
            width: Math.min(360, bar.width)
            contentItem: Column {
                spacing: 2
                Option {
                    objectName: "browseProject"
                    width: parent.width
                    iconName: "folder-add"; text: qsTr("Open folder…")
                    onClicked: { projectMenu.close(); bar.chooseFolder() }
                }
                Option {
                    objectName: "leaveProject"
                    width: parent.width; visible: bar.scoped
                    iconName: "compose"; text: qsTr("New chat without a project")
                    onClicked: { projectMenu.close(); bar.leaveProject() }
                }
                Label {
                    visible: bar.projects.length > 0
                    width: parent.width; height: 27; leftPadding: 10; topPadding: 6
                    text: qsTr("Projects"); color: bar.muted; font.pixelSize: 12
                }
                ListView {
                    id: folders
                    objectName: "composerProjects"
                    width: parent.width
                    height: Math.min(245, count * 49)
                    clip: true; boundsBehavior: Flickable.StopAtBounds
                    model: projectMenu.visible ? bar.projects : []
                    ScrollBar.vertical: ScrollBar { }
                    delegate: Option {
                        required property var modelData
                        required property int index
                        objectName: "composerProjectOption_" + index
                        width: folders.width
                        iconName: "folder"; text: modelData.name; detail: modelData.path
                        chosen: detail === bar.agent.workspace
                        onClicked: {
                            const target = modelData.url
                            const same = chosen
                            projectMenu.close()
                            if (!same) bar.useProject(target)
                            else if (!bar.connected) bar.changeConnection()
                            else bar.selected()
                        }
                    }
                }
            }
        }
    }
    Field {
        id: connection
        objectName: "composerConnection"
        visible: bar.scoped
        Layout.maximumWidth: bar.width * 0.24
        iconName: "local"
        text: !bar.connected ? qsTr("Reconnect") : qsTr("Local")
        hint: bar.scopeText
        ink: !bar.connected ? bar.warning : bar.ink
        active: connectionMenu.visible
        enabled: !bar.busy
        onClicked: {
            if (!bar.connected) bar.changeConnection()
            else if (connectionMenu.visible) connectionMenu.close()
            else connectionMenu.open()
        }
        Options {
            y: -height - 5
            id: connectionMenu
            objectName: "composerConnectionMenu"
            width: Math.min(310, bar.width)
            contentItem: Column {
                spacing: 5
                Label {
                    width: parent.width; padding: 10
                    text: bar.scopeText + "\n" + bar.agent.workspace
                    textFormat: Text.PlainText; wrapMode: Text.WrapAnywhere
                    color: bar.ink; font.pixelSize: 12
                }
                Option {
                    objectName: "disconnectProject"
                    width: parent.width; iconName: "close"; text: qsTr("Disconnect")
                    onClicked: { connectionMenu.close(); bar.changeConnection() }
                }
            }
        }
    }
    Field {
        id: git
        objectName: "composerGitBranch"
        visible: !!bar.branch
        Layout.fillWidth: true
        Layout.minimumWidth: 52
        Layout.maximumWidth: Math.min(implicitWidth, bar.width * 0.27)
        iconName: copied.running ? "check" : "branch"
        text: bar.branch
        hint: copied.running ? qsTr("Copied") : qsTr("Git branch: %1").arg(bar.branch)
        active: branchMenu.visible
        onClicked: {
            copied.stop()
            if (branchMenu.visible) branchMenu.close()
            else branchMenu.open()
        }
        onTextChanged: { copied.stop(); branchMenu.close() }
        Timer { id: copied; interval: 1300 }
        GitBranchMenu {
            id: branchMenu
            agent: bar.agent
            dark: bar.dark
            clipboard: bar.clipboard
            onCopied: copied.restart()
            onDrafted: bar.selected()
        }
    }
    Field {
        id: permissionButton
        objectName: "composerPermissions"
        visible: bar.connected
        enabled: bar.agent.canSubmit && !bar.busy
        iconName: "shield"; arrow: true
        Layout.minimumWidth: implicitWidth
        readonly property bool automatic: bar.agent.permissionMode === "auto"
        text: automatic ? qsTr("Auto") : qsTr("Manual")
        ink: automatic ? bar.warning : bar.ink
        hint: qsTr("Permissions for this chat")
        active: permissions.visible
        onClicked: permissions.visible ? permissions.close() : bar.openPermissions()
        onEnabledChanged: if (!enabled && permissions) permissions.close()
        Options {
            id: permissions
            objectName: "permissionMenu"
            y: -height - 5
            x: Math.min(0, bar.width - permissionButton.x - width)
            width: Math.min(348, bar.width)
            contentItem: Column {
                spacing: 2
                Option {
                    objectName: "manualPermission"
                    width: parent.width; iconName: "shield"
                    text: qsTr("Manual")
                    detail: qsTr("Ask before each edit or local command")
                    chosen: bar.agent.permissionMode === "manual"
                    onClicked: { permissions.close(); bar.agent.setPermissionMode("manual") }
                }
                Option {
                    objectName: "autoPermission"
                    width: parent.width; iconName: "pencil"
                    text: qsTr("Auto")
                    detail: qsTr("Edit files and run local commands without asking")
                    chosen: permissionButton.automatic
                    onClicked: { permissions.close(); bar.agent.setPermissionMode("auto") }
                }
            }
        }
    }
    Item { Layout.fillWidth: true; Layout.minimumWidth: 4 }
    ChatModelSelector {
        id: modelSelector
        objectName: "chatModelSelector"
        Layout.maximumWidth: bar.width * (bar.branch ? 0.31 : 0.46)
        Layout.minimumWidth: 86
        settings: bar.settings
        modelName: bar.modelName
        darkTheme: bar.dark
        active: !!bar.settings && !bar.busy
        onConfigure: bar.configure()
        onSelected: bar.selected()
    }
    ContextIndicator {
        Layout.minimumWidth: 34
        agent: bar.agent
        dark: bar.dark
    }
}
