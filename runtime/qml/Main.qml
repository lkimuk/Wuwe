import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore

ApplicationWindow {
    id: window
    readonly property bool customFrame: Qt.platform.os === "windows"
    flags: customFrame ? Qt.Window | Qt.FramelessWindowHint | Qt.WindowSystemMenuHint
                         | Qt.WindowMinimizeButtonHint | Qt.WindowMaximizeButtonHint | Qt.WindowCloseButtonHint : Qt.Window
    header: WindowTitleBar {
        objectName: "windowTitleBar"
        shell: window
        agent: runtime
    }
    width: 1200
    height: 770
    Settings {
        id: layout
        location: typeof desktopLayoutUrl !== "undefined" ? desktopLayoutUrl : ""
        category: "Desktop"
        property string theme: "dark"
        property string language: "system"
        property bool collapsed: false
    }
    property alias themeMode: layout.theme
    property alias languageMode: layout.language
    readonly property bool dark: themeMode === "system" ? Qt.styleHints.colorScheme === Qt.ColorScheme.Dark : themeMode === "dark"
    Component.onCompleted: applyLanguage()
    function applyLanguage() {
        Qt.uiLanguage = languageMode === "system" ? Qt.locale().name : languageMode
    }
    onLanguageModeChanged: applyLanguage()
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
    readonly property color foreground: dark ? "#ededed" : "#202124"
    palette.windowText: foreground
    palette.text: foreground
    palette.buttonText: foreground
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
        composer.focusPrompt()
    }
    readonly property bool commandsEnabled: !preferences.visible && !permission.visible && !confirmDelete.visible
        && !guide.visible && !about.visible && !folderDialog.visible
    Shortcut { sequence: "Ctrl+B"; enabled: window.commandsEnabled; onActivated: history.collapsed = !history.collapsed }
    Shortcut { sequence: "Ctrl+K"; enabled: window.commandsEnabled; onActivated: history.searchChats() }
    Shortcut { sequence: "Ctrl+I"; enabled: window.commandsEnabled && !runtime.running; onActivated: composer.focusPrompt() }
    function toggleTheme() { themeMode = dark ? "light" : "dark" }
    function showGuide() { guide.open() }
    function showAbout() { about.open() }
    function chooseFolder() {
        if (configured) folderDialog.open()
        else configure()
    }
    function changeConnection() {
        if (runtime.workspaceConnected) runtime.disconnectWorkspace()
        else if (!configured) configure()
        else {
            permission.reconnecting = true
            execution.checked = runtime.executionEnabled
            permission.open()
        }
    }
    Sheet {
        id: guide
        objectName: "gettingStarted"
        title: qsTr("Getting started")
        ColumnLayout {
            width: parent.width; spacing: 14
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: qsTr("Choose a provider and model in File → Preferences → Settings, then restart. Set any required API key outside the app.")
            }
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: qsTr("Press Enter to send or Shift+Enter for a new line. Ctrl+N starts a chat and Ctrl+K searches history.")
            }
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: qsTr("Use + to open a trusted folder. Commands are not sandboxed. Review each request before approving it.")
            }
            AgentButton { Layout.alignment: Qt.AlignRight; text: qsTr("Close"); filled: true; onClicked: guide.close() }
        }
    }
    Sheet {
        id: about
        objectName: "aboutRuntime"
        title: qsTr("About Wuwe Runtime")
        ColumnLayout {
            width: parent.width; spacing: 14
            Label { text: "Wuwe Runtime  " + Qt.application.version; font.pixelSize: 16 }
            Label { text: qsTr("Desktop agent built on the Wuwe framework.") }
            Label { text: "Apache License 2.0"; color: palette.placeholderText }
            AgentButton { Layout.alignment: Qt.AlignRight; text: qsTr("Close"); filled: true; onClicked: about.close() }
        }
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
    Item {
        id: main
        anchors { top: parent.top; bottom: parent.bottom; left: history.right; right: parent.right }
        readonly property int gutter: width < 720 ? (window.hasMessages ? 36 : 18) : (width < 1080 ? 72 : 132)
        readonly property int columnWidth: Math.min(930, width - gutter * 2)
        ColumnLayout {
            id: extras
            anchors { top: parent.top; horizontalCenter: parent.horizontalCenter; topMargin: 12 }
            width: main.columnWidth
            spacing: 8
            RowLayout {
                visible: !!runtime.workspace
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true; text: runtime.workspace; textFormat: Text.PlainText
                    elide: Text.ElideMiddle; color: palette.placeholderText
                }
                Label { text: !runtime.workspaceConnected ? qsTr("Disconnected") : runtime.executionEnabled ? qsTr("Files + commands") : qsTr("Files only") }
            }
            RowLayout {
                visible: typeof extensionPanels !== "undefined" && extensionPanels.length > 0
                Repeater {
                    model: typeof extensionPanels !== "undefined" ? extensionPanels : []
                    delegate: AgentButton {
                        required property var modelData
                        text: modelData.title
                        visible: !!modelData.qmlUri
                        onClicked: window.selectedExtensionSource = window.selectedExtensionSource === modelData.qmlUri ? "" : modelData.qmlUri
                    }
                }
            }
            Loader {
                visible: !!window.selectedExtensionSource
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(window.height * 0.2, 180)
                source: window.selectedExtensionSource
                onStatusChanged: window.selectedExtensionPanel = status === Loader.Error ? qsTr("Unable to load extension panel") : ""
            }
            Label { text: window.selectedExtensionPanel; visible: !!text }
        }
        Transcript {
            id: transcript
            anchors { top: extras.bottom; bottom: reviewBox.top; horizontalCenter: parent.horizontalCenter; topMargin: 16; bottomMargin: 16 }
            width: main.columnWidth
            dark: window.dark
            model: runtime.messages
            visible: window.hasMessages
        }
        Label {
            visible: !window.hasMessages && !reviewBox.visible
            anchors { horizontalCenter: parent.horizontalCenter; bottom: composer.top; bottomMargin: 18 }
            text: qsTr("What would you like to ask?")
            font.pixelSize: main.width < 560 ? 28 : 34
            font.weight: Font.Bold
        }
        Rectangle {
            id: reviewBox
            anchors { horizontalCenter: parent.horizontalCenter; bottom: composer.top; bottomMargin: visible ? 12 : 0 }
            visible: runtime.approvalText.length > 0
            height: visible ? Math.min(window.height * 0.26, review.implicitHeight + 85) : 0
            width: main.columnWidth
            color: palette.base; radius: 12
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 12
                ScrollView {
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                    contentWidth: availableWidth
                    TextArea {
                        id: review
                        readOnly: true; text: runtime.approvalText
                        textFormat: TextEdit.PlainText; wrapMode: TextEdit.Wrap
                        onTextChanged: cursorPosition = 0
                        background: null
                    }
                }
                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    AgentButton {
                        objectName: "denyTool"; text: qsTr("Deny"); visible: !runtime.approved
                        onClicked: runtime.decide(false)
                    }
                    AgentButton {
                        objectName: "approveTool"; primary: true
                        text: runtime.approved ? qsTr("Resume") : qsTr("Approve once")
                        onClicked: runtime.decide(true)
                    }
                }
            }
        }
        Composer {
            id: composer
            objectName: "agentComposer"
            width: main.columnWidth
            height: window.hasMessages ? 124 : 130
            anchors.horizontalCenter: parent.horizontalCenter
            y: window.hasMessages || reviewBox.visible ? main.height - height - 34 : main.height / 2 + 17
            agent: runtime
            configured: window.configured
            modelName: window.modelLabel
            dark: window.dark
            onConfigure: window.configure()
            onOpenFolder: window.chooseFolder()
            onReconnect: window.changeConnection()
            Component.onCompleted: focusPrompt()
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
