pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Rectangle {
    id: root

    property var block: ({})
    property bool darkTheme: true
    property color accentColor: "#3f8fd2"
    property var clipboardController: null
    property bool allowCommands: false
    signal runCommand()

    readonly property string code: block.code || ""
    readonly property string language: block.language || ""
    readonly property string languageLabel: block.languageLabel || ""
    readonly property bool command: block.command === true
    readonly property bool compact: command || block.compact === true
    readonly property color chromeColor: darkTheme ? "#2b2b2b" : "#f3f4f6"
    readonly property color headerTextColor: darkTheme ? "#b6b6bc" : "#565d68"
    readonly property color hoverColor: darkTheme ? "#3a3a3a" : "#e4e7ec"
    readonly property color hairlineColor: darkTheme ? "#414141" : "#d0d5dd"
    readonly property real viewportHeight: compact ? 42 : Math.min(Math.max(74, editor.documentHeight), 430)
    property bool copied: false

    implicitHeight: header.height + codeViewport.height + (compact ? 0 : 10)
    radius: 8
    color: chromeColor
    border.width: command ? 1 : 0
    border.color: darkTheme ? "#38383a" : "#e2e5ea"
    clip: true

    function copyWholeBlock() {
        if (clipboardController !== null && code.length > 0) {
            clipboardController.copyTextToClipboard(code)
            copied = true
            copiedTimer.restart()
        }
    }

    Item {
        id: header
        width: parent.width
        height: root.compact ? 0 : 32
        visible: !root.compact
        Label {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(0, actions.x - 20)
            textFormat: Text.PlainText
            text: root.languageLabel
            color: root.headerTextColor
            font.pixelSize: 10
            elide: Text.ElideRight
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: root.hairlineColor
        }
    }

    component CodeAction: AbstractButton {
        id: action
        required property string glyph
        property bool highlighted: false
        width: 30; height: 28
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.name: text
        ToolTip.visible: hovered || visualFocus
        ToolTip.text: text
        ToolTip.delay: 400
        contentItem: Item {
            MessageIcon {
                anchors.centerIn: parent
                name: action.glyph
                width: 14; height: 14
                color: action.highlighted || action.hovered || action.visualFocus ? root.accentColor : root.headerTextColor
            }
        }
        background: Rectangle {
            radius: 5
            color: action.hovered || action.down || action.highlighted ? root.hoverColor : "transparent"
            border.width: action.visualFocus ? 1 : 0
            border.color: root.accentColor
        }
    }
    Row {
        id: actions
        anchors.right: parent.right
        anchors.rightMargin: 7
        y: ((root.compact ? root.viewportHeight : header.height) - height) / 2
        CodeAction {
            objectName: "runCodeBlock"
            visible: root.command && root.allowCommands
            glyph: "play"
            text: qsTr("Run in terminal")
            Accessible.description: root.code
            onClicked: if (visible) root.runCommand()
        }
        CodeAction {
            objectName: "copyCodeBlock"
            glyph: root.copied ? "check" : "copy"
            highlighted: root.copied
            text: root.copied ? qsTr("Copied") : qsTr("Copy code")
            onClicked: root.copyWholeBlock()
        }
    }
    Flickable {
        id: codeViewport
        anchors.left: parent.left
        anchors.right: root.compact ? actions.left : parent.right
        anchors.top: header.bottom
        height: root.viewportHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: Math.max(editor.documentWidth, width)
        contentHeight: Math.max(editor.documentHeight, height)
        TextEdit {
            id: editor
            readonly property real documentHeight: contentHeight + 16
            readonly property real documentWidth: contentWidth + 24
            x: 12; y: root.compact ? Math.max(0, (codeViewport.height - contentHeight) / 2) : 8
            text: root.code
            textFormat: TextEdit.PlainText
            readOnly: true; selectByMouse: true
            color: root.darkTheme ? "#e7e7e7" : "#202124"
            selectionColor: root.accentColor
            font.family: Qt.platform.os === "windows" ? "Consolas" : "monospace"
            font.pixelSize: 13
        }
        ScrollBar.horizontal: ScrollBar {
            policy: codeViewport.contentWidth > codeViewport.width ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        }
        ScrollBar.vertical: ScrollBar {
            policy: codeViewport.contentHeight > codeViewport.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        }
    }
    Timer {
        id: copiedTimer
        interval: 1400
        repeat: false
        onTriggered: root.copied = false
    }
}
