import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: timeline
    required property var theme
    property var steps: []
    property bool running: false
    property string state: "done"
    property string duration: ""
    property string statusText: ""
    property Flickable outerScroll: null
    property bool expanded: running
    readonly property color secondary: theme.darkTheme ? "#a0a0a0" : "#737983"
    readonly property color failure: theme.darkTheme ? "#e69095" : "#b33e48"
    spacing: 8
    function routeWheel(event, first) {
        let delta = event.pixelDelta.y
        if (!delta) delta = event.angleDelta.y / 120 * Qt.styleHints.wheelScrollLines * 20
        if (!delta) { event.accepted = false; return }
        const candidates = first === traceScroll.contentItem
            ? [first, outerScroll] : [first, traceScroll.contentItem, outerScroll]
        for (const flick of candidates) {
            if (!flick) continue
            const minimum = flick.originY
            const maximum = minimum + Math.max(0, flick.contentHeight - flick.height)
            const next = Math.max(minimum, Math.min(maximum, flick.contentY - delta))
            if (Math.abs(next - flick.contentY) < 0.5) continue
            flick.cancelFlick()
            flick.contentY = next
            if (flick === traceScroll.contentItem)
                traceScroll.followTail = next >= maximum - 8
            event.accepted = true
            return
        }
        event.accepted = false
    }
    onRunningChanged: expanded = running
    onStepsChanged: Qt.callLater(function() {
        if (running && traceScroll.followTail && traceScroll.contentItem)
            traceScroll.contentItem.contentY = Math.max(0, traceColumn.implicitHeight - traceScroll.availableHeight)
    })

    AbstractButton {
        id: summary
        objectName: "runTimelineSummary"
        Layout.fillWidth: true
        implicitHeight: 26
        enabled: timeline.steps.length > 0
        hoverEnabled: true
        Accessible.name: text
        text: timeline.running ? qsTr("Working for %1").arg(timeline.duration)
            : !timeline.duration ? (timeline.state === "interrupted" ? qsTr("Interrupted")
                : timeline.state === "error" ? qsTr("Failed") : qsTr("Activity"))
            : timeline.state === "error" ? qsTr("Failed after %1").arg(timeline.duration)
            : timeline.state === "interrupted" ? qsTr("Interrupted after %1").arg(timeline.duration)
            : qsTr("Worked for %1").arg(timeline.duration)
        onClicked: timeline.expanded = !timeline.expanded
        contentItem: RowLayout {
            spacing: 7
            Label {
                text: summary.text
                color: timeline.state === "error" ? timeline.failure : timeline.secondary
                font.pixelSize: 11
            }
            Canvas {
                id: summaryArrow
                Layout.preferredWidth: 10
                Layout.preferredHeight: 10
                visible: summary.enabled
                onPaint: {
                    const c = getContext("2d"); c.reset()
                    c.strokeStyle = timeline.secondary; c.lineWidth = 1.2
                    c.beginPath()
                    if (timeline.expanded) { c.moveTo(2,3); c.lineTo(5,6); c.lineTo(8,3) }
                    else { c.moveTo(3,2); c.lineTo(6,5); c.lineTo(3,8) }
                    c.stroke()
                }
                Connections {
                    target: timeline
                    function onExpandedChanged() { summaryArrow.requestPaint() }
                    function onSecondaryChanged() { summaryArrow.requestPaint() }
                }
            }
            Item { Layout.fillWidth: true }
        }
        background: Rectangle {
            color: "transparent"
            border.width: summary.visualFocus ? 1 : 0
            border.color: timeline.secondary
            radius: 3
        }
    }

    ScrollView {
        id: traceScroll
        wheelEnabled: false
        WheelHandler {
            target: null
            onWheel: event => timeline.routeWheel(event, traceScroll.contentItem)
        }
        Binding {
            target: traceScroll.contentItem
            property: "boundsBehavior"
            value: Flickable.StopAtBounds
        }
        Binding {
            target: traceScroll.contentItem
            property: "boundsMovement"
            value: Flickable.StopAtBounds
        }
        property bool followTail: true
        Connections {
            target: traceScroll.contentItem
            function onMovementEnded() {
                traceScroll.followTail = target.contentY + target.height >= target.contentHeight - 8
            }
        }
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(traceColumn.implicitHeight, timeline.running ? 360 : 480)
        visible: timeline.expanded && timeline.steps.length > 0
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        contentWidth: availableWidth
        ColumnLayout {
            id: traceColumn
            width: traceScroll.availableWidth
            spacing: 6
            Repeater {
                model: timeline.steps
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 8
                    MessageIcon {
                        name: "terminal"
                        color: timeline.secondary
                        Layout.preferredWidth: 14
                        Layout.preferredHeight: 14
                    }
                    Label {
                        Layout.fillWidth: true
                        text: parent.modelData.title
                        textFormat: Text.PlainText
                        color: parent.modelData.state === "failed" ? timeline.failure : timeline.secondary
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }
                    Label {
                        visible: parent.modelData.duration > 0
                        text: qsTr("%1 ms").arg(parent.modelData.duration)
                        font.pixelSize: 11
                        color: timeline.secondary
                    }
                }
            }
        }
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        visible: !timeline.running
        color: timeline.theme.darkTheme ? "#303030" : "#e3e4e7"
    }

    RowLayout {
        id: statusRow
        Layout.fillWidth: true
        visible: timeline.running
        spacing: 7
        Item {
            id: statusSpinner
            Layout.preferredWidth: 14
            Layout.preferredHeight: 14
            Repeater {
                model: 8
                Rectangle {
                    required property int index
                    width: 2.2
                    height: 2.2
                    radius: 1.1
                    x: 5.9 + Math.cos(index * Math.PI / 4) * 5.2
                    y: 5.9 + Math.sin(index * Math.PI / 4) * 5.2
                    color: timeline.secondary
                    opacity: 0.25 + index * 0.1
                }
            }
            RotationAnimator on rotation {
                from: 0
                to: 360
                duration: 1000
                loops: Animation.Infinite
                running: statusRow.visible && timeline.visible
            }
        }
        Label {
            objectName: "runTimelineStatus"
            Layout.fillWidth: true
            text: timeline.statusText || qsTr("Thinking…")
            textFormat: Text.PlainText
            color: timeline.secondary
            font.pixelSize: 11
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
    }
}
