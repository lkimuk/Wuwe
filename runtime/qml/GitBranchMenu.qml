pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: menu
    objectName: "gitBranchMenu"
    required property var agent
    required property var clipboard
    required property bool dark
    signal copied()
    signal drafted()
    readonly property color surface: dark ? "#303030" : "#ffffff"
    readonly property color line: dark ? "#454545" : "#dedee2"
    readonly property color ink: dark ? "#ededed" : "#202124"
    readonly property color muted: dark ? "#b0b0b0" : "#626875"
    readonly property color hover: dark ? "#484848" : "#edf0f5"
    readonly property color accent: dark ? "#62a6fb" : "#2168c4"
    readonly property bool detached: agent.gitBranch.startsWith("HEAD · ")
    property var branches: []
    property bool loading: false
    property bool failed: false
    readonly property var matches: {
        const needle = search.text.trim().toLowerCase()
        return needle ? branches.filter(name => name.toLowerCase().includes(needle)) : branches
    }
    // Keep both levels on screen, including at the minimum window width.
    readonly property real windowWidth: parent && parent.Window.window ? parent.Window.window.width : 0
    readonly property real anchorX: visible && parent ? parent.mapToItem(null, 0, 0).x : 0
    readonly property bool openLeft: anchorX + width + picker.width + 10 > windowWidth && anchorX >= picker.width + 10
    width: 236; padding: 6; margins: 8
    x: openLeft ? 0 : Math.min(0, windowWidth - anchorX - width - picker.width - 10)
    y: -height - 5
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
    background: Panel {}
    onOpened: switchAction.forceActiveFocus(Qt.PopupFocusReason)
    onAboutToHide: { hoverDelay.stop(); picker.close() }
    onClosed: { branches = []; search.clear() }

    function showBranches() {
        hoverDelay.stop()
        if (!visible || !switchAction.enabled || picker.visible) return
        branches = []
        search.clear()
        failed = false
        loading = true
        picker.open()
        agent.loadGitBranches()
    }
    function choose(name) {
        if (!picker.visible || !agent.canSubmit || !name || loading) return
        if (name === agent.gitBranch) { close(); return }
        if (agent.draftBranchSwitch(name)) {
            close()
            drafted()
        }
    }
    Connections {
        target: menu.agent
        function onActiveSessionChanged() { menu.close() }
        function onGitBranchesReady(names, ok) {
            if (!menu.visible || !picker.visible) return
            menu.failed = !ok
            menu.loading = false
            menu.branches = names
        }
    }
    Timer {
        id: hoverDelay
        interval: 150
        onTriggered: if (switchAction.hovered) menu.showBranches()
    }
    component Panel: Rectangle {
        radius: 12; color: menu.surface; border.color: menu.line
    }
    component ActionRow: ItemDelegate {
        id: row
        width: parent.width
        height: 30
        hoverEnabled: true
        horizontalPadding: 10; verticalPadding: 0
        property bool active: false
        opacity: enabled ? 1 : 0.5
        Accessible.name: text
        background: Rectangle {
            radius: 7
            color: row.active || row.hovered || row.visualFocus ? menu.hover : "transparent"
        }
        contentItem: Label {
            text: row.text; textFormat: Text.PlainText
            color: menu.ink; font.pixelSize: 13; verticalAlignment: Text.AlignVCenter
        }
    }
    contentItem: Column {
        ActionRow {
            id: switchAction
            objectName: "switchGitBranch"
            text: qsTr("Switch branch")
            enabled: menu.agent.canSubmit
            active: picker.visible
            Accessible.description: qsTr("Draft a switch request")
            onEnabledChanged: if (!enabled) picker.close()
            onHoveredChanged: if (hovered && !picker.visible) hoverDelay.restart()
            onClicked: menu.showBranches()
            Keys.onRightPressed: menu.showBranches()
            Keys.onReturnPressed: menu.showBranches()
            KeyNavigation.down: copyAction
            contentItem: RowLayout {
                spacing: 8
                Label { Layout.fillWidth: true; text: switchAction.text; color: menu.ink; font.pixelSize: 13 }
                Label { text: qsTr("Ask Agent"); color: menu.muted; font.pixelSize: 12 }
                MessageIcon { name: "chevron"; color: menu.muted; Layout.preferredWidth: 11; Layout.preferredHeight: 11 }
            }
        }
        ActionRow {
            id: copyAction
            objectName: "copyGitBranch"
            text: menu.detached ? qsTr("Copy commit ID") : qsTr("Copy branch name")
            enabled: !!menu.clipboard
            onHoveredChanged: if (hovered) { hoverDelay.stop(); picker.close() }
            Keys.onReturnPressed: clicked()
            onClicked: {
                const name = menu.agent.gitBranch
                if (!name || !menu.clipboard) return
                menu.clipboard.copyTextToClipboard(menu.detached ? name.slice(7) : name)
                menu.close()
                menu.copied()
            }
        }
    }
    Popup {
        id: picker
        objectName: "gitBranchPicker"
        parent: switchAction
        width: 320; padding: 6; margins: 8
        height: 54 + Math.min(256, Math.max(34, list.contentHeight))
        x: menu.openLeft ? -width - 7 : switchAction.width + 7
        y: switchAction.height - height + 6
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        background: Panel {}
        onOpened: search.forceActiveFocus(Qt.PopupFocusReason)
        onClosed: if (menu.visible) switchAction.forceActiveFocus(Qt.PopupFocusReason)
        contentItem: Item {
            TextField {
                id: search
                objectName: "gitBranchSearch"
                width: parent.width; height: 34; leftPadding: 10; rightPadding: 10
                placeholderText: qsTr("Search branches…")
                Accessible.name: placeholderText
                color: menu.ink; placeholderTextColor: menu.muted; font.pixelSize: 13
                background: null
                onAccepted: if (!inputMethodComposing) menu.choose(menu.matches[list.currentIndex])
                Keys.onDownPressed: list.incrementCurrentIndex()
                Keys.onUpPressed: list.decrementCurrentIndex()
                Keys.onLeftPressed: event => {
                    if (!length && !inputMethodComposing) picker.close()
                    else event.accepted = false
                }
            }
            Rectangle { y: search.height; x: -5; width: parent.width + 10; height: 1; color: menu.line }
            ListView {
                id: list
                objectName: "gitBranchList"
                anchors { top: search.bottom; topMargin: 5; bottom: parent.bottom; left: parent.left; right: parent.right }
                clip: true; boundsBehavior: Flickable.StopAtBounds
                model: menu.matches
                onModelChanged: currentIndex = count ? 0 : -1
                highlightMoveDuration: 0
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    id: entry
                    required property string modelData
                    required property int index
                    objectName: "gitBranchOption_" + index
                    readonly property bool chosen: modelData === menu.agent.gitBranch
                    width: list.width; height: Math.max(30, caption.implicitHeight + 9)
                    horizontalPadding: 10; verticalPadding: 0; hoverEnabled: true
                    Accessible.name: modelData
                    Accessible.description: chosen ? qsTr("Current branch") : qsTr("Draft a switch request")
                    onClicked: menu.choose(modelData)
                    background: Rectangle {
                        radius: 6
                        color: entry.hovered || (list.currentIndex === entry.index && (search.length || list.currentIndex > 0))
                               ? menu.hover : "transparent"
                    }
                    contentItem: RowLayout {
                        spacing: 10
                        Label {
                            id: caption
                            Layout.fillWidth: true; Layout.minimumWidth: 0
                            text: entry.modelData; textFormat: Text.PlainText; wrapMode: Text.Wrap
                            color: menu.ink; font.pixelSize: 13
                        }
                        MessageIcon {
                            name: "check"; color: menu.accent; opacity: entry.chosen ? 1 : 0
                            Layout.preferredWidth: 14; Layout.preferredHeight: 14
                        }
                    }
                }
            }
            Label {
                anchors.centerIn: list
                visible: !list.count
                color: menu.muted; font.pixelSize: 13
                text: menu.loading ? qsTr("Loading branches…") : menu.failed ? qsTr("Could not read local branches")
                    : menu.branches.length ? qsTr("No matching branches") : qsTr("No local branches")
            }
        }
    }
}
