pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Keep the text editor focused: the same keystrokes filter the menu and edit the draft.
Item {
    id: menu
    objectName: "skillSuggestions"
    required property TextArea editor
    required property bool dark
    required property var skills
    required property var actions
    signal choose(string command)
    signal invoke(var action)

    readonly property color surface: dark ? "#303030" : "#ffffff"
    readonly property color line: dark ? "#464646" : "#dedee2"
    readonly property color ink: dark ? "#ededed" : "#202124"
    readonly property color muted: dark ? "#b1b1b1" : "#646a74"
    readonly property color selection: dark ? "#4b4b4b" : "#eceef1"
    readonly property int rowHeight: 28
    readonly property int headerHeight: 28
    readonly property real room: Math.max(0, parent.y - 14)
    readonly property string input: editor.text
    readonly property bool filtering: input.length > 1
    readonly property bool active: editor.activeFocus && !dismissed && /^\/[^\s/\\]*$/.test(input)
    property bool dismissed: false
    property bool inspecting: false
    property string page: ""
    readonly property var current: rows[list.currentIndex]
    readonly property string heading: page === "commands" ? qsTr("All commands")
        : page === "skills" ? qsTr("All Skills") : filtering ? qsTr("Results")
        : rows[0]?.command ? qsTr("Skills") : qsTr("Commands")
    readonly property var rows: {
        if (!active) return []
        const available = actions.filter(a => a.available !== false)
        const enabled = skills ? skills.items.filter(s => s.enabled) : []
        if (page === "commands") return available
        if (page === "skills") return enabled
        if (filtering) {
            const q = input.slice(1).toLowerCase()
            const prefix = enabled.filter(s => s.command.startsWith(q))
            const named = enabled.filter(s => !s.command.startsWith(q) &&
                (s.command.includes(q) || s.name.toLowerCase().includes(q)))
            const matches = available.filter(a => a.key.includes(q) || a.label.toLowerCase().includes(q))
            return prefix.concat(matches, named)
        }
        // Keep both drill-down rows reachable without scrolling in short windows.
        const slots = Math.floor((room - headerHeight - 12 - 16) / rowHeight)
        const quick = available.filter(a => a.value !== undefined).slice(0, Math.max(0, slots - 3))
        const result = enabled.slice(0, Math.max(1, Math.min(3, slots - quick.length - 2)))
        if (enabled.length > result.length) result.push({ page: "skills", label: qsTr("All Skills") })
        if (result.length && quick.length) quick[0] = Object.assign({}, quick[0], { divider: true })
        result.push(...quick)
        if (available.length > quick.length)
            result.push({ page: "commands", label: qsTr("All commands"), divider: result.length > 0 })
        return result
    }
    readonly property int dividers: rows.filter(r => r.divider).length
    visible: active && rows.length > 0
    x: 14; y: -height - 6
    width: Math.min(264, parent.width - x)
    height: Math.min(room, headerHeight + 12 + rows.length * rowHeight + dividers * 8)
    onInputChanged: { dismissed = false; page = "" }
    onActiveChanged: if (!active) {
        page = ""
        pointer.last = Qt.point(-1, -1)
    }
    onRowsChanged: {
        inspecting = false
        list.currentIndex = rows.length ? 0 : -1
        list.positionViewAtBeginning()
    }
    function back() {
        const previous = page
        page = ""
        const index = rows.findIndex(r => r.page === previous)
        if (index >= 0) list.currentIndex = index
    }
    function activate(row) {
        if (!row) return
        if (row.page) page = row.page
        else if (row.command) choose(row.command)
        else invoke(row)
    }
    function handleKey(event) {
        if ((event.modifiers & ~Qt.KeypadModifier) !== 0) return false
        switch (event.key) {
        case Qt.Key_Escape:
            if (page) back()
            else dismissed = true
            break
        case Qt.Key_Left:
            if (!page) return false
            back()
            break
        case Qt.Key_Right:
            if (!current || !current.page) return false
            activate(current)
            break
        case Qt.Key_Up:
        case Qt.Key_Down:
            if (event.key === Qt.Key_Up) list.decrementCurrentIndex()
            else list.incrementCurrentIndex()
            inspecting = true
            break
        case Qt.Key_Tab:
        case Qt.Key_Return:
        case Qt.Key_Enter:
            if (!event.isAutoRepeat) activate(current)
            break
        default: return false
        }
        return true
    }

    TapHandler {
        parent: menu.Window.window ? menu.Window.window.contentItem : menu
        enabled: menu.visible
        onPressedChanged: {
            if (!pressed) return
            const pos = menu.mapFromItem(parent, point.position)
            if (!menu.contains(pos) && !menu.editor.contains(menu.editor.mapFromItem(parent, point.position)))
                menu.dismissed = true
        }
    }
    component Panel: Rectangle {
        color: menu.surface; border.color: menu.line; radius: 12
        Rectangle {
            z: -1; x: -1; y: 3; width: parent.width + 2; height: parent.height
            radius: parent.radius + 1; color: menu.dark ? "#36000000" : "#13000000"
        }
    }
    Panel {
        anchors.fill: parent
        // Do not activate links or message actions beneath the menu's padding.
        MouseArea { anchors.fill: parent }
    }
    AbstractButton {
        id: headingButton
        objectName: "slashMenuHeader"
        x: 6; y: 6; width: menu.width - 12; height: menu.headerHeight
        focusPolicy: Qt.NoFocus; hoverEnabled: true
        enabled: !!menu.page
        Accessible.name: menu.page ? qsTr("Back") : menu.heading
        onClicked: menu.back()
        horizontalPadding: 10; verticalPadding: 0
        background: Rectangle { radius: 7; color: headingButton.hovered && headingButton.enabled ? menu.selection : "transparent" }
        contentItem: RowLayout {
            spacing: 7
            MessageIcon {
                visible: !!menu.page; name: "chevron"; color: menu.muted; rotation: 180
                Layout.preferredWidth: 10; Layout.preferredHeight: 10
            }
            Label {
                Layout.fillWidth: true; text: menu.heading; color: menu.muted
                font.pixelSize: 13; font.weight: Font.Medium
            }
        }
    }
    ListView {
        id: list
        objectName: "slashOptions"
        anchors { top: headingButton.bottom; bottom: parent.bottom; left: parent.left; right: parent.right
                  leftMargin: 6; rightMargin: 6; bottomMargin: 6 }
        clip: true; boundsBehavior: Flickable.StopAtBounds
        model: menu.rows; keyNavigationWraps: true; highlightMoveDuration: 0
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded; width: 5 }
        // Filtering recreates every delegate under the cursor. Only actual pointer
        // motion should override the keyboard selection, not the new row's hover.
        HoverHandler {
            id: pointer
            property point last: Qt.point(-1, -1)
            onPointChanged: {
                if (point.scenePosition === last) return
                last = point.scenePosition
                const pos = list.mapFromItem(null, last)
                if (!list.contains(pos)) return
                const row = list.indexAt(pos.x, pos.y + list.contentY)
                if (row < 0) return
                list.currentIndex = row
                menu.inspecting = true
            }
        }
        delegate: Item {
            id: entry
            required property var modelData
            required property int index
            width: list.width; height: menu.rowHeight + (modelData.divider ? 8 : 0)
            Rectangle {
                visible: !!entry.modelData.divider
                x: 9; y: 3; height: 1; width: parent.width - 18; color: menu.line
            }
            ItemDelegate {
                id: option
                objectName: "slashOption-" + (entry.modelData.command || entry.modelData.page || entry.modelData.key)
                anchors.bottom: parent.bottom; width: parent.width; height: menu.rowHeight
                focusPolicy: Qt.NoFocus; hoverEnabled: true
                horizontalPadding: 10; verticalPadding: 0
                highlighted: list.currentIndex === entry.index
                text: entry.modelData.command || entry.modelData.label
                Accessible.name: text
                Accessible.description: entry.modelData.description || entry.modelData.value || ""
                onClicked: menu.activate(entry.modelData)
                background: Rectangle { radius: 7; color: option.highlighted ? menu.selection : "transparent" }
                contentItem: RowLayout {
                    spacing: 8
                    Label {
                        text: option.text; textFormat: Text.PlainText; elide: Text.ElideRight
                        Layout.fillWidth: true; Layout.minimumWidth: 0
                        color: entry.modelData.page && !option.highlighted ? menu.muted : menu.ink
                        font.pixelSize: 14; font.weight: Font.Medium
                    }
                    Label {
                        text: entry.modelData.value || entry.modelData.shortcut || ""
                        visible: !!text; textFormat: Text.PlainText; elide: Text.ElideMiddle
                        Layout.maximumWidth: option.width * 0.51; color: menu.muted; font.pixelSize: 12
                    }
                    MessageIcon {
                        visible: !!entry.modelData.page || entry.modelData.value !== undefined
                        Layout.preferredWidth: 11; Layout.preferredHeight: 11
                        name: "chevron"; color: menu.muted
                    }
                }
            }
        }
    }
    Panel {
        id: preview
        objectName: "slashDescription"
        readonly property real offset: list.currentItem ? list.currentItem.y - list.contentY : 0
        visible: menu.visible && menu.inspecting && !!menu.current?.command && !!list.currentItem
                 && offset >= 0 && offset < list.height && width >= 148
        x: menu.width + 5
        y: Math.max(menu.height - menu.room, Math.min(list.y + offset, menu.height - height))
        radius: 8
        MouseArea { anchors.fill: parent }
        width: Math.min(248, menu.parent.width - menu.x - x)
        height: info.implicitHeight + 18
        Column {
            id: info
            x: 11; y: 9; width: parent.width - 22; spacing: 4
            Label {
                width: parent.width; color: menu.ink; font.pixelSize: 13; font.weight: Font.DemiBold
                textFormat: Text.PlainText; elide: Text.ElideRight; text: menu.current?.name || ""
            }
            Label {
                width: parent.width; color: menu.dark ? "#d5d5d5" : "#454852"; font.pixelSize: 13
                wrapMode: Text.Wrap; textFormat: Text.PlainText; elide: Text.ElideRight
                maximumLineCount: Math.max(1, Math.min(6, Math.floor((menu.room - 46) / 20)))
                text: menu.current?.description || ""
            }
        }
    }
}
