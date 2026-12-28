pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog
    objectName: "workspacePermission"
    required property bool dark
    property url folder
    property string displayPath: ""
    property bool fromComposer: false
    property bool reconnecting: false
    property bool currentChat: false
    readonly property bool commandsEnabled: execution.checked
    readonly property string folderName: displayPath.split(Qt.platform.os === "windows" ? "\\" : "/").pop() || displayPath
    readonly property color ink: dark ? "#f1f1f2" : "#202124"
    readonly property color secondary: dark ? "#b6b6bc" : "#565d68"
    readonly property color surface: dark ? "#2c2c2f" : "#f2f4f7"
    readonly property color line: dark ? "#39393d" : "#e2e5ea"
    readonly property color accent: dark ? "#91b4f3" : "#356bc7"

    function showProject(url, path, composer, inPlace) {
        folder = url
        displayPath = path
        fromComposer = composer
        currentChat = inPlace
        reconnecting = false
        execution.checked = false
        open()
    }
    function showReconnect(path, commands) {
        folder = ""
        displayPath = path
        fromComposer = false
        currentChat = false
        reconnecting = true
        execution.checked = commands
        open()
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(484, parent ? parent.width - 40 : 484)
    padding: 24; topPadding: 20; bottomPadding: 20
    modal: true; focus: true
    closePolicy: Popup.CloseOnEscape
    title: reconnecting ? qsTr("Reconnect to project")
         : currentChat ? qsTr("Use project in this chat") : qsTr("Open project in a new chat")
    header: null
    footer: null
    Overlay.modal: Rectangle { color: dialog.dark ? "#88000000" : "#550f1623" }
    background: Rectangle {
        radius: 16
        color: dialog.dark ? "#212123" : "#ffffff"
        border.color: dialog.dark ? "#434347" : "#d6dae0"
    }
    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Label {
                Layout.fillWidth: true
                text: dialog.title
                color: dialog.ink; font.pixelSize: 18; font.weight: Font.DemiBold
                wrapMode: Text.Wrap
            }
            AbstractButton {
                id: dismiss
                objectName: "dismissWorkspace"
                implicitWidth: 28; implicitHeight: 28; padding: 8
                hoverEnabled: true; Accessible.name: qsTr("Close")
                onClicked: dialog.reject()
                contentItem: MessageIcon { name: "close"; color: dismiss.hovered ? dialog.ink : dialog.secondary }
                background: Rectangle {
                    color: dismiss.hovered ? dialog.surface : "transparent"
                    radius: 6; border.width: dismiss.visualFocus ? 1 : 0; border.color: dialog.accent
                }
            }
        }
        Rectangle {
            Layout.fillWidth: true; Layout.topMargin: 16
            implicitHeight: project.implicitHeight + 24
            radius: 9; color: dialog.surface
            RowLayout {
                id: project
                anchors { left: parent.left; right: parent.right; margins: 14; verticalCenter: parent.verticalCenter }
                spacing: 12
                MessageIcon {
                    name: "folder"; color: dialog.accent
                    Layout.preferredWidth: 22; Layout.preferredHeight: 22
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 3
                    Label {
                        objectName: "workspaceFolderName"
                        Layout.fillWidth: true; Layout.minimumWidth: 0
                        text: dialog.folderName; textFormat: Text.PlainText
                        color: dialog.ink; font.pixelSize: 14; font.weight: Font.DemiBold
                        elide: Text.ElideMiddle; maximumLineCount: 1
                    }
                    Label {
                        id: pathLabel
                        objectName: "workspaceFolderPath"
                        Layout.fillWidth: true; Layout.minimumWidth: 0
                        text: dialog.displayPath; textFormat: Text.PlainText
                        color: dialog.secondary; font.pixelSize: 12
                        elide: Text.ElideMiddle; maximumLineCount: 1
                        HoverHandler { id: pathHover }
                        ToolTip {
                            visible: pathHover.hovered && pathLabel.truncated
                            delay: 300; width: dialog.width - 40
                            contentItem: Label {
                                text: dialog.displayPath; textFormat: Text.PlainText; wrapMode: Text.WrapAnywhere
                                color: dialog.ink
                            }
                            background: Rectangle { color: dialog.surface; border.color: dialog.line; radius: 6 }
                        }
                    }
                }
            }
        }
        Label {
            Layout.fillWidth: true; Layout.topMargin: 14
            text: qsTr("The model can list, read and search files, including hidden files.")
            color: dialog.secondary; font.pixelSize: 13; lineHeight: 1.25
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true; Layout.topMargin: 4
            text: qsTr("Each edit requires your approval. Only open trusted folders without sensitive information.")
            color: dialog.secondary; font.pixelSize: 13; lineHeight: 1.25
            wrapMode: Text.Wrap
        }
        Rectangle {
            Layout.fillWidth: true; Layout.topMargin: 16
            implicitHeight: 1; color: dialog.line
        }
        Switch {
            id: execution
            objectName: "workspaceExecution"
            Layout.fillWidth: true; Layout.topMargin: 8
            implicitHeight: Math.max(38, contentItem.implicitHeight + 12)
            padding: 0; rightPadding: 52
            enabled: !dialog.reconnecting
            hoverEnabled: true
            text: qsTr("Allow local commands and Python")
            Accessible.name: text
            Accessible.description: dialog.reconnecting ? qsTr("Uses the permissions saved for this chat.") : ""
            contentItem: Label {
                text: execution.text; color: dialog.ink
                font.pixelSize: 13; font.weight: Font.Medium
                verticalAlignment: Text.AlignVCenter; wrapMode: Text.Wrap
            }
            indicator: Rectangle {
                x: execution.width - width - 2
                y: Math.round((execution.height - height) / 2)
                width: 34; height: 20; radius: 10
                opacity: execution.enabled ? 1 : 0.65
                color: execution.checked ? "#386bc2" : execution.hovered
                    ? (dialog.dark ? "#65656c" : "#a7aeb9") : (dialog.dark ? "#515158" : "#bcc2cc")
                Rectangle {
                    x: 3 + execution.visualPosition * 14; y: 3
                    width: 14; height: 14; radius: 7; color: "white"
                }
                Rectangle {
                    anchors.fill: parent; anchors.margins: -3
                    visible: execution.visualFocus
                    color: "transparent"; border.color: dialog.accent; radius: 13
                }
            }
            background: null
        }
        Label {
            Layout.fillWidth: true
            visible: dialog.reconnecting
            text: execution.Accessible.description
            color: dialog.secondary; font.pixelSize: 12; wrapMode: Text.Wrap
        }
        Label {
            objectName: "workspaceCommandWarning"
            Layout.fillWidth: true; Layout.topMargin: 4
            visible: execution.checked
            text: qsTr("Commands require approval and run without a sandbox. They can access other folders and the network with your account permissions. Output is sent to the model.")
            color: dialog.dark ? "#efbc79" : "#8c500a"
            font.pixelSize: 12; lineHeight: 1.35; wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true; Layout.topMargin: 18
            spacing: 10
            Item { Layout.fillWidth: true }
            AgentButton {
                objectName: "cancelWorkspace"
                Layout.minimumWidth: 76
                text: qsTr("Cancel"); filled: true
                onClicked: dialog.reject()
            }
            AgentButton {
                objectName: "confirmWorkspace"
                Layout.minimumWidth: 96
                text: dialog.reconnecting ? qsTr("Reconnect") : dialog.currentChat ? qsTr("Use project") : qsTr("Open project")
                primary: true
                onClicked: dialog.accept()
            }
        }
    }
}
