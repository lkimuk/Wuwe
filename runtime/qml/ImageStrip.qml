import QtQuick
import QtQuick.Controls

ListView {
    id: strip
    required property var agent
    property bool draft: false
    readonly property int side: draft ? 64 : 94
    orientation: ListView.Horizontal
    implicitHeight: count ? side + 4 : 0
    implicitWidth: count ? count * (side + spacing) - spacing : 0
    spacing: 8
    clip: true
    visible: count > 0
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
    onCountChanged: if (draft && count) Qt.callLater(positionViewAtEnd)
    delegate: AbstractButton {
        id: thumb
        required property string modelData
        required property int index
        width: strip.side; height: strip.side
        hoverEnabled: true
        Accessible.name: qsTr("Preview image %1").arg(index + 1)
        background: Rectangle {
            radius: 9; color: thumb.palette.button
            border.color: thumb.hovered || thumb.visualFocus ? thumb.palette.highlight : thumb.palette.mid
        }
        contentItem: Image {
            id: picture
            source: strip.agent.imageUrl(thumb.modelData)
            fillMode: Image.PreserveAspectFit
            sourceSize: Qt.size(192, 192)
            asynchronous: !strip.draft
            Label { anchors.centerIn: parent; visible: picture.status === Image.Error; text: qsTr("Missing") }
        }
        onClicked: { full.source = picture.source; preview.open() }
        AbstractButton {
            anchors { top: parent.top; right: parent.right; margins: 2 }
            visible: strip.draft
            width: 20; height: 20
            Accessible.name: qsTr("Remove image")
            background: Rectangle { color: "#cc181818"; radius: 10 }
            contentItem: Label { text: "×"; color: "white"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            onClicked: strip.agent.discardImage(thumb.index)
        }
    }
    Popup {
        id: preview
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: strip.Window.width * 0.85; height: strip.Window.height * 0.82
        modal: true; padding: 10
        background: Rectangle { radius: 14; color: "#202022" }
        onClosed: full.source = ""
        contentItem: Image {
            id: full
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            TapHandler { onTapped: preview.close() }
            AgentButton {
                anchors.right: parent.right
                symbol: "close"; text: qsTr("Close"); filled: true; round: true
                onClicked: preview.close()
            }
        }
    }
}
