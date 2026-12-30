pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs

AppDialogWindow {
    id: sheet
    required property var manager
    signal useCommand(string command)
    signal createdFromChat()
    title: qsTr("Skills")
    width: Math.max(820, Math.min(1110, Screen.desktopAvailableWidth - 32))
    height: Math.max(610, Math.min(810, Screen.desktopAvailableHeight - 32))
    minimumWidth: 820; minimumHeight: 610
    modality: Qt.ApplicationModal
    AppPalette { id: ink; darkTheme: sheet.owner.dark }
    property var current: ({})
    property string error: ""
    property bool composing: false
    property bool fromChat: false
    readonly property bool busy: !!manager && manager.busy
    property bool customizing: false
    readonly property bool editable: !current.id || current.source === "personal" || customizing
    readonly property var categories: ({cpp: "C++", python: "Python", cmake: "CMake", git: "Git",
                                        engineering: qsTr("Engineering"), general: qsTr("General")})
    readonly property var categoryKeys: Object.keys(categories)
    property var documents: ({})
    property string activeFile: "SKILL.md"
    readonly property var paths: ["SKILL.md"].concat(Object.keys(documents).sort())
    property string original: ""
    readonly property bool dirty: editable && !!original && original !== JSON.stringify(draft())
    property var nextAction: null
    property var pendingVersions: []
    property bool grant: false
    readonly property var eligible: visibleItems.filter(item => item.enabled && item.canSelect)
    readonly property int granted: eligible.filter(item => item.modelSelectable).length
    function guard(action) {
        if (!composing && dirty) {
            nextAction = action
            discard.open()
        } else action()
    }
    function bulk(allow) {
        grant = allow
        pendingVersions = eligible.filter(x => !!x.modelSelectable !== allow).map(x =>
            ({id: x.id, revision: x.revision, scope: x.scope, command: x.command}))
        if (pendingVersions.length) bulkDialog.open()
    }
    function switchFile(path) {
        if (activeFile !== "SKILL.md" && documents[activeFile] !== undefined)
            documents = Object.assign({}, documents, { [activeFile]: body.text })
        else if (activeFile === "SKILL.md") entryText = body.text
        activeFile = path
        body.text = path === "SKILL.md" ? entryText : documents[path]
        body.cursorPosition = 0
        fileList.currentIndex = paths.indexOf(path)
    }
    property string entryText: ""
    function editPath(remove) {
        const old = activeFile
        const updated = draft()
        const files = updated.files
        const path = remove ? "" : (fileKind.currentIndex ? "templates/" : "references/") + fileName.text.trim()
        if (!remove && (!/^[a-zA-Z0-9][a-zA-Z0-9_.-]{0,95}\.md$/.test(fileName.text.trim()) ||
            Object.keys(files).some(p => p.toLowerCase() === path.toLowerCase() && (!fileDialog.renaming || p !== old)))) {
            fileDialog.problem = qsTr("Use a unique .md filename with letters, digits, dots, underscores or hyphens.")
            return
        }
        if (remove || fileDialog.renaming) {
            if (!remove && path === old) { fileDialog.close(); return }
            if (!remove) files[path] = files[old]
            delete files[old]
            updated.body = updated.body.split("(" + old + ")").join(remove ? "" : "(" + path + ")")
            if (!remove) updated.body = updated.body.split(old).join(path)
        } else {
            files[path] = ""
            if (!fileKind.currentIndex) updated.body += "\n\n- [" + fileName.text.trim() + "](" + path + ")"
        }
        entryText = updated.body
        documents = files
        activeFile = path || "SKILL.md"
        body.text = path ? documents[path] : entryText
        fileList.currentIndex = paths.indexOf(activeFile)
        fileDialog.close()
        body.forceActiveFocus()
    }
    readonly property var origins: ({builtin: qsTr("Built-in"), personal: qsTr("Personal"), project: qsTr("Project"),
                                    installed: qsTr("Installed"), extension: qsTr("Extension")})
    readonly property var visibleItems: !manager ? [] : manager.items.filter(item =>
        (!source.currentIndex || item.source === Object.keys(origins)[source.currentIndex - 1]) &&
        (!category.currentIndex || (category.currentIndex === categoryKeys.length + 1 ? item.engineeringLibrary :
            item.category === categoryKeys[category.currentIndex - 1])) &&
        (item.name + " /" + item.command + " " + item.description).toLowerCase().includes(search.text.trim().toLowerCase()))
    function open() {
        fromChat = false
        manager.refresh()
        search.clear()
        source.currentIndex = 0
        category.currentIndex = 0
        select(manager.items[0] || {})
        show(); raise(); requestActivate()
    }
    function create(description, submitted) {
        open()
        composing = true
        fromChat = submitted
        idea.text = description
        if (submitted && description) manager.preview({}, description, true)
        else idea.forceActiveFocus()
    }
    function select(item) {
        if (!item.generated) fromChat = false
        customizing = false
        current = item
        composing = false
        error = ""
        output.clear(); sample.clear()
        load(item)
        versions.model = item.source === "personal" || item.customized ? manager.history(item.id) : []
        original = JSON.stringify(draft())
        versions.currentIndex = versions.count ? 0 : -1
    }
    function load(item) {
        nameField.text = item.name || ""
        command.text = item.command || ""
        descriptionField.text = item.description || ""
        documents = Object.assign({}, item.files || {})
        entryText = item.entry || item.body || ""
        activeFile = "SKILL.md"
        fileList.currentIndex = 0
        body.text = entryText
        body.cursorPosition = 0
        domain.currentIndex = categoryKeys.indexOf(item.category || categoryKeys[category.currentIndex - 1] || "general")
        keywords.text = item.keywords || ""
        automatic.checked = !!item.autoMatch || (!item.id && item.generated === true && !!item.keywords)
        tools.text = item.tools === undefined ? "none" : item.tools
    }
    function draft() {
        const files = Object.assign({}, documents)
        if (activeFile !== "SKILL.md") files[activeFile] = body.text
        return {id: current.id || "", revision: current.revision || "", name: nameField.text,
                description: descriptionField.text, body: activeFile === "SKILL.md" ? body.text : entryText,
                files: files, category: categoryKeys[domain.currentIndex] || "general", command: command.text,
                autoMatch: automatic.checked, keywords: keywords.text, tools: tools.text}
    }
    function reload(id) { select(manager.items.find(item => item.id === id) || {}) }
    onClosing: close => {
        if (manager) manager.cancelPreview()
        if (!composing && dirty) {
            close.accepted = false
            nextAction = () => sheet.close()
            discard.open()
        }
    }
    Connections {
        target: sheet.manager
        function onPreviewed(draft, answer, message) {
            if (message) { sheet.error = message; return }
            if (sheet.composing) sheet.select(draft)
            else { output.text = answer; previewDialog.open() }
        }
    }
    Dialogs.FileDialog {
        id: importDialog
        nameFilters: [qsTr("Markdown files (*.md)")]
        onAccepted: {
            const item = sheet.manager.importFile(selectedFile)
            if (item.error) sheet.error = item.error
            else sheet.select(item)
        }
    }
    Dialogs.FileDialog {
        id: exportDialog
        fileMode: Dialogs.FileDialog.SaveFile
        defaultSuffix: "md"
        nameFilters: [qsTr("Markdown files (*.md)")]
        onAccepted: sheet.error = sheet.manager.exportFile(sheet.current.id, selectedFile)
    }
    Dialogs.FolderDialog {
        id: folderDialog
        title: qsTr("Export a new Skill folder into…")
        onAccepted: sheet.error = sheet.manager.exportFolder(sheet.current.id, selectedFolder)
    }
    escapeEnabled: !previewDialog.visible && !confirm.visible && !discard.visible && !resetDialog.visible &&
                   !bulkDialog.visible && !fileDialog.visible && !dropFile.visible
    Dialog {
        id: discard
        modal: true; anchors.centerIn: parent
        title: qsTr("Discard unsaved changes?")
        standardButtons: Dialog.Discard | Dialog.Cancel
        onDiscarded: { const action = sheet.nextAction; sheet.original = ""; close(); action() }
    }
    Dialog {
        id: resetDialog; objectName: "resetSkillDialog"
        modal: true; anchors.centerIn: parent
        title: qsTr("Restore built-in instructions?")
        standardButtons: Dialog.Yes | Dialog.Cancel
        width: 420
        contentItem: Note { text: qsTr("This removes local versions and clears model access. Existing runs keep their snapshots.") }
        onAccepted: {
            const id = sheet.current.id
            sheet.error = sheet.manager.resetBuiltin(id, sheet.current.revision)
            if (!sheet.error) sheet.reload(id)
        }
    }
    Dialog {
        id: bulkDialog; objectName: "bulkSkillDialog"
        modal: true; anchors.centerIn: parent; width: Math.min(sheet.width - 64, 500)
        title: sheet.grant ? qsTr("Allow model choice for %1 Skills?").arg(sheet.pendingVersions.length)
                           : qsTr("Revoke model choice for %1 Skills?").arg(sheet.pendingVersions.length)
        standardButtons: Dialog.Yes | Dialog.Cancel
        contentItem: ColumnLayout {
            Note { text: sheet.grant ? qsTr("Ordinary chats share these commands and descriptions. Tool permissions do not change.")
                                     : qsTr("You can still use these commands directly.") }
            ScrollView {
                Layout.fillWidth: true; Layout.preferredHeight: Math.min(230, commands.implicitHeight + 12); clip: true
                contentWidth: availableWidth
                Label { id: commands; textFormat: Text.PlainText; wrapMode: Text.Wrap; color: ink.foreground
                    text: sheet.pendingVersions.map(x => "/" + x.command).join("   ") }
            }
        }
        onAccepted: {
            sheet.error = sheet.manager.setModelChoices(sheet.pendingVersions, sheet.grant)
            const item = sheet.manager.items.find(x => x.id === sheet.current.id)
            if (item && item.revision === sheet.current.revision) sheet.current = item
        }
    }
    Dialog {
        id: fileDialog; objectName: "skillFileDialog"
        property bool renaming: false
        property string problem: ""
        function start(rename) {
            renaming = rename
            problem = ""
            fileKind.currentIndex = rename ? Number(sheet.activeFile.startsWith("templates/")) : Number(!!tools.text.trim())
            fileName.text = rename ? sheet.activeFile.split("/")[1] : ""
            open(); fileName.forceActiveFocus()
        }
        modal: true; anchors.centerIn: parent; width: 430
        title: renaming ? qsTr("Rename file") : qsTr("Add file")
        contentItem: ColumnLayout {
            RowLayout {
                ComboBox { id: fileKind; model: ["references/", "templates/"]; enabled: !fileDialog.renaming && !tools.text.trim() }
                Field { id: fileName; objectName: "skillFileName"; placeholderText: "example.md" }
            }
            Note { text: fileDialog.problem || (fileKind.currentIndex ? qsTr("Templates are always included.") : qsTr("References load on demand. A link is added to SKILL.md.")) }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                ActionButton { text: qsTr("Cancel"); onClicked: fileDialog.close() }
                ActionButton { objectName: "confirmSkillFile"; text: qsTr("Apply"); primary: true; onClicked: sheet.editPath(false) }
            }
        }
    }
    Dialog {
        id: dropFile; modal: true; anchors.centerIn: parent
        title: qsTr("Remove %1 from this draft?").arg(sheet.activeFile)
        standardButtons: Dialog.Yes | Dialog.Cancel
        onAccepted: sheet.editPath(true)
    }
    Dialog {
        id: previewDialog
        title: qsTr("Preview result")
        modal: true; anchors.centerIn: parent
        width: sheet.width - 100; height: sheet.height - 140
        standardButtons: Dialog.Close
        contentItem: ScrollView {
            contentWidth: availableWidth; clip: true
            Editor { id: output; readOnly: true }
        }
    }
    Dialog {
        id: confirm
        modal: true; anchors.centerIn: parent
        title: qsTr("Remove this skill and its version history?")
        standardButtons: Dialog.Yes | Dialog.Cancel
        onAccepted: {
            sheet.error = sheet.manager.remove(sheet.current.id, sheet.current.revision)
            if (!sheet.error) sheet.select(sheet.manager.items[0] || {})
        }
    }
    component Field: TextField {
        Layout.fillWidth: true
        implicitHeight: 34; leftPadding: 10; selectByMouse: true
        background: Rectangle { color: ink.input; radius: 6; border.color: parent.activeFocus ? ink.accent : "transparent" }
    }
    component Note: Label {
        Layout.fillWidth: true; color: ink.secondary; wrapMode: Text.Wrap; textFormat: Text.PlainText; font.pixelSize: 12
    }
    component ActionButton: Button {
        id: action
        property bool primary: false
        implicitHeight: 34
        horizontalPadding: 12
        contentItem: Label {
            text: action.text; textFormat: Text.PlainText; color: action.primary ? "white" : ink.foreground
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
            opacity: action.enabled ? 1 : 0.45
        }
        background: Rectangle {
            radius: 7; border.color: action.visualFocus ? ink.accent : "transparent"
            color: action.primary ? (action.hovered ? "#305ca5" : "#356bc7") : action.hovered ? ink.hover : ink.input
        }
    }
    component Editor: TextArea {
        wrapMode: TextEdit.Wrap; textFormat: TextEdit.PlainText; selectByMouse: true; padding: 12
        background: Rectangle { radius: 8; color: ink.input; border.color: parent.activeFocus ? ink.accent : "transparent" }
    }
    RowLayout {
        anchors.fill: parent; anchors.margins: 16; spacing: 18
        ColumnLayout {
            Layout.preferredWidth: Math.max(252, sheet.width * 0.26); Layout.fillHeight: true; spacing: 8; enabled: !sheet.busy
            RowLayout {
                ActionButton { objectName: "newSkill"; text: qsTr("New"); onClicked: sheet.guard(() => { sheet.select({}); nameField.forceActiveFocus() }) }
                ActionButton { text: qsTr("Import"); onClicked: sheet.guard(() => importDialog.open()) }
                ActionButton { text: qsTr("Refresh"); onClicked: sheet.guard(() => { sheet.manager.refresh(); sheet.reload(sheet.current.id) }) }
            }
            ActionButton { objectName: "describeSkill"; text: qsTr("Describe a skill…"); Layout.fillWidth: true; onClicked: sheet.guard(() => sheet.create("", false)) }
            Field { id: search; placeholderText: qsTr("Find a name or /command") }
            RowLayout {
                ComboBox { id: source; objectName: "skillSource"; Layout.fillWidth: true; Layout.preferredWidth: 120
                    model: [qsTr("All sources")].concat(Object.values(sheet.origins)) }
                ComboBox { id: category; objectName: "skillCategory"; Layout.fillWidth: true; Layout.preferredWidth: 120
                    model: [qsTr("All categories")].concat(Object.values(sheet.categories), qsTr("All engineering Skills")) }
            }
            Note { text: qsTr("%1 matches · Model choice %2/%3").arg(sheet.visibleItems.length).arg(sheet.granted).arg(sheet.eligible.length) }
            RowLayout {
                ActionButton { objectName: "allowFilteredSkills"; Layout.fillWidth: true; text: qsTr("Allow matched")
                    enabled: sheet.granted < sheet.eligible.length; onClicked: sheet.bulk(true) }
                ActionButton { objectName: "revokeFilteredSkills"; Layout.fillWidth: true; text: qsTr("Revoke matched")
                    enabled: sheet.granted > 0; onClicked: sheet.bulk(false) }
            }
            ListView {
                id: listing
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 2
                model: sheet.visibleItems
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    id: skillRow
                    required property var modelData
                    width: listing.width; height: 58
                    highlighted: sheet.current.id === skillRow.modelData.id
                    background: Rectangle { color: skillRow.highlighted ? ink.selection : skillRow.hovered ? ink.hover : "transparent"; radius: 7 }
                    contentItem: ColumnLayout {
                        spacing: 2
                        Label {
                            Layout.fillWidth: true; text: skillRow.modelData.name; textFormat: Text.PlainText
                            color: skillRow.modelData.enabled ? ink.foreground : ink.secondary; font.weight: Font.DemiBold; elide: Text.ElideRight
                        }
                        RowLayout {
                            Label { Layout.fillWidth: true; text: "/" + skillRow.modelData.command; color: ink.secondary; elide: Text.ElideRight; font.pixelSize: 12 }
                            Label { text: skillRow.modelData.enabled ? (skillRow.modelData.modelSelectable ? qsTr("Model choice") : sheet.origins[skillRow.modelData.source]) : qsTr("Off"); font.pixelSize: 12; color: ink.secondary }
                        }
                    }
                    onClicked: { const item = modelData; sheet.guard(() => sheet.select(item)) }
                }
                Label { anchors.centerIn: parent; visible: !listing.count; text: qsTr("No matching skills"); color: ink.secondary }
            }
        }
        Rectangle { color: ink.divider; Layout.fillHeight: true; implicitWidth: 1 }
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 10
            Label {
                Layout.fillWidth: true; font.pixelSize: 19; font.weight: Font.DemiBold; elide: Text.ElideRight; textFormat: Text.PlainText
                text: sheet.composing ? qsTr("Describe the work to repeat") : sheet.current.id ? sheet.current.name : qsTr("New personal skill")
            }
            ColumnLayout {
                visible: sheet.composing; Layout.fillHeight: true; Layout.fillWidth: true
                Note { text: qsTr("Review the text below. Only this text is sent to the selected model to draft a skill. Remove private details first.") }
                ScrollView {
                    Layout.fillHeight: true; Layout.fillWidth: true; contentWidth: availableWidth
                    Editor { id: idea; objectName: "skillIdea"; readOnly: sheet.busy; placeholderText: qsTr("For example: Turn my notes into a weekly report with progress, blockers and next steps.") }
                }
                ActionButton {
                    text: qsTr("Generate draft"); primary: true; enabled: !sheet.busy && idea.text.trim().length > 0
                    onClicked: { sheet.error = ""; sheet.manager.preview({}, idea.text, true) }
                }
            }
            ColumnLayout {
                visible: !sheet.composing; spacing: 8; enabled: !sheet.busy
                Layout.fillHeight: true; Layout.fillWidth: true
                RowLayout {
                    visible: !!sheet.current.id
                    Note { text: (sheet.current.customized ? qsTr("Customized") : sheet.origins[sheet.current.source] || "") + "   " + (sheet.current.version || "") }
                    ComboBox {
                        id: versions; textRole: "version"; visible: count > 1 && sheet.editable; Layout.preferredWidth: 110
                        onActivated: index => { if (model[index].body) sheet.guard(() => sheet.load(model[index])) }
                    }
                    ActionButton {
                        objectName: "customizeSkill"; visible: !!sheet.current.customizable && !sheet.customizing
                        text: qsTr("Customize"); onClicked: { sheet.customizing = true; body.forceActiveFocus() }
                    }
                    ActionButton { visible: sheet.customizing; text: qsTr("Cancel"); onClicked: sheet.guard(() => sheet.reload(sheet.current.id)) }
                    ActionButton { objectName: "resetSkill"; visible: !!sheet.current.customized && !sheet.customizing
                        text: qsTr("Restore default"); onClicked: resetDialog.open() }
                    ActionButton {
                        visible: !sheet.customizing; enabled: !sheet.dirty
                        text: sheet.current.enabled ? qsTr("Disable") : sheet.current.review ? qsTr("Enable this version") : qsTr("Enable")
                        onClicked: {
                            const id = sheet.current.id
                            sheet.error = sheet.manager.setEnabled(id, sheet.current.revision, !sheet.current.enabled)
                            if (!sheet.error) sheet.reload(id)
                        }
                    }
                }
                RowLayout {
                    visible: !!sheet.current.id && !!sheet.current.canSelect && !sheet.customizing
                    CheckBox {
                        id: modelChoice
                        objectName: "allowModelSkill"
                        text: qsTr("Allow the model to choose this version")
                        enabled: !!sheet.current.enabled
                        checked: !!sheet.current.modelSelectable
                        nextCheckState: () => modelChoice.checkState
                        onClicked: {
                            const id = sheet.current.id
                            sheet.error = sheet.manager.setModelSelectable(id, sheet.current.revision, !sheet.current.modelSelectable)
                            const updated = sheet.manager.items.find(item => item.id === id)
                            if (updated && updated.revision === sheet.current.revision) sheet.current = updated
                        }
                    }
                    Note { text: qsTr("Share the command and description in ordinary chats. Load instructions only when selected. Tool permissions stay the same.") }
                }
                Note { visible: !!sheet.current.review; text: qsTr("Review the instructions and tools before enabling. Changes require approval again.") }
                RowLayout {
                    Field { id: nameField; objectName: "skillName"; readOnly: !sheet.editable; placeholderText: qsTr("Name"); maximumLength: 96 }
                    Label { text: "/"; color: ink.secondary }
                    Field { id: command; objectName: "skillCommand"; readOnly: !!sheet.current.id; placeholderText: "weekly-report"; maximumLength: 64 }
                }
                RowLayout {
                    Field { id: descriptionField; objectName: "skillDescription"; readOnly: !sheet.editable; placeholderText: qsTr("When should this skill be used?") }
                    ComboBox { id: domain; Layout.preferredWidth: 132; enabled: sheet.editable; model: Object.values(sheet.categories) }
                }
                RowLayout {
                    ComboBox {
                        id: fileList; objectName: "skillFiles"; Layout.fillWidth: true; Layout.minimumWidth: 118
                        model: sheet.paths; onActivated: index => sheet.switchFile(sheet.paths[index])
                    }
                    ActionButton { objectName: "addSkillFile"; visible: sheet.editable; text: qsTr("Add file"); onClicked: fileDialog.start(false) }
                    ActionButton { visible: sheet.editable && sheet.activeFile !== "SKILL.md"; text: qsTr("Rename"); onClicked: fileDialog.start(true) }
                    ActionButton { visible: sheet.editable && sheet.activeFile !== "SKILL.md"; text: qsTr("Delete file"); onClicked: dropFile.open() }
                }
                ScrollView {
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 68; contentWidth: availableWidth; clip: true
                    Editor { id: body; objectName: "skillBody"; readOnly: !sheet.editable; placeholderText: qsTr("Instructions, output template and quality checks (Markdown)") }
                }
                RowLayout {
                    visible: sheet.editable && !sheet.customizing
                    CheckBox { id: automatic; text: qsTr("Auto-match") }
                    Field { id: keywords; placeholderText: qsTr("Trigger phrases, separated by commas") }
                }
                RowLayout {
                    Label { text: qsTr("Tools") }
                    Field { id: tools; readOnly: !sheet.editable || sheet.customizing; placeholderText: qsTr("Use normal chat permissions") }
                }
                Note { visible: sheet.editable && !sheet.customizing; text: qsTr("none = no tools. List required tool names with commas, or leave blank for chat defaults. Previews never use tools.") }
                RowLayout {
                    Field { id: sample; placeholderText: qsTr("Sample input for the current model") }
                    ActionButton {
                        text: qsTr("Try"); enabled: !!sample.text.trim() && (sheet.editable || !!sheet.current.enabled)
                        onClicked: { sheet.error = ""; sheet.manager.preview(sheet.draft(), sample.text, false) }
                    }
                }
                RowLayout {
                    visible: !!sheet.current.id && !sheet.customizing
                    ActionButton {
                        text: qsTr("Copy"); onClicked: {
                            const copy = sheet.draft(); copy.command += "-copy"; copy.id = ""; copy.autoMatch = false; sheet.select(copy)
                        }
                    }
                    ActionButton { enabled: !sheet.dirty; text: sheet.paths.length > 1 ? qsTr("Export folder") : qsTr("Export")
                        onClicked: sheet.paths.length > 1 ? folderDialog.open() : exportDialog.open() }
                    ActionButton { text: qsTr("Remove"); visible: sheet.editable; enabled: !sheet.dirty; onClicked: confirm.open() }
                    Item { Layout.fillWidth: true }
                    ActionButton {
                        objectName: "useSkillInChat"
                        text: qsTr("Use in chat"); enabled: !!sheet.current.enabled && !sheet.dirty
                        onClicked: { sheet.close(); sheet.useCommand(sheet.current.command) }
                    }
                }
                ActionButton {
                    objectName: "publishSkill"; visible: sheet.editable; primary: true; Layout.fillWidth: true
                    text: sheet.customizing ? qsTr("Save local override") : sheet.current.id ? qsTr("Save as new version") : qsTr("Save skill")
                    onClicked: {
                        sheet.error = sheet.manager.publish(sheet.draft())
                        if (!sheet.error) {
                            if (sheet.fromChat) sheet.createdFromChat()
                            sheet.reload(sheet.current.id || "personal." + command.text.trim())
                        }
                    }
                }
            }
            RowLayout {
                visible: sheet.busy
                BusyIndicator { running: sheet.busy; implicitWidth: 24; implicitHeight: 24 }
                Note { text: qsTr("Waiting for the model…") }
                ActionButton { text: qsTr("Cancel"); onClicked: sheet.manager.cancelPreview() }
            }
            Note {
                text: sheet.error || (sheet.manager ? sheet.manager.warning : ""); visible: !!text
                color: sheet.owner.dark ? "#e69095" : "#a63240"; maximumLineCount: 2; elide: Text.ElideRight
            }
        }
    }
}
