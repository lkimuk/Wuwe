import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: window
    width: 1100
    height: 720
    minimumWidth: 760
    minimumHeight: 520
    visible: true
    title: qsTr("Wuwe Runtime")
    readonly property var settings: typeof desktopSettings === "undefined" ? null : desktopSettings
    readonly property bool configured: !settings || (!settings.issue && !settings.restartRequired)

    Dialog {
        id: preferences
        modal: true
        anchors.centerIn: parent
        width: Math.min(window.width - 48, 520)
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
            Label { text: qsTr("Provider") }
            ComboBox {
                id: provider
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
                visible: text.length > 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
            RowLayout {
                Label { text: "Wuwe Runtime " + (window.settings ? window.settings.version : ""); Layout.fillWidth: true }
                Button { text: qsTr("Cancel"); onClicked: preferences.close() }
                Button {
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
    Dialog {
        id: permission
        property bool reconnecting: false
        modal: true
        anchors.centerIn: parent
        width: Math.min(window.width - 48, 540)
        title: reconnecting ? qsTr("Reconnect workspace") : qsTr("Open in a new session")
        standardButtons: Dialog.Ok | Dialog.Cancel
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
        }
    }

    header: ToolBar {
        RowLayout {
            ToolButton {
                text: qsTr("+")
                enabled: !runtime.running
                onClicked: runtime.createSession()
            }
            ComboBox {
                id: sessionPicker
                model: runtime.sessions
                textRole: "title"
                valueRole: "id"
                currentIndex: {
                    for (let i = 0; i < model.length; ++i)
                        if (model[i].id === runtime.activeSessionId) return i
                    return -1
                }
                onActivated: runtime.selectSession(currentValue)
                enabled: !runtime.running
                Layout.preferredWidth: 220
            }
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            Label {
                text: qsTr("Wuwe Runtime")
                font.bold: true
                Layout.fillWidth: true
            }
            Label {
                text: runtime.status
                textFormat: Text.PlainText
                Layout.maximumWidth: window.width * 0.25
                elide: Text.ElideRight
                opacity: 0.7
            }
            ToolButton {
                objectName: "providerSettings"
                visible: !!window.settings
                enabled: !runtime.running && window.settings && !window.settings.managed && !window.settings.restartRequired
                text: window.settings && window.settings.managed ? qsTr("Environment profile") : qsTr("Settings")
                onClicked: preferences.open()
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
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
}
