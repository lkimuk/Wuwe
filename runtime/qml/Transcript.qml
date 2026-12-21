import QtQuick
import QtQuick.Controls

ListView {
    id: list
    required property bool dark
    clip: true
    spacing: 22
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { }
    onModelChanged: Qt.callLater(function() { list.positionViewAtEnd() })
    delegate: Item {
        id: line
        required property var modelData
        readonly property bool user: modelData.role === "user"
        readonly property bool assistant: modelData.role === "assistant"
        width: ListView.view.width
        height: bubble.height + 4
        Rectangle {
            id: bubble
            x: line.user ? line.width - width - 12 : 0
            width: line.user ? Math.min(line.width * 0.84, message.implicitWidth + 32) : line.width - 14
            height: message.contentHeight + (line.user ? 22 : 6)
            radius: 15
            color: line.user ? (list.dark ? "#2b2b2d" : "#edf3ff") : "transparent"
            TextEdit {
                id: message
                anchors.centerIn: parent
                width: parent.width - (line.user ? 30 : 0)
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                text: line.modelData.content
                textFormat: TextEdit.PlainText
                color: line.user || line.assistant ? palette.windowText : palette.placeholderText
                font.pixelSize: line.user || line.assistant ? 15 : 13
            }
        }
    }
}
