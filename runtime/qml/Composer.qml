pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs

Rectangle {
    id: box
    required property var agent
    required property bool configured
    required property bool dark
    signal openFolder()
    property var skills: null
    property var actions: []
    readonly property bool menuVisible: picker.visible
    function pick(command) {
        const rest = picker.visible ? "" : prompt.text.replace(/^\/[a-z0-9_-]*($|\s+)/, "")
        box.agent.draftPrompt = "/" + command + " " + rest
        focusPrompt()
        prompt.cursorPosition = prompt.length
    }
    function focusPrompt() { prompt.forceActiveFocus() }
    readonly property bool showPromptSuggestion: !!agent.promptSuggestion && configured && agent.canSubmit
        && !prompt.inputMethodComposing && !prompt.length && !agent.draftPrompt.length && !agent.draftImages.length
    readonly property var attachments: typeof imageAttachments === "undefined" ? null : imageAttachments
    readonly property int extraHeight: (images.visible ? images.height + 10 : 0) + (notice.visible ? 24 : 0)
    function addFiles(files) {
        if (!attachments || agent.running) return
        notice.text = ""
        for (const file of files) {
            notice.text = attachments.addFile(file)
            if (notice.text) break
        }
        focusPrompt()
    }
    Dialogs.FileDialog {
        id: chooser
        title: qsTr("Add images")
        fileMode: Dialogs.FileDialog.OpenFiles
        nameFilters: box.attachments ? box.attachments.filters() : []
        onAccepted: box.addFiles(selectedFiles)
    }
    Connections {
        target: box.agent
        function onActiveSessionChanged() { notice.text = "" }
        function onDraftImagesChanged() { notice.text = "" }
    }
    ImageStrip {
        id: images
        objectName: "agentImageAttachments"
        agent: box.agent; draft: true; model: box.agent.draftImages
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
        height: implicitHeight
    }
    Label {
        id: notice
        visible: text.length > 0
        anchors { left: parent.left; right: parent.right; leftMargin: 18; rightMargin: 18; top: images.bottom; topMargin: 4 }
        color: box.dark ? "#e69095" : "#b33e48"
        textFormat: Text.PlainText; elide: Text.ElideRight
    }
    radius: 16
    color: dark ? "#2b2b2d" : "#ffffff"
    border.width: dark ? 0 : 1
    border.color: prompt.activeFocus ? "#a8c0f0" : "#dadce1"
    ScrollView {
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: tools.top; margins: 18; topMargin: 18 + box.extraHeight; bottomMargin: 6 }
        clip: true
        contentWidth: availableWidth
        TextArea {
            id: prompt
            objectName: "agentPrompt"
            text: box.agent.draftPrompt
            onTextChanged: if (text !== box.agent.draftPrompt) box.agent.draftPrompt = text
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.Wrap
            padding: 0
            font.pixelSize: 15
            placeholderText: box.agent.canSteer ? qsTr("Add an instruction for the next step") : box.showPromptSuggestion ? "" : qsTr("Ask anything")
            enabled: !box.agent.running || box.agent.canSteer
            background: null
            Row {
                visible: box.showPromptSuggestion
                width: parent.width
                spacing: 8
                Label {
                    id: hint
                    objectName: "agentPromptHint"
                    width: Math.min(implicitWidth, Math.max(0, parent.width - acceptHint.width - parent.spacing))
                    text: box.agent.promptSuggestion
                    textFormat: Text.PlainText
                    font: prompt.font
                    color: box.dark ? "#a6a6a6" : "#656b75"
                    elide: Text.ElideRight
                    ToolTip.visible: hintHover.hovered && truncated && box.showPromptSuggestion
                    ToolTip.delay: 500
                    ToolTip.text: text
                    HoverHandler { id: hintHover }
                }
                Rectangle {
                    id: acceptHint
                    width: 23; height: 17; radius: 4
                    anchors.verticalCenter: hint.verticalCenter
                    color: "transparent"
                    border.color: box.dark ? "#656b75" : "#dadce1"
                    Label { anchors.centerIn: parent; text: "→"; color: hint.color; font.pixelSize: 13 }
                }
            }
            Label {
                visible: picker.visible && prompt.text === "/" && !prompt.inputMethodComposing
                x: prompt.cursorRectangle.x + 4
                y: prompt.cursorRectangle.y
                text: qsTr("Type to filter")
                color: box.dark ? "#a6a6aa" : "#656b75"
                font: prompt.font
            }
            Keys.priority: Keys.BeforeItem
            Keys.onPressed: event => {
                if (inputMethodComposing) return
                if (picker.visible && picker.handleKey(event)) {
                    event.accepted = true
                    return
                }
                if (box.showPromptSuggestion && event.modifiers === Qt.NoModifier &&
                        (event.key === Qt.Key_Right || event.key === Qt.Key_Escape)) {
                    event.accepted = true
                    if (event.isAutoRepeat) return
                    if (event.key === Qt.Key_Escape) box.agent.dismissPromptSuggestion()
                    else {
                        prompt.insert(0, box.agent.promptSuggestion)
                        prompt.cursorPosition = prompt.length
                    }
                    return
                }
                if (!box.agent.running && event.matches(StandardKey.Paste) && box.attachments && box.attachments.hasClipboardImage()) {
                    event.accepted = true
                    notice.text = box.attachments.paste()
                    return
                }
                if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) &&
                        !(event.modifiers & Qt.ShiftModifier) && !inputMethodComposing) {
                    event.accepted = true
                    if (event.isAutoRepeat) return
                    if (box.agent.canSteer) box.agent.steer()
                    else if (send.enabled && !box.agent.running) box.agent.submit()
                }
            }
        }
    }
    SlashMenu {
        id: picker
        editor: prompt
        dark: box.dark
        skills: box.agent.running ? null : box.skills
        actions: box.agent.running || box.agent.savePending ? [] : box.actions
        onChoose: command => box.pick(command)
        onInvoke: action => {
            box.agent.draftPrompt = ""
            action.run()
        }
    }
    RowLayout {
        id: tools
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 16; rightMargin: 16; bottomMargin: 13 }
        spacing: 8
        AgentButton {
            objectName: "agentAddButton"
            implicitHeight: 26; implicitWidth: 26
            round: true; filled: true
            symbol: "plus"
            text: qsTr("Add attachment")
            enabled: !box.agent.running && !box.agent.savePending
            onClicked: attachmentMenu.open()
            Menu {
                id: attachmentMenu
                x: 0; y: -height - 8
                width: Math.max(196, folderItem.implicitWidth + 12)
                padding: 5; spacing: 2
                background: Rectangle {
                    color: box.dark ? "#303030" : "#fafbfc"; radius: 14
                    border.color: box.dark ? "#404040" : "#dedee2"
                }
                MenuItem {
                    objectName: "addImages"
                    text: qsTr("Add images")
                    enabled: !!box.attachments && box.agent.draftImages.length < 8
                    onTriggered: chooser.open()
                }
                MenuItem {
                    id: folderItem
                    objectName: "openWorkspace"
                    text: qsTr("Choose project folder…")
                    onTriggered: box.openFolder()
                }
            }
        }
        Label {
            visible: box.agent.draftImages.length > 0
            text: qsTr("%1 images").arg(box.agent.draftImages.length)
            font.pixelSize: 12
            color: palette.placeholderText
        }
        Item { Layout.fillWidth: true }
        AgentButton {
            objectName: "steerRun"
            visible: box.agent.canSteer && !!prompt.text.trim()
            text: qsTr("Add instruction")
            filled: true
            onClicked: box.agent.steer()
        }
        AgentButton {
            id: send
            objectName: "sendMessage"
            implicitWidth: 36; implicitHeight: 36
            symbol: box.agent.running ? "stop" : "send"
            text: box.agent.running ? qsTr("Stop") : qsTr("Send")
            primary: true; round: true
            enabled: box.agent.running || (prompt.text !== "/" && (prompt.text.trim().length > 0 || box.agent.draftImages.length > 0) && box.agent.canSubmit && box.configured)
            onClicked: box.agent.running ? box.agent.cancel() : box.agent.submit()
        }
    }
}
