pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: panel
    objectName: "contextPopup"
    required property var agent
    required property var theme
    readonly property var usage: agent.contextUsage
    readonly property var last: usage.last
    readonly property bool hasLast: !!last.timestamp
    property bool previous: false
    property bool editing: false
    property string expanded: ""
    property string error: ""
    readonly property real used: previous ? last.input || 0 : usage.used
    readonly property real capacity: usage.window
    readonly property real free: Math.max(0, capacity - used - usage.reserve)
    readonly property var hues: theme.darkTheme
        ? ["#338ced", "#e76624", "#00a888", "#d28e05", "#e24d8b", "#0aac23", "#9887ef", "#eb6263"]
        : ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"]
    readonly property var rows: {
        const data = []
        let at = 0
        function add(label, value, color, names) {
            const n = Number(value || 0)
            data.push({label: label, n: n, color: color, at: at, names: names || []})
            at += n
        }
        add(qsTr("Messages"), previous ? last.conversation : usage.history, hues[0])
        const excludeSkills = !previous && last.skillToolTokens > 0
        const toolNames = excludeSkills ? (last.toolNames || []).filter(name =>
            name !== "activate_skill" && name !== "read_skill_reference") : last.toolNames
        add(qsTr("System tools"), excludeSkills ? last.tools - last.skillToolTokens : last.tools, hues[1], toolNames)
        add(qsTr("System prompt"), last.system, hues[2])
        add(qsTr("MCP tools"), last.mcp, hues[3], last.mcpNames)
        if (previous) {
            add(qsTr("Skills"), last.skills, hues[4], last.skillNames)
            add(qsTr("Tool results"), last.results, hues[5])
            add(qsTr("Memory"), last.memory, hues[6])
            add(qsTr("Knowledge"), last.knowledge, hues[7])
            if (last.other) add(qsTr("Other"), last.other, theme.muted)
        }
        add(qsTr("Output reserve"), usage.reserve, theme.muted)
        add(qsTr("Free space"), free, theme.darkTheme ? "#545456" : "#d9dce1")
        return data
    }
    function tokens(n) {
        return n < 1000 ? String(n) : (Math.round(n / 100) / 10) + "K"
    }
    function percent(n) {
        return n > 0 && n / capacity < 0.001 ? "<0.1%" : (100 * n / capacity).toFixed(1) + "%"
    }
    function stamp(ms) { return Qt.formatDateTime(new Date(ms), "yyyy-MM-dd hh:mm") }
    function windowLabel(n) {
        return n === 1048576 || n === 1000000 ? "1M" : tokens(n)
    }
    readonly property string sourceLabel: {
        switch (usage.windowSource) {
        case "manual": return qsTr("Manual override")
        case "catalog": return qsTr("Auto · provider")
        case "input": return qsTr("Auto · input limit")
        case "builtin": return qsTr("Auto · model specification")
        default: return qsTr("Unknown · reference only")
        }
    }
    function openSettings() {
        windowInput.text = usage.windowSource === "manual" ? String(capacity) : ""
        thresholdInput.text = usage.threshold > 0 ? String(usage.threshold) : ""
        policy.currentIndex = usage.threshold < 0 ? 1 : usage.threshold > 0 ? 2 : 0
        error = ""
        editing = true
    }
    onAboutToShow: { previous = false; editing = false; expanded = ""; scroll.contentY = 0 }
    onHasLastChanged: if (!hasLast) previous = false
    onPreviousChanged: expanded = ""
    onEditingChanged: scroll.contentY = 0
    padding: 16; margins: 12; focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
    background: Rectangle { radius: 12; color: panel.theme.panel; border.color: panel.theme.border }
    component Caption: Label {
        color: panel.theme.secondary; font.pixelSize: 12; textFormat: Text.PlainText
        wrapMode: Text.Wrap; Layout.fillWidth: true; Layout.minimumWidth: 0
    }
    component Divider: Rectangle { Layout.fillWidth: true; height: 1; color: panel.theme.divider }
    component Choice: AbstractButton {
        id: option
        implicitHeight: 27; implicitWidth: title.implicitWidth + 16; hoverEnabled: true
        opacity: enabled ? 1 : 0.5
        contentItem: Label {
            id: title
            text: option.text; textFormat: Text.PlainText; font.pixelSize: 12
            color: option.checked ? panel.theme.foreground : panel.theme.secondary
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            color: option.checked ? panel.theme.selected : option.hovered ? panel.theme.hover : "transparent"
            radius: 6; border.width: option.visualFocus ? 1 : 0; border.color: panel.theme.accent
        }
    }
    contentItem: Flickable {
        id: scroll
        implicitHeight: body.implicitHeight
        contentWidth: width; contentHeight: body.implicitHeight
        clip: true; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        ColumnLayout {
            id: body
            width: scroll.width - 4; spacing: 9
            RowLayout {
                Layout.fillWidth: true; spacing: 3
                Label {
                    Layout.fillWidth: true; text: qsTr("Context"); color: panel.theme.foreground
                    font.pixelSize: 15; font.weight: Font.DemiBold
                }
                Choice {
                    visible: !panel.editing; text: qsTr("Next turn"); checked: !panel.previous
                    onClicked: panel.previous = false
                }
                Choice {
                    objectName: "contextLastRequest"; visible: !panel.editing; text: qsTr("Last request")
                    enabled: panel.hasLast; checked: panel.previous; onClicked: panel.previous = true
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true; font.pixelSize: 13; font.weight: Font.Medium
                    text: qsTr("%1 used").arg(panel.percent(panel.used)); color: panel.theme.foreground
                }
                Caption {
                    Layout.fillWidth: false
                    text: qsTr("≈ %1 / %2").arg(panel.tokens(panel.used)).arg(panel.windowLabel(panel.capacity))
                }
            }
            Item {
                id: track
                Layout.fillWidth: true; implicitHeight: 10; clip: true
                Repeater {
                    model: panel.rows
                    delegate: Rectangle {
                        id: part
                        required property var modelData
                        x: Math.round(track.width * modelData.at / panel.capacity)
                        width: Math.max(0, Math.round(track.width * (modelData.at + modelData.n) / panel.capacity) - x)
                        visible: width > 0
                        height: 7; radius: 2; color: modelData.color
                        Rectangle {
                            anchors.right: parent.right; height: parent.height
                            width: part.width >= 5 ? 2 : 0; color: panel.theme.panel
                        }
                        HoverHandler { id: hover }
                        ToolTip.visible: hover.hovered
                        ToolTip.text: modelData.label + ": " + modelData.n + " (" + panel.percent(modelData.n) + ")"
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Caption { text: qsTr("Model window") }
                Caption {
                    objectName: "contextWindowSource"
                    Layout.fillWidth: false; horizontalAlignment: Text.AlignRight
                    text: panel.sourceLabel + " · " + panel.capacity.toLocaleString(Qt.locale(), "f", 0)
                }
            }
            RowLayout {
                visible: !panel.editing; Layout.fillWidth: true
                Caption { text: qsTr("Auto-compact at") }
                Choice {
                    objectName: "contextSettings"; enabled: panel.agent.canSubmit && panel.usage.configurable
                    rightPadding: 18
                    implicitWidth: contentItem.implicitWidth + 30
                    text: panel.usage.threshold < 0 ? qsTr("Manual") : panel.usage.threshold === 0
                        ? qsTr("Auto (%1)").arg(panel.tokens(panel.usage.limit)) : panel.tokens(panel.usage.limit)
                    MessageIcon {
                        anchors.right: parent.right; anchors.rightMargin: 5; anchors.verticalCenter: parent.verticalCenter
                        name: "chevron"; rotation: 90; width: 10; height: 10; color: panel.theme.secondary
                    }
                    onClicked: panel.openSettings()
                }
            }
            ColumnLayout {
                visible: panel.editing; Layout.fillWidth: true; spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    Caption { text: qsTr("Override window (tokens)") }
                    Choice {
                        objectName: "restoreAutoWindow"; text: qsTr("Restore automatic")
                        enabled: windowInput.text.length > 0
                        onClicked: {
                            windowInput.clear()
                            const size = panel.usage.autoWindow
                            const available = size - Math.min(8192, Math.floor(size / 8), panel.usage.maxOutput || 8192)
                            if (policy.currentIndex === 2 && Number(thresholdInput.text) > available)
                                policy.currentIndex = 0
                            panel.error = ""
                        }
                    }
                }
                TextField {
                    id: windowInput; objectName: "contextWindow"; Layout.fillWidth: true
                    placeholderText: qsTr("Automatic (%1)").arg(panel.usage.autoWindow); maximumLength: 8
                    inputMethodHints: Qt.ImhDigitsOnly; validator: IntValidator { bottom: 4096; top: 10000000; locale: "C" }
                    Accessible.name: qsTr("Model window")
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 2
                    Repeater {
                        model: [64000, 128000, 200000, 256000, 400000, 1048576]
                        delegate: Choice {
                            required property int modelData
                            Layout.fillWidth: true
                            text: panel.windowLabel(modelData)
                            checked: Number(windowInput.text) === modelData
                            onClicked: windowInput.text = String(modelData)
                        }
                    }
                }
                Caption { text: qsTr("Auto-compact before sending") }
                ComboBox {
                    id: policy; objectName: "contextPolicy"; Layout.fillWidth: true
                    model: [qsTr("Auto · 90% of input budget"), qsTr("Manual"), qsTr("Custom threshold")]
                    Accessible.name: qsTr("Auto-compact before sending")
                }
                TextField {
                    id: thresholdInput; objectName: "contextThreshold"; Layout.fillWidth: true
                    visible: policy.currentIndex === 2; placeholderText: qsTr("Input tokens, e.g. 64000")
                    maximumLength: 8; inputMethodHints: Qt.ImhDigitsOnly
                    validator: IntValidator { bottom: 1024; top: 10000000; locale: "C" }
                    Accessible.name: qsTr("Custom threshold")
                }
                Caption { text: qsTr("A lower threshold summarizes earlier. Output reserve follows the model limit, up to 8,192 tokens.") }
                Caption { visible: !!panel.error; text: panel.error; color: panel.theme.darkTheme ? "#ff9999" : "#b52f32" }
                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    AgentButton { text: qsTr("Cancel"); onClicked: panel.editing = false }
                    AgentButton {
                        objectName: "saveContextSettings"; text: qsTr("Save"); filled: true
                        enabled: panel.agent.canSubmit
                        onClicked: {
                            const window = Number(windowInput.text)
                            const threshold = policy.currentIndex === 2 ? Number(thresholdInput.text) : -policy.currentIndex
                            const size = window || panel.usage.autoWindow
                            if ((windowInput.text && (!windowInput.acceptableInput || !Number.isInteger(window)))
                                || (policy.currentIndex === 2 && (!thresholdInput.acceptableInput || !Number.isInteger(threshold)
                                    || threshold > size - Math.min(8192, Math.floor(size / 8), panel.usage.maxOutput || 8192)))) {
                                panel.error = qsTr("Check the window and enter a threshold from 1,024 to the available input budget.")
                            } else if (panel.agent.configureContext(window, threshold)) panel.editing = false
                            else panel.error = qsTr("Could not save context settings.")
                        }
                    }
                }
            }
            Divider { visible: !panel.editing }
            ColumnLayout {
                Layout.fillWidth: true; visible: !panel.editing; spacing: 1
                Repeater {
                    model: panel.rows
                    delegate: ColumnLayout {
                        id: entry
                        required property var modelData
                        readonly property bool expandable: modelData.names.length > 0
                        readonly property bool opened: expandable && panel.expanded === modelData.label
                        Layout.fillWidth: true; spacing: 2
                        AbstractButton {
                            id: line
                            Layout.fillWidth: true; implicitHeight: 25; hoverEnabled: true
                            focusPolicy: entry.expandable ? Qt.StrongFocus : Qt.NoFocus
                            Accessible.name: entry.modelData.label + ": " + entry.modelData.n
                            onClicked: if (entry.expandable) panel.expanded = entry.opened ? "" : entry.modelData.label
                            ToolTip.visible: hovered; ToolTip.delay: 400
                            ToolTip.text: qsTr("%1 tokens").arg(entry.modelData.n)
                            background: Rectangle {
                                radius: 4; color: line.visualFocus || line.hovered ? panel.theme.hover : "transparent"
                            }
                            contentItem: RowLayout {
                                spacing: 8
                                Rectangle { implicitWidth: 9; implicitHeight: 9; radius: 2; color: entry.modelData.color }
                                Caption {
                                    text: entry.modelData.label + (entry.expandable ? "  ·  " + entry.modelData.names.length : "")
                                    elide: Text.ElideRight; maximumLineCount: 1
                                }
                                MessageIcon {
                                    visible: entry.expandable; name: "chevron"; rotation: entry.opened ? 90 : 0
                                    color: panel.theme.secondary; Layout.preferredWidth: 10; Layout.preferredHeight: 10
                                }
                                Caption { Layout.fillWidth: false; text: panel.tokens(entry.modelData.n) }
                                Caption {
                                    Layout.preferredWidth: 61; Layout.fillWidth: false; horizontalAlignment: Text.AlignRight
                                    text: panel.percent(entry.modelData.n); color: panel.theme.foreground
                                }
                            }
                        }
                        Caption {
                            visible: entry.opened; Layout.leftMargin: 17; Layout.bottomMargin: 5
                            text: entry.opened ? entry.modelData.names.join("\n") : ""; wrapMode: Text.WrapAnywhere
                        }
                    }
                }
            }
            Caption {
                visible: !panel.editing && panel.previous && panel.last.actual > 0
                text: qsTr("Provider reported %1 input tokens.").arg(panel.last.actual)
            }
            Caption {
                visible: !panel.editing
                text: panel.previous ? qsTr("Request at %1. Estimates exclude image pixels.").arg(panel.stamp(panel.last.timestamp || 0))
                    : qsTr("Completed history and the last system prompt and tools. Draft not included.")
            }
            Divider { visible: !panel.editing }
            RowLayout {
                Layout.fillWidth: true; visible: !panel.editing
                Caption {
                    text: panel.usage.compacting ? qsTr("Compacting context…")
                        : !panel.usage.supported ? qsTr("Connect a model to compact.")
                        : !panel.usage.compactable ? qsTr("Needs two completed turns since the last summary.")
                        : panel.usage.limit > 0 && panel.usage.used >= panel.usage.limit ? qsTr("Will compact before sending.")
                        : qsTr("Keeps your chat and the latest turn intact.")
                }
                AgentButton {
                    objectName: "compactSession"; filled: true
                    text: panel.usage.compacting ? qsTr("Stop") : qsTr("Compact session")
                    enabled: panel.usage.compacting || (panel.usage.supported && panel.usage.compactable && panel.agent.canSubmit)
                    onClicked: panel.usage.compacting ? panel.agent.cancel() : panel.agent.compactSession()
                }
            }
            Caption {
                visible: !panel.editing && panel.usage.count > 0
                text: qsTr("Last summary: %1 · %2 → %3 tokens (%4 total)").arg(panel.stamp(panel.usage.timestamp))
                    .arg(panel.tokens(panel.usage.before)).arg(panel.tokens(panel.usage.after)).arg(panel.usage.count)
            }
            Caption { visible: panel.usage.supported; text: qsTr("Summaries use the selected model and may incur charges.") }
        }
    }
}
