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
    width: Math.max(760, Math.min(1000, Screen.desktopAvailableWidth - 32))
    height: Math.max(520, Math.min(740, Screen.desktopAvailableHeight - 32))
    minimumWidth: 760; minimumHeight: 520
    modality: Qt.ApplicationModal
    AppPalette { id: ink; darkTheme: sheet.owner.dark }
    property var current: ({})
    property string error: ""
    property bool composing: false
    property bool fromChat: false
    readonly property bool busy: !!manager && manager.busy
    readonly property bool editable: !current.id || current.source === "personal"
    readonly property var origins: ({builtin: qsTr("Built-in"), personal: qsTr("Personal"), project: qsTr("Project"),
                                    installed: qsTr("Installed"), extension: qsTr("Extension")})
    readonly property var visibleItems: !manager ? [] : manager.items.filter(item =>
        (!source.currentIndex || item.source === Object.keys(origins)[source.currentIndex - 1]) &&
        (item.name + " /" + item.command + " " + item.description).toLowerCase().includes(search.text.trim().toLowerCase()))
    function open() {
        fromChat = false
        manager.refresh()
        search.clear()
        source.currentIndex = 0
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
        current = item
        composing = false
        error = ""
        output.clear(); sample.clear()
        load(item)
        versions.model = item.source === "personal" ? manager.history(item.id) : []
        versions.currentIndex = versions.count ? 0 : -1
    }
    function load(item) {
        nameField.text = item.name || ""
        command.text = item.command || ""
        descriptionField.text = item.description || ""
        body.text = item.body || ""
        keywords.text = item.keywords || ""
        automatic.checked = !!item.autoMatch || (!item.id && item.generated === true && !!item.keywords)
        tools.text = item.tools === undefined ? "none" : item.tools
    }
    function draft() {
        return {id: current.id || "", revision: current.revision || "", name: nameField.text,
                description: descriptionField.text, body: body.text, command: command.text,
                autoMatch: automatic.checked, keywords: keywords.text, tools: tools.text}
    }
    function reload(id) { select(manager.items.find(item => item.id === id) || {}) }
    onClosing: if (manager) manager.cancelPreview()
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
    escapeEnabled: !previewDialog.visible && !confirm.visible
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
            Layout.preferredWidth: 226; Layout.fillHeight: true; spacing: 8; enabled: !sheet.busy
            RowLayout {
                ActionButton { objectName: "newSkill"; text: qsTr("New"); onClicked: { sheet.select({}); nameField.forceActiveFocus() } }
                ActionButton { text: qsTr("Import"); onClicked: importDialog.open() }
                ActionButton { text: qsTr("Refresh"); onClicked: { sheet.manager.refresh(); sheet.reload(sheet.current.id) } }
            }
            ActionButton { objectName: "describeSkill"; text: qsTr("Describe a skill…"); Layout.fillWidth: true; onClicked: sheet.create("", false) }
            Field { id: search; placeholderText: qsTr("Find a name or /command") }
            ComboBox { id: source; Layout.fillWidth: true; model: [qsTr("All sources")].concat(Object.values(sheet.origins)) }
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
                    onClicked: sheet.select(modelData)
                }
                Note { anchors.centerIn: parent; visible: !listing.count; text: qsTr("No matching skills") }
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
                    Note { text: (sheet.origins[sheet.current.source] || "") + "   " + (sheet.current.version || "") }
                    ComboBox {
                        id: versions; textRole: "version"; visible: count > 1; Layout.preferredWidth: 110
                        onActivated: index => { if (model[index].body) sheet.load(model[index]) }
                    }
                    ActionButton {
                        text: sheet.current.enabled ? qsTr("Disable") : sheet.current.review ? qsTr("Enable this version") : qsTr("Enable")
                        onClicked: {
                            const id = sheet.current.id
                            sheet.error = sheet.manager.setEnabled(id, sheet.current.revision, !sheet.current.enabled)
                            if (!sheet.error) sheet.reload(id)
                        }
                    }
                }
                RowLayout {
                    visible: !!sheet.current.id && !!sheet.current.canSelect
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
                Field { id: descriptionField; objectName: "skillDescription"; readOnly: !sheet.editable; placeholderText: qsTr("When should this skill be used?") }
                ScrollView {
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 68; contentWidth: availableWidth; clip: true
                    Editor { id: body; objectName: "skillBody"; readOnly: !sheet.editable; placeholderText: qsTr("Instructions, output template and quality checks (Markdown)") }
                }
                RowLayout {
                    visible: sheet.editable
                    CheckBox { id: automatic; text: qsTr("Auto-match") }
                    Field { id: keywords; placeholderText: qsTr("Trigger phrases, separated by commas") }
                }
                RowLayout {
                    Label { text: qsTr("Tools") }
                    Field { id: tools; readOnly: !sheet.editable; placeholderText: qsTr("Use normal chat permissions") }
                }
                Note { text: qsTr("none = no tools. List required tool names with commas, or leave blank for chat defaults. Previews never use tools.") }
                RowLayout {
                    Field { id: sample; placeholderText: qsTr("Sample input for the current model") }
                    ActionButton {
                        text: qsTr("Try"); enabled: !!sample.text.trim() && (sheet.editable || !!sheet.current.enabled)
                        onClicked: { sheet.error = ""; sheet.manager.preview(sheet.draft(), sample.text, false) }
                    }
                }
                RowLayout {
                    visible: !!sheet.current.id
                    ActionButton {
                        text: qsTr("Copy"); onClicked: {
                            const copy = sheet.draft(); copy.command += "-copy"; copy.id = ""; copy.autoMatch = false; sheet.select(copy)
                        }
                    }
                    ActionButton { text: qsTr("Export"); onClicked: exportDialog.open() }
                    ActionButton { text: qsTr("Remove"); visible: sheet.editable; onClicked: confirm.open() }
                    Item { Layout.fillWidth: true }
                    ActionButton {
                        objectName: "useSkillInChat"
                        text: qsTr("Use in chat"); enabled: !!sheet.current.enabled
                        onClicked: { sheet.close(); sheet.useCommand(sheet.current.command) }
                    }
                }
                ActionButton {
                    objectName: "publishSkill"; visible: sheet.editable; primary: true; Layout.fillWidth: true
                    text: sheet.current.id ? qsTr("Save as new version") : qsTr("Save skill")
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
