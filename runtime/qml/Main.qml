import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore

ApplicationWindow {
    id: window
    width: 1200
    height: 770
    Settings {
        id: layout
        category: "Desktop"
        property bool dark: true
        property bool collapsed: false
    }
    readonly property bool dark: layout.dark
    readonly property bool hasMessages: runtime.messages.length > 0
    readonly property string modelLabel: !settings ? "" : settings.restartRequired ? qsTr("Restart required")
        : settings.managed ? qsTr("Environment profile") : settings.model
    readonly property string stateLabel: ({"ready": qsTr("Ready"), "running": qsTr("Working…"),
        "completed": qsTr("Completed"), "submitting": qsTr("Sending…"), "failed": qsTr("Failed"),
        "cancelled": qsTr("Cancelled"), "interrupted": qsTr("Interrupted"), "waiting_for_approval": qsTr("Awaiting approval"),
        "recovering": qsTr("Recovering…"), "cancelling": qsTr("Stopping…"), "resuming": qsTr("Resuming…"),
        "denying": qsTr("Denying…")})[runtime.status] || runtime.status
    font.family: Qt.platform.os === "windows" ? "Microsoft YaHei UI" : Qt.application.font.family
    font.pixelSize: 13
    color: dark ? "#141414" : "#ffffff"
    palette.window: dark ? "#1b1b1b" : "#f8f9fa"
    palette.windowText: dark ? "#ededed" : "#202124"
    palette.text: palette.windowText
    palette.buttonText: palette.windowText
    palette.placeholderText: dark ? "#a6a6aa" : "#646a74"
    palette.base: dark ? "#272729" : "#ffffff"
    palette.button: dark ? "#303133" : "#e9ebef"
    palette.mid: dark ? "#38393c" : "#dfe3ec"
    palette.highlight: dark ? "#7399e6" : "#356bc7"
    palette.highlightedText: "white"
    function configure() {
        if (settings && !runtime.running) preferences.open()
    }
    component Sheet: Dialog {
        id: sheet
        modal: true
        anchors.centerIn: parent
        width: Math.min(window.width - 48, 490)
        padding: 22
        background: Rectangle {
            color: window.dark ? "#202022" : "#ffffff"
            border.color: window.dark ? "#424246" : "#dcdfe4"
            radius: 14
        }
        header: Label {
            text: sheet.title
            leftPadding: 22; topPadding: 20
            font.pixelSize: 19; font.weight: Font.DemiBold
        }
        Overlay.modal: Rectangle { color: "#70000000" }
    }
    minimumWidth: 760
    minimumHeight: 520
    visible: true
    title: qsTr("Wuwe Runtime")
    readonly property var settings: typeof desktopSettings === "undefined" ? null : desktopSettings
    readonly property bool configured: !settings || (!settings.issue && !settings.restartRequired)

    Sheet {
        id: preferences
        readonly property bool editable: window.settings && !window.settings.managed && !window.settings.restartRequired
        title: qsTr("Model settings")
        onOpened: {
            problem.text = ""
            provider.currentIndex = provider.indexOfValue(window.settings.provider || "Ollama")
            modelName.text = window.settings.model
            endpoint.text = window.settings.endpoint
        }
        ColumnLayout {
            width: parent.width
            spacing: 10
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                visible: !preferences.editable
                text: window.settings && window.settings.restartRequired ? qsTr("Settings saved. Restart to apply changes.")
                    : qsTr("Your launch environment controls this profile. Unset WUWE_RUNTIME_PROVIDER, WUWE_RUNTIME_MODEL and WUWE_RUNTIME_BASE_URL to edit it here.")
            }
            ColumnLayout {
                visible: preferences.editable
                Layout.fillWidth: true
                spacing: 10
                Label { text: qsTr("Provider") }
                ComboBox {
                    id: provider
                    indicator: Label {
                        x: provider.width - width - 15; anchors.verticalCenter: parent.verticalCenter
                        text: "⌄"; color: palette.placeholderText; bottomPadding: 5
                    }
                    objectName: "providerPicker"
                    Layout.fillWidth: true
                    model: window.settings ? window.settings.providers : []
                    onActivated: endpoint.clear()
                }
                Label { text: qsTr("Model") }
                TextField {
                    id: modelName
                    objectName: "modelName"
                    Layout.fillWidth: true
                    maximumLength: 256
                    placeholderText: qsTr("Exact model name")
                }
                Label { visible: endpoint.visible; text: qsTr("Base URL") }
                TextField {
                    id: endpoint
                    Layout.fillWidth: true
                    visible: provider.currentText === "Ollama" || provider.currentText === "OpenAICompatible"
                    placeholderText: provider.currentText === "Ollama" ? "http://localhost:11434" : "https://…"
                    maximumLength: 2048
                }
                Label {
                    readonly property string key: window.settings ? window.settings.keyVariable(provider.currentText) : ""
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: key ? qsTr("Set %1 outside the app. Never enter credentials in these fields.").arg(key)
                              : qsTr("No API key required. Use only a trusted endpoint.")
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("Changes take effect after restart. Chats from a different profile stay read-only. Use + to start a new chat.")
                }
                Label {
                    id: problem
                    color: window.dark ? "#fb9999" : "#b22a33"
                    visible: text.length > 0
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                }
            }
            RowLayout {
                Label { text: "Wuwe Runtime " + (window.settings ? window.settings.version : ""); Layout.fillWidth: true }
                AgentButton { text: preferences.editable ? qsTr("Cancel") : qsTr("Close"); onClicked: preferences.close() }
                AgentButton {
                    visible: preferences.editable
                    primary: true
                    objectName: "saveSettings"
                    text: qsTr("Save")
                    enabled: !runtime.running
                    onClicked: {
                        problem.text = window.settings.save(provider.currentText, modelName.text, endpoint.visible ? endpoint.text : "")
                        if (!problem.text) preferences.close()
                    }
                }
            }
        }
    }
    property string selectedExtensionPanel: ""
    property string selectedExtensionSource: ""

    FolderDialog {
        id: folderDialog
        title: qsTr("Choose a workspace folder")
        onAccepted: {
            permission.reconnecting = false
            execution.checked = false
            permission.open()
        }
    }
    Sheet {
        id: permission
        property bool reconnecting: false
        title: reconnecting ? qsTr("Reconnect workspace") : qsTr("Open in a new session")
        onAccepted: {
            if (reconnecting) runtime.reconnectWorkspace()
            else runtime.openWorkspace(folderDialog.selectedFolder, execution.checked)
        }
        ColumnLayout {
            width: parent.width
            Label {
                Layout.fillWidth: true
                text: permission.reconnecting ? runtime.workspace : folderDialog.selectedFolder.toString()
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                font.bold: true
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Allow the model to browse, read and search this folder, including hidden files. Choose a trusted folder without secrets. Each edit requires confirmation.")
            }
            CheckBox {
                id: execution
                enabled: !permission.reconnecting
                text: qsTr("Enable local commands and Python")
            }
            Label {
                visible: execution.checked
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Not sandboxed. Approved programs can access files outside the workspace and the network with your account permissions. Output is sent to the model.")
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                AgentButton { text: qsTr("Cancel"); onClicked: permission.reject() }
                AgentButton { text: qsTr("Open"); primary: true; onClicked: permission.accept() }
            }
        }
    }

    Sheet {
        id: confirmDelete
        property string chatId
        title: qsTr("Delete chat?")
        ColumnLayout {
            width: parent.width
            spacing: 18
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: qsTr("This removes the conversation from history. Run records are stored separately.")
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                AgentButton { text: qsTr("Cancel"); onClicked: confirmDelete.reject() }
                AgentButton { text: qsTr("Delete"); filled: true; onClicked: confirmDelete.accept() }
            }
        }
        onAccepted: runtime.removeSession(chatId)
    }

    function newChat() {
        if (!runtime.running && (hasMessages || runtime.workspace)) runtime.createSession()
        prompt.forceActiveFocus()
    }
    HistoryPane {
        id: history
        anchors { top: parent.top; bottom: parent.bottom; left: parent.left }
        width: collapsed ? 56 : Math.max(200, Math.min(248, window.width * 0.19))
        collapsed: layout.collapsed
        onCollapsedChanged: layout.collapsed = collapsed
        dark: window.dark
        agent: runtime
        onNewChat: window.newChat()
        onConfigure: window.configure()
        onDeleteChat: id => { confirmDelete.chatId = id; confirmDelete.open() }
    }
    ColumnLayout {
        anchors { top: parent.top; bottom: parent.bottom; left: history.right; right: parent.right }
        anchors.margins: 24
        spacing: 16
        Label {
            Layout.fillWidth: true
            visible: !window.configured
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: !window.settings ? "" : window.settings.restartRequired ? qsTr("Settings saved. Restart Wuwe Runtime to use the new profile.") : window.settings.issue
        }

        RowLayout {
            Layout.fillWidth: true
            Label {
                text: qsTr("Extensions")
                font.bold: true
                visible: extensionPanels.length > 0
            }
            Repeater {
                model: extensionPanels
                delegate: Button {
                    text: modelData.title
                    visible: modelData.qmlUri.length > 0
                    onClicked: {
                        window.selectedExtensionPanel = modelData.title
                        window.selectedExtensionSource = modelData.qmlUri
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Label {
                visible: window.selectedExtensionPanel.length > 0
                text: window.selectedExtensionPanel
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                opacity: 0.7
            }
            Button {
                objectName: "openWorkspace"
                text: qsTr("Open folder…")
                enabled: !runtime.running && window.configured
                onClicked: folderDialog.open()
            }
            Label {
                Layout.fillWidth: true
                text: runtime.workspace || qsTr("Chat only · no folder access")
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
            }
            Label {
                visible: runtime.workspace.length > 0 && runtime.workspaceConnected
                text: runtime.executionEnabled ? qsTr("Files + commands") : qsTr("Files only")
            }
            Button {
                visible: runtime.workspace.length > 0
                enabled: !runtime.running && window.configured
                text: runtime.workspaceConnected ? qsTr("Disconnect") : qsTr("Reconnect…")
                onClicked: {
                    if (runtime.workspaceConnected) runtime.disconnectWorkspace()
                    else {
                        permission.reconnecting = true
                        execution.checked = runtime.executionEnabled
                        permission.open()
                    }
                }
            }
        }

        Frame {
            visible: window.selectedExtensionSource.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(window.height * 0.28, 220)
            Loader {
                anchors.fill: parent
                source: window.selectedExtensionSource
                onStatusChanged: if (status === Loader.Error) window.selectedExtensionPanel = qsTr("Unable to load extension panel")
            }
        }

        ScrollView {
            Layout.fillHeight: true
            clip: true

            ListView {
                id: transcript
                model: runtime.messages
                onModelChanged: Qt.callLater(function() { transcript.positionViewAtEnd() })
                spacing: 12
                delegate: Frame {
                    required property var modelData
                    width: ListView.view.width
                    padding: 14
                    background: Rectangle {
                        radius: 8
                        color: modelData.role === "user" ? "#e8f0fe" : "#f3f4f6"
                    }
                    Column {
                        width: parent.width
                        spacing: 4
                        Label {
                            color: "#202932"
                            textFormat: Text.PlainText
                            text: modelData.role
                            font.bold: true
                            opacity: 0.65
                        }
                        Label {
                            width: parent.width
                            color: "#202932"
                            textFormat: Text.PlainText
                            text: modelData.content
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }
        }

        Frame {
            visible: runtime.approvalText.length > 0
            Layout.fillWidth: true
            RowLayout {
                anchors.fill: parent
                ScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(window.height * 0.28, review.implicitHeight + 12)
                    clip: true
                    TextArea {
                        id: review
                        readOnly: true
                        text: runtime.approvalText
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.Wrap
                        onTextChanged: cursorPosition = 0
                    }
                }
                Button {
                    objectName: "denyTool"
                    text: qsTr("Deny")
                    visible: !runtime.approved
                    onClicked: runtime.decide(false)
                }
                Button {
                    objectName: "approveTool"
                    text: runtime.approved ? qsTr("Resume") : qsTr("Approve once")
                    onClicked: runtime.decide(true)
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            TextArea {
                id: prompt
                Layout.fillWidth: true
                Layout.minimumHeight: 72
                placeholderText: qsTr("Ask the Agent to do something…")
                text: runtime.draftPrompt
                onTextChanged: if (text !== runtime.draftPrompt) runtime.draftPrompt = text
                enabled: !runtime.running
                wrapMode: TextArea.Wrap
            }
            ColumnLayout {
                Button {
                    text: qsTr("Send")
                    enabled: prompt.text.trim().length > 0 && runtime.canSubmit && window.configured
                    onClicked: runtime.submit()
                }
                Button {
                    text: qsTr("Cancel")
                    visible: runtime.running
                    onClicked: runtime.cancel()
                }
            }
        }
    }
    footer: Rectangle {
        height: 29
        color: window.palette.window
        Rectangle { width: parent.width; height: 1; color: window.dark ? "#303032" : "#e5e5e8" }
        RowLayout {
            anchors { fill: parent; leftMargin: 12; rightMargin: 14 }
            Label {
                Layout.fillWidth: true; elide: Text.ElideRight; font.pixelSize: 12
                textFormat: Text.PlainText; color: palette.placeholderText
                text: window.configured ? window.stateLabel : window.settings.restartRequired ? qsTr("Settings saved. Restart to apply changes.") : window.settings.issue
            }
            Label {
                font.pixelSize: 12; color: palette.placeholderText
                text: "Wuwe Runtime" + (window.settings ? "  v" + window.settings.version : "")
            }
        }
    }
}
