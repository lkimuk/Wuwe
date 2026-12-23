import QtQuick

// Conversation rows have very different heights. Keep their measured geometry
// instead of ListView's changing average-height estimate for offscreen rows.
Flickable {
    id: root
    property alias model: messages.model
    property alias delegate: messages.delegate
    property Component header
    property Component footer
    property real spacing: 16
    property int currentIndex: -1
    readonly property int count: messages.count
    property int delegateRevision: 0
    readonly property var messageItems: {
        const revision = delegateRevision
        const items = []
        for (let i = 0; i < messages.count; ++i) {
            const item = messages.itemAt(i)
            if (item) items.push(item)
        }
        return items
    }
    readonly property bool layoutPending: {
        for (let i = 0; i < messageItems.length; ++i)
            if (messageItems[i].messageLayoutPending === true) return true
        return messageItems.length !== count
    }
    contentWidth: width
    contentHeight: top.height + rows.height + bottom.height
    flickableDirection: Flickable.VerticalFlick
    boundsBehavior: Flickable.StopAtBounds

    function itemAtIndex(index) { return messages.itemAt(index) }
    function indexAt(x, y) {
        for (let i = 0; i < count; ++i) {
            const item = itemAtIndex(i)
            if (item && y >= rows.y + item.y && y < rows.y + item.y + item.height) return i
        }
        return -1
    }
    function positionViewAtIndex(index, mode) {
        const item = itemAtIndex(index)
        if (item) contentY = Math.max(0, Math.min(rows.y + item.y, contentHeight - height))
    }
    function positionViewAtEnd() { contentY = Math.max(0, contentHeight - height) }
    function forceLayout() { rows.forceLayout() }

    Loader { id: top; width: root.width; sourceComponent: root.header }
    Column {
        id: rows
        y: top.height
        width: root.width
        spacing: root.spacing
        Repeater {
            id: messages
            // itemAdded/itemRemoved can occur after countChanged.
            onItemAdded: root.delegateRevision++
            onItemRemoved: root.delegateRevision++
        }
    }
    Loader { id: bottom; y: rows.y + rows.height; width: root.width; sourceComponent: root.footer }
}
