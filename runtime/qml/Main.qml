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
    width: 1200
    height: 770
    Settings {
        id: layout
        location: typeof desktopLayoutUrl !== "undefined" ? desktopLayoutUrl : ""
        category: "Desktop"
        property string theme: "dark"
        property string language: "system"
        property bool collapsed: false
        property string sidebarState: ""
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
    readonly property string modelLabel: !settings ? ""
        : settings.managed ? qsTr("Environment profile") : settings.model
    readonly property string stateLabel: ({"ready": qsTr("Ready"), "running": qsTr("Working…"),
        "completed": qsTr("Completed"), "submitting": qsTr("Sending…"), "failed": qsTr("Failed"),
        "cancelled": qsTr("Cancelled"), "interrupted": qsTr("Interrupted"), "waiting_for_approval": qsTr("Awaiting approval"),
        "compacting": qsTr("Compacting context…"), "waiting_for_input": qsTr("Waiting for your reply"),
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
    title: qsTr("Wuwe Desktop")
    readonly property var settings: typeof desktopSettings === "undefined" ? null : desktopSettings
    readonly property bool configured: !settings || !settings.issue

    readonly property var skills: typeof desktopSkills === "undefined" ? null : desktopSkills
    function manageSkills() {
        if (skills && !runtime.running) skillWindow.open()
    }
    SkillsWindow {
        id: skillWindow
        objectName: "skillsWindow"
        owner: preferences.visible ? preferences : window
        manager: window.skills
        onUseCommand: command => {
            if (preferences.visible) preferences.close()
            composer.pick(command)
        }
        onCreatedFromChat: runtime.draftPrompt = ""
    }
    Connections {
        target: window.skills
        function onCreateRequested(description) { skillWindow.create(description, true) }
    }
    SettingsWindow {
        id: preferences
        objectName: "preferencesDialog"
        owner: window
    }
    property string selectedExtensionPanel: ""
    property string selectedExtensionSource: ""

    FolderDialog {
        id: folderDialog
        title: qsTr("Choose a workspace folder")
        property bool fromComposer: false
        onAccepted: window.confirmProject(selectedFolder, fromComposer)
    }
    function confirmProject(folder, fromComposer = false) {
        if (!configured) { configure(); return }
        permission.showProject(folder, runtime.workspaceDisplayPath(folder), fromComposer,
                               fromComposer && !hasMessages && !runtime.workspace)
    }
    WorkspacePermissionDialog {
        id: permission
        dark: window.dark
        onAccepted: {
            if (permission.reconnecting) {
                if (permission.chatId !== runtime.activeSessionId) return
                runtime.reconnectWorkspace(permission.mode === "auto")
            } else if (runtime.openWorkspace(permission.folder, permission.fromComposer)) composer.focusPrompt()
        }
    }

    TerminalCommandDialog {
        id: terminalDialog
        agent: runtime
        launcher: typeof terminalLauncher === "undefined" ? null : terminalLauncher
        dark: window.dark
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
    readonly property bool commandsEnabled: !skillWindow.visible && !preferences.visible && !permission.visible && !confirmDelete.visible && !rating.visible
        && !guide.visible && !about.visible && !folderDialog.visible && !terminalDialog.visible
    Shortcut { sequence: "Ctrl+B"; enabled: window.commandsEnabled; onActivated: layout.collapsed = !layout.collapsed }
    Shortcut { sequence: "Ctrl+K"; enabled: window.commandsEnabled; onActivated: history.searchChats() }
    Shortcut { sequence: "Ctrl+I"; enabled: window.commandsEnabled && !runtime.running; onActivated: composer.focusPrompt() }
    function toggleTheme() { themeMode = dark ? "light" : "dark" }
    function showGuide() { guide.open() }
    function showAbout() { about.open() }
    function chooseFolder(fromComposer = false) {
        if (!configured) { configure(); return }
        folderDialog.fromComposer = fromComposer
        folderDialog.open()
    }
    onActiveChanged: if (active && runtime.workspace && runtime.workspaceConnected) runtime.refreshGitBranch()
    function changeConnection() {
        if (runtime.workspaceConnected) runtime.disconnectWorkspace()
        else if (!configured) configure()
        else permission.showReconnect(runtime.activeSessionId, runtime.workspaceDisplayPath(""),
                                      runtime.permissionMode, runtime.legacyWorkspace)
    }
    Sheet {
        id: guide
        objectName: "gettingStarted"
        title: qsTr("Getting started")
        ColumnLayout {
            width: parent.width; spacing: 14
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: qsTr("Choose a provider and model in Menu → File → Preferences → Settings. Save to start chatting.")
            }
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: qsTr("Press Enter to send or Shift+Enter for a new line. Ctrl+N starts a chat and Ctrl+K searches history.")
            }
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: qsTr("Choose a trusted project folder below the prompt. Manual asks before edits and commands. Auto runs both without asking. Commands are not sandboxed.")
            }
            AgentButton { Layout.alignment: Qt.AlignRight; text: qsTr("Close"); filled: true; onClicked: guide.close() }
        }
    }
    Sheet {
        id: about
        objectName: "aboutRuntime"
        title: qsTr("About Wuwe Desktop")
        ColumnLayout {
            width: parent.width; spacing: 14
            Label { text: window.title + "  " + Qt.application.version; font.pixelSize: 16 }
            Label { text: qsTr("Desktop agent built on the Wuwe framework.") }
            Label { text: "Apache License 2.0"; color: palette.placeholderText }
            AgentButton { Layout.alignment: Qt.AlignRight; text: qsTr("Close"); filled: true; onClicked: about.close() }
        }
    }
    WindowTitleBar {
        id: titleBar
        objectName: "windowTitleBar"
        anchors { top: parent.top; left: history.right; right: parent.right }
        shell: window
    }
    HistoryPane {
        id: history
        objectName: "historyPane"
        shell: window
        onToggleSidebar: layout.collapsed = !layout.collapsed
        anchors { top: parent.top; bottom: parent.bottom; left: parent.left }
        initialState: layout.sidebarState
        onSaveState: state => layout.sidebarState = state
        collapsed: layout.collapsed
        dark: window.dark
        agent: runtime
        onNewChat: window.newChat()
        onOpenProject: window.chooseFolder()
        onNewProjectChat: folder => {
            if (!window.configured) window.configure()
            else if (!runtime.trustedProject(folder)) window.confirmProject(folder)
            else if (runtime.createProjectChat(folder)) composer.focusPrompt()
        }
        onConfigure: window.configure()
        onDeleteChat: id => { confirmDelete.chatId = id; confirmDelete.open() }
    }
    Item {
        id: main
        anchors { top: titleBar.bottom; bottom: parent.bottom; left: history.right; right: parent.right }
        readonly property int gutter: width < 720 ? (window.hasMessages ? 36 : 18) : (width < 1080 ? 72 : 132)
        readonly property int columnWidth: Math.min(930, width - gutter * 2)
        ColumnLayout {
            id: extras
            anchors { top: parent.top; horizontalCenter: parent.horizontalCenter; topMargin: 12 }
            width: main.columnWidth
            spacing: 8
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
        Sheet {
            id: rating
            objectName: "answerFeedback"
            title: qsTr("Rate this answer")
            property int row: -1
            property string runId: ""
            closePolicy: runtime.savingFeedback ? Popup.NoAutoClose : Popup.CloseOnEscape
            property string latest: ""
            function edit(index, id, kind, comment) {
                row = index
                runId = id
                latest = ""
                editor.kind = kind
                editor.comment = comment
                open()
            }
            Connections {
                target: runtime
                function onFeedbackReady(index, runId, kind, comment) { rating.edit(index, runId, kind, comment) }
                function onFeedbackConflict(kind, comment) {
                    const label = editor.labels[editor.kinds.indexOf(kind)] || qsTr("No rating")
                    rating.latest = comment ? label + ": " + comment : label
                }
                function onFeedbackSaved() { rating.close() }
                function onActiveSessionChanged() { rating.close() }
            }
            contentItem: ColumnLayout {
                spacing: 12
                FeedbackEditor { id: editor; Layout.fillWidth: true; enabled: !runtime.savingFeedback }
                ScrollView {
                    Layout.fillWidth: true; Layout.preferredHeight: Math.min(90, latestText.implicitHeight + 4)
                    visible: !!rating.latest
                    clip: true; contentWidth: availableWidth
                    Label {
                        id: latestText
                        width: parent.width; wrapMode: Text.Wrap; textFormat: Text.PlainText
                        text: qsTr("Feedback changed. Your draft is above. Latest saved feedback: %1").arg(rating.latest)
                    }
                }
                Label {
                    Layout.fillWidth: true; wrapMode: Text.Wrap; color: palette.placeholderText
                    textFormat: Text.PlainText
                    text: runtime.operationError || qsTr("Saved locally. Only send a correction if you want a new answer.")
                }
                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    AgentButton { text: qsTr("Cancel"); enabled: !runtime.savingFeedback; onClicked: rating.close() }
                    AgentButton {
                        objectName: "saveFeedback"
                        text: rating.latest ? qsTr("Replace saved feedback") : qsTr("Save feedback"); primary: true
                        enabled: editor.valid && !runtime.savingFeedback && runtime.canSubmit
                        onClicked: runtime.rate(rating.row, rating.runId, editor.kind, editor.comment)
                    }
                }
            }
        }
        Transcript {
            onRateAnswer: entry => runtime.loadFeedback(entry.row, entry.runId)
            id: transcript
            terminalAvailable: terminalDialog.launcher !== null && runtime.workspaceConnected
                               && !runtime.legacyWorkspace && !runtime.running
            onRunCommand: (row, block) => terminalDialog.review(row, block)
            anchors { top: extras.bottom; bottom: inputPanel.visible ? inputPanel.top : reviewBox.top; horizontalCenter: parent.horizontalCenter; topMargin: 16; bottomMargin: 16 }
            width: main.width
            columnWidth: main.columnWidth
            darkTheme: window.dark
            agent: runtime
            visible: window.hasMessages
        }
        AgentConversationOutline {
            objectName: "agentConversationOutline"
            anchors { left: parent.left; top: transcript.top; bottom: transcript.bottom }
            width: 30
            theme: transcript
            entries: transcript.turnOutline
            currentRow: transcript.outlineRow
            onJumpRequested: row => transcript.jumpToTurn(row)
        }
        Label {
            visible: !window.hasMessages && !reviewBox.visible && !composer.menuVisible
            anchors { horizontalCenter: parent.horizontalCenter; bottom: composer.top; bottomMargin: 18 }
            text: qsTr("What would you like to ask?")
            font.pixelSize: main.width < 560 ? 28 : 34
            font.weight: Font.Bold
        }
        Rectangle {
            id: reviewBox
            objectName: "toolReview"
            anchors { horizontalCenter: parent.horizontalCenter; bottom: composer.top; bottomMargin: visible ? 12 : 0 }
            visible: runtime.approvalText.length > 0
            height: visible ? Math.min(window.height * 0.26, review.implicitHeight + 85) : 0
            width: main.columnWidth
            color: palette.base; radius: 12
            border.color: palette.highlight
            border.width: activeFocus || review.activeFocus ? 1 : 0
            activeFocusOnTab: true
            MouseArea {
                anchors.fill: parent
                onPressed: reviewBox.forceActiveFocus(Qt.MouseFocusReason)
            }

            // Never register approval as a window shortcut. Only the focused card
            // and its controls can decide; plain Enter must not activate a button.
            function handleDecisionKey(event) {
                const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                const escape = event.key === Qt.Key_Escape && event.modifiers === Qt.NoModifier
                if (!enter && !escape) return
                event.accepted = true
                if (event.isAutoRepeat || !visible || !enabled || !window.commandsEnabled) return
                if (escape) {
                    if (!runtime.approved) runtime.decide(false)
                } else if ((event.modifiers & ~Qt.KeypadModifier) === Qt.ControlModifier) {
                    runtime.decide(true)
                }
            }
            Keys.onPressed: event => handleDecisionKey(event)

            component ReviewButton: AgentButton {
                id: action
                required property string keyHint
                Accessible.description: keyHint
                implicitWidth: labels.implicitWidth + leftPadding + rightPadding
                verticalPadding: 0
                Keys.onPressed: event => reviewBox.handleDecisionKey(event)
                contentItem: RowLayout {
                    id: labels
                    spacing: 10
                    Label { text: action.text; color: action.ink }
                    Label { text: action.keyHint; color: action.ink; font.pixelSize: 11; opacity: 0.85 }
                }
            }
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 12
                ScrollView {
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                    contentWidth: availableWidth
                    TextArea {
                        id: review
                        objectName: "toolReviewText"
                        Keys.onPressed: event => reviewBox.handleDecisionKey(event)
                        readOnly: true; text: runtime.approvalText
                        textFormat: TextEdit.PlainText; wrapMode: TextEdit.Wrap
                        onTextChanged: cursorPosition = 0
                        background: null
                    }
                }
                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    ReviewButton {
                        objectName: "denyTool"; text: qsTr("Deny"); visible: !runtime.approved
                        keyHint: "Esc"
                        onClicked: runtime.decide(false)
                    }
                    ReviewButton {
                        objectName: "approveTool"; primary: true
                        text: runtime.approved ? qsTr("Resume") : qsTr("Approve once")
                        keyHint: Qt.platform.os === "osx" ? "⌘Enter" : "Ctrl+Enter"
                        onClicked: runtime.decide(true)
                    }
                }
            }
        }
        DropArea {
            anchors.fill: parent
            enabled: !runtime.running && !runtime.savePending
            z: 5
            onEntered: drag => { drag.accepted = drag.hasUrls }
            onDropped: drop => {
                if (drop.hasUrls) { composer.addFiles(drop.urls); drop.accept(Qt.CopyAction) }
            }
            Rectangle {
                visible: parent.containsDrag
                anchors.fill: parent; anchors.margins: 12; radius: 16
                color: window.dark ? "#ed202022" : "#edffffff"; border.color: "#7399e6"
                Label { anchors.centerIn: parent; text: qsTr("Release to attach images"); font.pixelSize: 16 }
            }
        }
        InteractionPanel {
            id: inputPanel
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: composer.bottomSpace }
            width: main.columnWidth
            maximumHeight: Math.max(185, main.height - extras.height - composer.bottomSpace - 90)
            agent: runtime
        }
        Composer {
            visible: !inputPanel.visible
            id: composer
            objectName: "agentComposer"
            width: main.columnWidth
            height: (window.hasMessages ? 124 : 130) + extraHeight
            anchors.horizontalCenter: parent.horizontalCenter
            readonly property real bottomSpace: workspaceBar.height + 12
            y: window.hasMessages || reviewBox.visible ? main.height - height - bottomSpace
                : Math.min(main.height / 2 + 6 - extraHeight / 2, main.height - height - bottomSpace)
            agent: runtime
            configured: window.configured
            dark: window.dark
            onOpenFolder: window.chooseFolder(true)
            skills: window.skills
            actions: [
                { key: "model", label: qsTr("Model"), value: window.modelLabel, available: !!window.settings,
                  run: () => workspaceBar.openModels() },
                { key: "permissions", label: qsTr("Permission mode"), available: workspaceBar.connected && runtime.canSubmit,
                  value: runtime.permissionMode === "auto" ? qsTr("Auto") : qsTr("Manual"),
                  run: () => workspaceBar.openPermissions() },
                { key: "project", label: qsTr("Project"), value: workspaceBar.scoped ? workspaceBar.folderName : qsTr("Choose folder"),
                  run: () => workspaceBar.openProjectMenu() },
                { key: "new", label: qsTr("New chat"), shortcut: "Ctrl+N", available: !runtime.draftImages.length,
                  run: () => window.newChat() },
                { key: "search", label: qsTr("Search chats"), shortcut: "Ctrl+K", run: () => history.searchChats() },
                { key: "settings", label: qsTr("Settings"), shortcut: "Ctrl+,", available: !!window.settings,
                  run: () => window.configure() },
                { key: "help", label: qsTr("Getting started"), run: () => window.showGuide() }
            ]
            Component.onCompleted: focusPrompt()
        }
        WorkspaceBar {
            id: workspaceBar
            objectName: "workspaceBar"
            clipboard: typeof windowChrome !== "undefined" ? windowChrome : null
            anchors { top: composer.bottom; topMargin: 4; horizontalCenter: composer.horizontalCenter }
            width: composer.width - 10
            agent: runtime
            projects: history.projects
            currentProject: history.currentProject
            settings: window.settings
            modelName: window.modelLabel
            dark: window.dark
            onChooseFolder: window.chooseFolder(true)
            onUseProject: folder => window.confirmProject(folder, true)
            onLeaveProject: if (runtime.createSession("", true)) composer.focusPrompt()
            onChangeConnection: window.changeConnection()
            onConfigure: window.configure()
            onSelected: composer.focusPrompt()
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
                text: runtime.savePending ? qsTr("Chat not saved. Check storage before switching chats.")
                    : runtime.operationError ? runtime.operationError
                    : runtime.readPending ? (runtime.status === "cancelled"
                        ? qsTr("Cancelled. Could not load the final events.") : qsTr("Could not read the run. Retry to refresh."))
                    : window.configured ? window.stateLabel : window.settings.issue
            }
            Button {
                visible: runtime.savePending || runtime.readPending
                text: runtime.savePending ? qsTr("Retry save") : qsTr("Retry read")
                onClicked: runtime.savePending ? runtime.retrySave() : runtime.retryRead()
            }
            Image {
                Layout.preferredWidth: 16; Layout.preferredHeight: 16
                source: "icons/flow.svg"
                mipmap: true
                Accessible.ignored: true
            }
            Label {
                font.pixelSize: 12; color: palette.placeholderText
                text: window.title + (window.settings ? "  v" + window.settings.version : "")
            }
        }
    }
}
