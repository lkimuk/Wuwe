pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog
    objectName: "terminalCommandDialog"
    required property var launcher
    required property var agent
    required property bool dark
    property var request: ({})
    property string error: ""
    readonly property color secondary: dark ? "#b6b6bc" : "#565d68"
    readonly property color warning: dark ? "#efbc79" : "#8c500a"

    function review(row, block) {
        if (visible || !launcher) return
        request = launcher.review(row, block)
        preview.contentItem.contentY = 0
        error = request.error || (request.code ? "" : qsTr("Command unavailable. Check the chat and working folder."))
        open()
    }
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(564, parent ? parent.width - 40 : 564)
    padding: 22
    modal: true; focus: true
    closePolicy: Popup.CloseOnEscape
    title: qsTr("Run in a new terminal?")
    header: null; footer: null
    onOpened: cancelButton.forceActiveFocus(Qt.TabFocusReason)
    onClosed: {
        if (launcher) launcher.cancel()
        request = ({})
        error = ""
    }
    Connections {
        target: dialog.agent
        function onActiveSessionChanged() { if (dialog.visible) dialog.reject() }
        function onMessagesChanged() { if (dialog.visible) dialog.reject() }
        function onStatusChanged() {
            if (dialog.visible && (dialog.agent.running || !dialog.agent.workspaceConnected)) dialog.reject()
        }
    }
    Overlay.modal: Rectangle { color: dialog.dark ? "#88000000" : "#550f1623" }
    background: Rectangle {
        radius: 16
        color: dialog.dark ? "#212123" : "#ffffff"
        border.color: dialog.dark ? "#434347" : "#d6dae0"
    }
    contentItem: ColumnLayout {
        spacing: 14
        Label {
            Layout.fillWidth: true
            text: dialog.title
            font.pixelSize: 18; font.weight: Font.DemiBold
        }
        Rectangle {
            visible: !!dialog.request.code
            Layout.fillWidth: true
            implicitHeight: details.implicitHeight + 24
            color: dialog.dark ? "#2c2c2f" : "#f2f4f7"
            radius: 9
            ColumnLayout {
                id: details
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                spacing: 8
                ScrollView {
                    id: preview
                    Layout.fillWidth: true; Layout.minimumWidth: 0
                    Layout.preferredHeight: Math.min(commandText.implicitHeight, Math.max(80, (dialog.parent ? dialog.parent.height : 520) - 370))
                    clip: true
                    contentWidth: availableWidth
                    rightPadding: 12
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    ScrollBar.vertical.policy: contentHeight > availableHeight ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                    TextEdit {
                        id: commandText
                        objectName: "terminalCommandPreview"
                        width: preview.availableWidth
                        text: dialog.request.code || ""
                        textFormat: TextEdit.PlainText
                        readOnly: true; selectByMouse: true; wrapMode: TextEdit.Wrap
                        font.family: Qt.platform.os === "windows" ? "Consolas" : "monospace"
                        font.pixelSize: 14; color: dialog.palette.text
                    }
                }
                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: dialog.dark ? "#424246" : "#d6dae0" }
                Label {
                    Layout.fillWidth: true; Layout.minimumWidth: 0
                    text: qsTr("Shell: %1").arg(dialog.request.shell || "")
                    textFormat: Text.PlainText; wrapMode: Text.Wrap
                    color: dialog.secondary; font.pixelSize: 12
                }
                Label {
                    Layout.fillWidth: true; Layout.minimumWidth: 0
                    text: qsTr("Working folder: %1").arg(dialog.request.directory || "")
                    textFormat: Text.PlainText; wrapMode: Text.Wrap
                    color: dialog.secondary; font.pixelSize: 12
                }
            }
        }
        Label {
            Layout.fillWidth: true
            text: dialog.error || qsTr("Runs without a sandbox using your account. It can change files and access the network. Terminal output stays out of the chat.")
            textFormat: Text.PlainText; wrapMode: Text.Wrap
            color: dialog.warning; font.pixelSize: 13; lineHeight: 1.2
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 10
            AgentButton {
                id: cancelButton
                objectName: "cancelTerminalCommand"
                text: dialog.error ? qsTr("Close") : qsTr("Cancel")
                filled: true
                onClicked: dialog.reject()
            }
            AgentButton {
                objectName: "confirmTerminalCommand"
                visible: !dialog.error
                text: qsTr("Run in terminal")
                primary: true
                onClicked: {
                    if (!dialog.visible || dialog.error) return
                    dialog.error = dialog.launcher.confirm()
                    if (!dialog.error) dialog.accept()
                    else cancelButton.forceActiveFocus(Qt.TabFocusReason)
                }
            }
        }
    }
}
