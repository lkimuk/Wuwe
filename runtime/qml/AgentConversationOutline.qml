import QtQuick
import QtQuick.Controls

Item {
    id: root
    required property var theme
    property var entries: []
    property int currentRow: 0
    property int hoveredIndex: -1
    onEntriesChanged: hoveredIndex = -1
    onVisibleChanged: if (!visible) hoveredIndex = -1
    signal jumpRequested(int row)
    visible: entries.length > 0 && theme.visible
    readonly property int activeIndex: {
        for (let i = entries.length - 1; i >= 0; --i)
            if (entries[i].row <= currentRow) return i
        return 0
    }
    // Scroll the rail when there are too many turns for distinct hit targets.
    ListView {
        id: rail
        objectName: "conversationOutlineRail"
        width: parent.width
        height: Math.min(Math.max(0, parent.height - 24), count * 12)
        anchors.verticalCenter: parent.verticalCenter
        clip: true
        model: root.entries
        boundsBehavior: Flickable.StopAtBounds
        currentIndex: root.activeIndex
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: Math.min(16, height / 4)
        preferredHighlightEnd: Math.max(height * 0.75, height - 32)
        highlightMoveDuration: 0
        delegate: AbstractButton {
            id: tick
            required property var modelData
            required property int index
            objectName: "conversationOutlineTurn" + index
            width: rail.width
            height: 12
            hoverEnabled: true
            onHoveredChanged: {
                if (hovered) root.hoveredIndex = index
                else if (root.hoveredIndex === index) root.hoveredIndex = -1
            }
            Component.onDestruction: if (root.hoveredIndex === index) root.hoveredIndex = -1
            activeFocusOnTab: true
            Accessible.name: modelData.title
            onClicked: root.jumpRequested(modelData.row)
            background: Item {
                Rectangle {
                    objectName: "conversationOutlineMark" + tick.index
                    readonly property real influence: root.hoveredIndex < 0 ? 0
                        : Math.max(0, 1 - Math.abs(tick.index - root.hoveredIndex) / 4)
                    x: 6
                    anchors.verticalCenter: parent.verticalCenter
                    width: 6 + 18 * influence * influence
                    height: 1.5
                    Behavior on width { NumberAnimation { duration: 130; easing.type: Easing.OutCubic } }
                    Behavior on color { ColorAnimation { duration: 130 } }
                    radius: 0.75
                    color: tick.index === root.hoveredIndex || (root.hoveredIndex < 0 && tick.visualFocus) || tick.index === root.activeIndex
                        ? (root.theme.darkTheme ? "#dedede" : "#444444")
                        : (root.theme.darkTheme ? "#626262" : "#b1b1b1")
                }
            }
            ToolTip {
                parent: tick
                visible: tick.hovered || (root.hoveredIndex < 0 && tick.visualFocus)
                delay: 180
                timeout: -1
                x: tick.width + 6
                y: Math.max(-rail.y - tick.y + rail.contentY, Math.min((tick.height - height) / 2,
                    root.height - rail.y - tick.y + rail.contentY - height))
                width: Math.min(320, root.parent ? root.parent.width - root.width - 16 : 320)
                padding: 12
                background: Rectangle {
                    radius: 8
                    color: root.theme.darkTheme ? "#303030" : "#f4f4f4"
                    border.color: root.theme.darkTheme ? "#3c3c3c" : "#dddddd"
                }
                contentItem: Column {
                    spacing: 6
                    Text {
                        width: parent.width
                        text: tick.modelData.title
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: root.theme.primaryTextColor
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                    Text {
                        width: parent.width
                        text: tick.modelData.preview || ""
                        visible: text.length > 0
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        color: root.theme.mutedTextColor
                        wrapMode: Text.Wrap
                        maximumLineCount: 3
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
