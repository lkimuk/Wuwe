import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs

Rectangle {
    id: box
    required property var agent
    required property bool configured
    required property var settings
    required property string modelName
    required property bool dark
    signal configure()
    signal openFolder()
    signal reconnect()
    function focusPrompt() { prompt.forceActiveFocus() }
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
            placeholderText: qsTr("Ask anything")
            enabled: !box.agent.running
            background: null
            Keys.onPressed: event => {
                if (event.matches(StandardKey.Paste) && box.attachments && box.attachments.hasClipboardImage()) {
                    event.accepted = true
                    notice.text = box.attachments.paste()
                    return
                }
                if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) &&
                        !(event.modifiers & Qt.ShiftModifier) && !inputMethodComposing) {
                    event.accepted = true
                    if (send.enabled && !box.agent.running) box.agent.submit()
                }
            }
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
                    text: qsTr("Open folder in a new chat")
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
        AgentButton {
            visible: !!box.agent.workspace
            enabled: !box.agent.running
            padding: 4
            text: box.agent.workspaceConnected ? qsTr("Disconnect") : qsTr("Reconnect")
            onClicked: box.reconnect()
        }
        Item { Layout.fillWidth: true }
        ChatModelSelector {
            objectName: "chatModelSelector"
            Layout.maximumWidth: tools.width * 0.5
            settings: box.settings
            modelName: box.modelName
            darkTheme: box.dark
            active: !!box.settings && !box.agent.running
            onConfigure: box.configure()
            onSelected: box.focusPrompt()
        }
        AgentButton {
            id: send
            objectName: "sendMessage"
            implicitWidth: 36; implicitHeight: 36
            symbol: box.agent.running ? "stop" : "send"
            text: box.agent.running ? qsTr("Stop") : qsTr("Send")
            primary: true; round: true
            enabled: box.agent.running || ((prompt.text.trim().length > 0 || box.agent.draftImages.length > 0) && box.agent.canSubmit && box.configured)
            onClicked: box.agent.running ? box.agent.cancel() : box.agent.submit()
        }
    }
}
