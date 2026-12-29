pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    objectName: "agentTaskPlan"
    required property var theme
    required property var plan
    required property bool running
    required property string runStatus
    readonly property var steps: plan ? plan.steps : []
    readonly property int completed: steps.filter(s => s.status === "completed").length
    readonly property color secondary: theme.darkTheme ? "#acacb0" : "#616975"
    readonly property color trouble: theme.darkTheme ? "#e69095" : "#b33e48"
    // Keep the default reactive: live snapshots and the terminal answer can
    // arrive in the same poll, in either property binding order.
    property var expansionOverride: null
    readonly property bool expanded: expansionOverride === null ? running || completed < steps.length : expansionOverride
    function resetExpansion() { expansionOverride = null }
    onRunningChanged: resetExpansion()
    onVisibleChanged: resetExpansion()
    implicitHeight: body.implicitHeight + (expanded ? 21 : 10)
    radius: 10
    color: "transparent"
    border.color: summary.visualFocus ? theme.accentColor : theme.borderColor

    ColumnLayout {
        id: body
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 13
        y: 5
        spacing: 8
        AbstractButton {
            id: summary
            objectName: "taskPlanSummary"
            Layout.fillWidth: true
            implicitHeight: Math.max(32, contentItem.implicitHeight + 10)
            text: root.plan ? root.plan.goal : ""
            Accessible.name: qsTr("Task plan: %1. %2 of %3 completed.").arg(text).arg(root.completed).arg(root.steps.length)
            Accessible.description: root.expanded ? qsTr("Collapse plan") : qsTr("Expand plan")
            onClicked: root.expansionOverride = !root.expanded
            background: Item {}
            contentItem: RowLayout {
                spacing: 10
                Label {
                    Layout.fillWidth: true
                    text: summary.text
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: root.theme.primaryTextColor
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }
                Label {
                    text: root.completed + " / " + root.steps.length
                    font.pixelSize: 12
                    color: root.secondary
                }
                MessageIcon {
                    name: "chevron"
                    color: summary.hovered ? root.theme.primaryTextColor : root.secondary
                    rotation: root.expanded ? 90 : 0
                    Layout.preferredWidth: 12
                    Layout.preferredHeight: 12
                }
            }
        }
        Repeater {
            model: root.expanded ? root.steps.length : 0
            delegate: RowLayout {
                id: row
                required property int index
                readonly property var step: root.steps[index] || ({})
                readonly property string status: {
                    if (step.status !== "running") return step.status || "pending"
                    if (root.runStatus === "cancelled" || root.runStatus === "interrupted") return "stopped"
                    if (root.runStatus === "failed" || root.runStatus === "timed_out") return "failed"
                    if (!root.running) return "unfinished"
                    if (root.runStatus === "waiting_for_approval" || root.runStatus === "waiting_for_input") return "waiting"
                    return "running"
                }
                readonly property bool current: status === "running" || status === "waiting"
                readonly property bool error: status === "blocked" || status === "failed"
                readonly property string description: {
                    switch (status) {
                    case "completed": return qsTr("Completed")
                    case "running": return qsTr("In progress")
                    case "waiting": return qsTr("Waiting")
                    case "blocked": return qsTr("Blocked")
                    case "failed": return qsTr("Failed")
                    case "skipped": return qsTr("Skipped")
                    case "stopped": return qsTr("Stopped")
                    case "unfinished": return qsTr("Unfinished")
                    default: return qsTr("Pending")
                    }
                }
                objectName: "taskPlanStep" + index
                Layout.fillWidth: true
                spacing: 9
                Rectangle {
                    Layout.preferredWidth: 14
                    Layout.preferredHeight: 14
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: 2
                    radius: 7
                    color: row.status === "completed" ? root.secondary : "transparent"
                    border.color: row.current ? root.theme.accentColor : row.error ? root.trouble : root.secondary
                    border.width: row.current ? 2 : 1
                    MessageIcon {
                        anchors.centerIn: parent
                        width: 10; height: 10
                        visible: row.status === "completed" || row.current || row.error
                        name: row.error ? "close" : row.current ? "dot" : "check"
                        color: row.error ? root.trouble : row.current ? root.theme.accentColor : root.theme.darkTheme ? "#141414" : "#ffffff"
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: row.step.title || ""
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    Accessible.name: row.description + ": " + text
                    font.pixelSize: 13
                    font.weight: row.current ? Font.DemiBold : Font.Normal
                    font.strikeout: row.status === "completed"
                    color: row.current ? root.theme.primaryTextColor : root.secondary
                }
                Label {
                    visible: row.status !== "pending" && row.status !== "completed" && row.status !== "running"
                    text: row.description
                    font.pixelSize: 11
                    color: row.error ? root.trouble : root.secondary
                }
            }
        }
    }
}
