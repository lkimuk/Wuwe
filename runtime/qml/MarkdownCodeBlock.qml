import QtQuick
import QtQuick.Controls

Rectangle {
    id: root

    property var block: ({})
    property bool darkTheme: true
    property color accentColor: "#3f8fd2"
    property var clipboardController: null

    readonly property string code: block.code || ""
    readonly property string language: block.language || ""
    readonly property string languageLabel: block.languageLabel || ""
    readonly property bool compact: block.compact === true
    readonly property color chromeColor: darkTheme ? "#2b2b2b" : "#f3f4f6"
    readonly property color headerTextColor: darkTheme ? "#a6a6a6" : "#667085"
    readonly property color hoverColor: darkTheme ? "#3a3a3a" : "#e4e7ec"
    readonly property color hairlineColor: darkTheme ? "#414141" : "#d0d5dd"
    readonly property real viewportHeight: compact
                                     ? 36
                                     : Math.min(Math.max(74, editor.documentHeight), 430)

    property bool copied: false

    implicitHeight: header.height + codeViewport.height + bottomPad.height
    radius: 8
    color: chromeColor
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

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: compact ? 26 : 32

        Label {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: copyButton.left
            anchors.rightMargin: 10
            textFormat: Text.PlainText
            text: root.languageLabel
            visible: text.length > 0 && !root.compact
            color: root.headerTextColor
            font.pixelSize: 10
            elide: Text.ElideRight
        }

        AbstractButton {
            id: copyButton

            anchors.right: parent.right
            anchors.rightMargin: 9
            anchors.verticalCenter: parent.verticalCenter
            width: 22
            height: 20
            hoverEnabled: true
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("Copy code")
            opacity: hovered || root.copied ? 1.0 : 0.58
            ToolTip.visible: hovered
            ToolTip.text: root.copied ? qsTr("Copied") : qsTr("Copy code")
            ToolTip.delay: 450
            onClicked: root.copyWholeBlock()

            contentItem: Item {
                MessageIcon {
                    anchors.centerIn: parent
                    name: root.copied ? "check" : "copy"
                    width: 11
                    height: 11
                    color: root.copied ? root.accentColor : root.headerTextColor
                }
            }

            background: Rectangle {
                radius: 4
                color: copyButton.hovered || root.copied ? root.hoverColor : "transparent"
            }

            Behavior on opacity {
                NumberAnimation {
                    duration: 90
                }
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: root.hairlineColor
            opacity: root.compact ? 0 : 1
        }
    }

    Flickable {
        id: codeViewport

        anchors.left: parent.left
        anchors.right: parent.right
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
            x: 12; y: 8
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

    Item {
        id: bottomPad

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: codeViewport.bottom
        height: compact ? 6 : 10
    }

    Timer {
        id: copiedTimer

        interval: 1400
        repeat: false
        onTriggered: root.copied = false
    }
}
