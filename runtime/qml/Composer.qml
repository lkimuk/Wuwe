import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: box
    required property var agent
    required property bool configured
    required property string modelName
    required property bool dark
    signal configure()
    signal openFolder()
    signal reconnect()
    function focusPrompt() { prompt.forceActiveFocus() }
    radius: 16
    color: dark ? "#2b2b2d" : "#ffffff"
    border.width: dark ? 0 : 1
    border.color: prompt.activeFocus ? "#a8c0f0" : "#dadce1"
    ScrollView {
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: tools.top; margins: 18; bottomMargin: 6 }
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
            objectName: "openWorkspace"
            implicitHeight: 26; implicitWidth: 26
            round: true; filled: true
            symbol: "plus"
            text: qsTr("Open folder in a new chat")
            enabled: !box.agent.running
            onClicked: box.openFolder()
        }
        Label {
            visible: !box.agent.workspace
            text: qsTr("Chat only")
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
        AbstractButton {
            id: modelButton
            objectName: "modelSelector"
            enabled: !box.agent.running
            hoverEnabled: true
            padding: 8
            Layout.maximumWidth: tools.width * 0.5
            text: box.modelName || qsTr("Choose model")
            onClicked: box.configure()
            background: Rectangle { color: modelButton.hovered || modelButton.visualFocus ? modelButton.palette.button : "transparent"; radius: 6 }
            contentItem: RowLayout {
                Label {
                    text: modelButton.text; textFormat: Text.PlainText
                    Layout.fillWidth: true; elide: Text.ElideRight
                }
                Label { text: "⌄"; color: palette.placeholderText; bottomPadding: 4 }
            }
        }
        AgentButton {
            id: send
            objectName: "sendMessage"
            implicitWidth: 36; implicitHeight: 36
            symbol: box.agent.running ? "stop" : "send"
            text: box.agent.running ? qsTr("Stop") : qsTr("Send")
            primary: true; round: true
            enabled: box.agent.running || (prompt.text.trim().length > 0 && box.agent.canSubmit && box.configured)
            onClicked: box.agent.running ? box.agent.cancel() : box.agent.submit()
        }
    }
}
