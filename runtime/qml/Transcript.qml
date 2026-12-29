import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes

AgentMessageList {
    id: chatList
    objectName: "agentChatList"
    signal runCommand(int row, int block)
    signal rateAnswer(var entry)
    property bool terminalAvailable: false
    required property var agent
    required property real columnWidth
    required property bool darkTheme
    readonly property var clipboard: typeof windowChrome === "undefined" ? null : windowChrome
    readonly property color userBubbleColor: darkTheme ? "#2b2b2d" : "#edf3ff"
    readonly property color editSurfaceColor: darkTheme ? "#2b2b2d" : "#ffffff"
    readonly property color editSurfaceBorderColor: darkTheme ? "#444446" : "#dedee2"
    readonly property color primaryTextColor: darkTheme ? "#ededed" : "#202124"
    readonly property color mutedTextColor: darkTheme ? "#8c8c8c" : "#969ba4"
    readonly property color accentColor: darkTheme ? "#7399e6" : "#5684df"
    readonly property color borderColor: darkTheme ? "#383838" : "#dedee2"
    property int editingMessageIndex: -1
    property string editingMessageText: ""
    property int copiedMessageIndex: -1
    property bool followingTail: true
    property var turnOutline: []
    property int navigationRow: -1
    property int indexedRowCount: 0
    readonly property int outlineRow: {
        if (navigationRow >= 0) return navigationRow
        const row = indexAt(width / 2, contentY + 1)
        if (row >= 0) return row
        return Math.max(0, indexAt(width / 2, contentY + spacing + 2))
    }
    function updateOutline() {
        // Use display rows, not stored message offsets: tools collapse into the timeline.
        const turns = []
        for (let i = 0; i < rowsData.length; ++i) {
            const row = rowsData[i]
            if (row.role === "user" && !row.inputId) {
                const title = row.text.slice(0, 512).replace(/\s+/g, " ").trim()
                turns.push({row: i, title: title || qsTr("Image"), preview: ""})
            } else if (row.role === "assistant" && !row.streaming && turns.length) {
                turns[turns.length - 1].preview = row.text.slice(0, 512).replace(/\s+/g, " ").trim()
            }
        }
        indexedRowCount = rowsData.length
        turnOutline = turns
    }
    onRowsDataChanged: {
        const last = rowsData[rowsData.length - 1]
        if (!last || !last.streaming || indexedRowCount !== rowsData.length || agent.status === "submitting") updateOutline()
    }
    function jumpToTurn(row) {
        if (row < 0 || row >= count) return
        cancelFlick()
        followTailTimer.stop()
        followingTail = false
        navigationRow = row
        currentIndex = row
        positionViewAtIndex(row, ListView.Beginning)
    }
    function cancelJump() {
        navigationRow = -1
        followingTail = false
        followTailTimer.stop()
    }
    // Keep the selected turn anchored while earlier Markdown or images finish layout.
    function alignTurn() {
        if (navigationRow >= 0 && navigationRow < count)
            positionViewAtIndex(navigationRow, ListView.Beginning)
    }
    Connections {
        target: chatList.navigationRow >= 0 ? chatList.itemAtIndex(chatList.navigationRow) : null
        function onYChanged() { Qt.callLater(chatList.alignTurn) }
    }
    property double now: Date.now()
    readonly property bool canEditHistory: agent.canSubmit
    readonly property var rowsData: groupTurns(agent.messages, agent.running)
    // Keep delegate identities stable across stream deltas. Only the last answer changes.
    model: rowsData.length
    clip: true
    function groupTurns(messages, running) {
        const result = []
        let steps = [], started = 0, taskPlan = null
        for (let i = 0; i < messages.length; ++i) {
            const m = messages[i]
            if (m.role === "tool") {
                steps.push({title: m.content, state: m.state, name: m.toolName,
                            duration: m.startedAt ? Math.max(0, m.timestamp - m.startedAt) : 0})
                continue
            }
            if (m.role === "user" && !m.inputId) {
                started = m.timestamp || 0
                taskPlan = m.taskPlan && m.taskPlan.steps ? m.taskPlan : null
            }
            result.push({row: i, role: m.role, text: m.content, images: m.imageIds || [], timestamp: m.timestamp || 0,
                         taskPlan: m.role === "user" ? null : taskPlan,
                         interactionPrompt: m.interactionPrompt, inputId: m.inputId, runId: m.runId, feedbackKind: m.feedbackKind,
                         feedbackComment: m.feedbackComment, canRate: m.canRate,
                         state: m.state, streaming: !!m.streaming, started: m.startedAt || started, steps: m.inputId ? [] : steps})
            if (!m.inputId) steps = []
            if (m.role !== "user") taskPlan = null
        }
        const last = result[result.length - 1]
        if (taskPlan || steps.length || (running && last && last.role === "user"))
            result.push({row: -1, role: "assistant", text: "", timestamp: 0, streaming: running,
                         started: started, steps: steps, taskPlan: taskPlan})
        return result
    }
    Timer { interval: 1000; repeat: true; running: chatList.agent.running; onTriggered: chatList.now = Date.now() }
    Timer { id: copiedResetTimer; interval: 1500; onTriggered: chatList.copiedMessageIndex = -1 }
    Timer { id: followTailTimer; interval: 0; onTriggered: if (chatList.followingTail) chatList.positionViewAtEnd() }
    function scheduleChatFollowTail() { if (followingTail) followTailTimer.restart() }
    function alignAfterLayout() {
        if (navigationRow >= 0) Qt.callLater(alignTurn)
        else scheduleChatFollowTail()
    }
    onContentHeightChanged: alignAfterLayout()
    onHeightChanged: alignAfterLayout()
    onMovementStarted: cancelJump()
    onMovementEnded: if (navigationRow < 0) followingTail = atYEnd
    Connections {
        target: chatList.agent
        function onActiveSessionChanged() {
            chatList.cancelEditMessage()
            chatList.copiedMessageIndex = -1
            chatList.indexedRowCount = 0
            chatList.navigationRow = -1
            chatList.followingTail = true
            chatList.scheduleChatFollowTail()
        }
        function onRunningChanged() {
            if (chatList.agent.running && chatList.agent.status === "submitting") {
                chatList.cancelEditMessage()
                chatList.navigationRow = -1
                chatList.now = Date.now()
                chatList.followingTail = true
                chatList.scheduleChatFollowTail()
            }
        }
    }
    function formatMessageTime(timestamp, fallback) {
        if (!timestamp) return ""
        const date = new Date(Number(timestamp))
        if (!Number.isFinite(date.getTime())) return fallback || ""
        const now = new Date()
        const timeText = Qt.formatTime(date, "HH:mm")
        const startOfDay = value => new Date(value.getFullYear(), value.getMonth(), value.getDate())
        const dayDelta = Math.round((startOfDay(now) - startOfDay(date)) / 86400000)
        if (dayDelta === 0) return timeText
        if (dayDelta === 1) return qsTr("Yesterday") + " " + timeText
        const monday = new Date(startOfDay(now))
        monday.setDate(monday.getDate() - ((monday.getDay() + 6) % 7))
        if (date >= monday && date < startOfDay(now)) {
            const weekdays = [qsTr("Sunday"), qsTr("Monday"), qsTr("Tuesday"), qsTr("Wednesday"),
                qsTr("Thursday"), qsTr("Friday"), qsTr("Saturday")]
            return weekdays[date.getDay()] + " " + timeText
        }
        if (date.getFullYear() === now.getFullYear())
            return Qt.formatDate(date, qsTr("MMM d")) + " " + timeText
        return Qt.formatDate(date, qsTr("MMM d, yyyy")) + " " + timeText
    }
    function formatWorkedDuration(milliseconds) {
        const totalSeconds = Math.max(0, Math.floor(milliseconds / 1000))
        const minutes = Math.floor(totalSeconds / 60)
        const seconds = totalSeconds % 60
        return minutes > 0
                ? qsTr("%1m %2s").arg(minutes).arg(seconds)
                : qsTr("%1s").arg(seconds)
    }
    function beginEditMessage(index, text) {
        if (!chatList.canEditHistory) {
            return
        }
        chatList.agent.dismissPromptSuggestion()
        chatList.editingMessageIndex = index
        chatList.editingMessageText = text
    }

    function cancelEditMessage() {
        chatList.editingMessageIndex = -1
        chatList.editingMessageText = ""
    }

    function saveEditedMessage() {
        if (chatList.editingMessageIndex < 0) {
            return
        }
        const text = chatList.editingMessageText.trim()
        if (text.length === 0) {
            return
        }
        const row = chatList.editingMessageIndex
        if (!chatList.agent.editUserMessage(chatList.rowsData[row].row, text)) return
        chatList.cancelEditMessage()
        chatList.scheduleChatFollowTail()
    }
    ScrollBar.vertical: ScrollBar {
        id: chatScrollBar
        onPressedChanged: {
            if (pressed) chatList.cancelJump()
            else chatList.followingTail = chatList.atYEnd
        }

        parent: chatList
        x: Math.min(
            chatList.width - width - 12,
            Math.max(4, (chatList.width + chatList.columnWidth) / 2 + 10))
        y: 0
        height: chatList.height
        policy: chatList.contentHeight > chatList.height
                ? ScrollBar.AsNeeded
                : ScrollBar.AlwaysOff
        minimumSize: Math.min(1, 24 / Math.max(1, height))
        width: 8
        rightPadding: 2
        contentItem: Rectangle {
            implicitWidth: 5
            radius: 2.5
            color: chatList.darkTheme ? "#808080" : "#9aa6b2"
            opacity: 0.65
        }
        background: Rectangle {
            implicitWidth: 8
            radius: 4
            color: chatList.darkTheme ? "#303030" : "#dbe3ee"
            opacity: 0.18
        }
    }

    header: Item {
        width: chatList.width
        height: 10
    }
    footer: Item { height: 12 }
    delegate: Item {
        id: messageDelegate
        objectName: "agentMessage" + index
        required property int index
        readonly property var entry: chatList.rowsData[index] || ({})
        readonly property string messageText: entry.text || ""
        readonly property string visibleMessageText: messageText
        readonly property bool showMessageBody: messageText.length > 0
        readonly property bool userMessage: entry.role === "user"
        readonly property bool streaming: !!entry.streaming
        readonly property bool activeAssistantMessage: streaming && !userMessage
        readonly property bool editing: chatList.editingMessageIndex === index
        readonly property bool copied: chatList.copiedMessageIndex === index
        readonly property real maxBubbleWidth: userMessage ? Math.min(chatList.columnWidth, Math.max(220, chatList.columnWidth * 0.78)) : chatList.columnWidth
        readonly property bool messageLayoutPending: messageBody.layoutPending
        property bool messageExpanded: false
        onMessageTextChanged: if (userMessage) messageExpanded = false
        Connections {
            target: chatList.agent
            function onActiveSessionChanged() {
                messageDelegate.messageExpanded = false
                timeline.expanded = timeline.running
                if (taskPlanView.item) taskPlanView.item.resetExpansion()
            }
        }
        width: chatList.width
        height: messageColumn.implicitHeight
        ColumnLayout {
            id: messageColumn
            width: chatList.columnWidth
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 7
            Loader {
                id: taskPlanView
                Layout.fillWidth: true
                active: !!messageDelegate.entry.taskPlan
                visible: active
                sourceComponent: AgentTaskPlan {
                    theme: chatList
                    plan: messageDelegate.entry.taskPlan || null
                    running: messageDelegate.streaming
                    runStatus: running ? chatList.agent.status : (messageDelegate.entry.state || "")
                }
            }
            AgentRunTimeline {
                id: timeline
                theme: chatList
                state: dataRow.state === "cancelled" || dataRow.state === "interrupted" ? "interrupted"
                     : dataRow.state === "failed" || dataRow.state === "timed_out" ? "error" : "done"
                outerScroll: chatList
                Layout.fillWidth: true
                running: messageDelegate.streaming
                readonly property var dataRow: messageDelegate.entry
                readonly property double elapsed: dataRow.started ? Math.max(0, (running ? chatList.now : dataRow.timestamp) - dataRow.started) : 0
                steps: dataRow.steps || []
                visible: !messageDelegate.userMessage && (running || steps.length || elapsed > 0 || state !== "done")
                duration: running || (dataRow.started && dataRow.timestamp) ? chatList.formatWorkedDuration(elapsed) : ""
                statusText: chatList.agent.status === "waiting_for_input" ? qsTr("Waiting for your reply") : chatList.agent.approvalText ? qsTr("Waiting for approval") : messageDelegate.showMessageBody ? qsTr("Responding…") : qsTr("Thinking…")
            }
            Label {
                Layout.alignment: Qt.AlignRight
                Layout.maximumWidth: messageDelegate.maxBubbleWidth
                visible: !!messageDelegate.entry.interactionPrompt
                text: messageDelegate.entry.interactionPrompt || ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: chatList.mutedTextColor
                font.pixelSize: 12
            }
            ImageStrip {
                Layout.alignment: Qt.AlignRight
                Layout.maximumWidth: messageDelegate.maxBubbleWidth
                agent: chatList.agent
                model: messageDelegate.entry.images || []
            }
            Item {
                id: messageBubble

                readonly property real horizontalPadding: 30
                readonly property real collapsedHeight: collapsedMessageText.implicitHeight + 49
                readonly property color bubbleColor: messageDelegate.editing
                                                          ? chatList.editSurfaceColor
                                                          : messageDelegate.userMessage
                                                          ? chatList.userBubbleColor
                                                          : "transparent"
                readonly property bool expandable: messageDelegate.userMessage
                                                           && !messageDelegate.editing
                                                           && messageDelegate.showMessageBody
                                                           && messageBody.implicitHeight
                                                              > collapsedMessageText.implicitHeight + 2
                readonly property real expandedControlInset: expandable ? 27 : 0
                readonly property real naturalMessageHeight: messageBody.implicitHeight
                                                                 + 22
                                                                 + expandedControlInset
                readonly property real compactWidth: Math.min(
                    Math.max(44, bubbleTextMeasure.implicitWidth + horizontalPadding),
                    messageDelegate.maxBubbleWidth)
                readonly property real minimumEditWidth: Math.min(500, messageDelegate.maxBubbleWidth)
                readonly property real editWidth: Math.min(
                    messageDelegate.maxBubbleWidth,
                    Math.max(minimumEditWidth, bubbleTextMeasure.implicitWidth + horizontalPadding))

                Layout.alignment: messageDelegate.userMessage ? Qt.AlignRight : Qt.AlignLeft
                Layout.maximumWidth: messageDelegate.maxBubbleWidth
                implicitWidth: messageDelegate.streaming && !messageDelegate.userMessage
                               ? messageDelegate.maxBubbleWidth
                               : messageDelegate.editing
                                 ? editWidth
                               : messageDelegate.userMessage
                                 ? compactWidth
                                 : messageDelegate.maxBubbleWidth
                implicitHeight: (messageDelegate.editing
                                 ? editMessageInput.implicitHeight + editActionRow.implicitHeight + 30
                                 : messageDelegate.showMessageBody
                                   ? expandable && !messageDelegate.messageExpanded
                                     ? collapsedHeight
                                     : naturalMessageHeight
                                   : 0)

                clip: expandable && !messageDelegate.messageExpanded

                Rectangle {
                    anchors.fill: parent
                    radius: 8
                    color: messageBubble.bubbleColor
                    border.width: messageDelegate.editing ? 1 : 0
                    border.color: messageDelegate.editing
                                  ? chatList.editSurfaceBorderColor
                                  : messageDelegate.activeAssistantMessage
                                  ? (chatList.darkTheme ? "#4b667c" : "#9fc7e8")
                                  : chatList.borderColor
                }

                Text {
                    id: bubbleTextMeasure
                    textFormat: Text.PlainText

                    visible: false
                    text: messageDelegate.userMessage && messageDelegate.visibleMessageText.length > 0
                          ? messageDelegate.visibleMessageText
                          : ""
                    font.pixelSize: messageBody.textPixelSize
                    wrapMode: Text.NoWrap
                }

                MarkdownMessage {
                    id: messageBody
                    onLayoutReady: chatList.scheduleChatFollowTail()

                    visible: !messageDelegate.editing
                             && messageDelegate.showMessageBody
                             && (!messageBubble.expandable
                                 || messageDelegate.messageExpanded)
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.leftMargin: 15
                    anchors.rightMargin: 15
                    anchors.topMargin: 11
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: messageBubble.expandable ? 38 : 11
                    markdown: messageDelegate.visibleMessageText
                    markdownEnabled: messageDelegate.entry.role === "assistant"
                    streaming: messageDelegate.streaming
                    allowCommands: chatList.terminalAvailable && messageDelegate.entry.role === "assistant"
                                   && messageDelegate.entry.state === "completed"
                    onRunCommand: block => chatList.runCommand(messageDelegate.entry.row, block)
                    suppressRawMarkdownFallback: !messageDelegate.userMessage
                                                 && !messageDelegate.streaming
                    emptyText: ""
                    darkTheme: chatList.darkTheme
                    textColor: chatList.primaryTextColor
                    accentColor: chatList.accentColor
                    textPixelSize: 13
                    clipboardController: chatList.clipboard
                }

                Text {
                    id: collapsedMessageText
                    textFormat: Text.PlainText

                    visible: !messageDelegate.editing
                             && messageBubble.expandable
                             && !messageDelegate.messageExpanded
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.leftMargin: 15
                    anchors.rightMargin: 15
                    anchors.topMargin: 11
                    text: messageDelegate.visibleMessageText
                    color: chatList.primaryTextColor
                    font.pixelSize: 13
                    wrapMode: Text.Wrap
                    maximumLineCount: 8
                    elide: Text.ElideNone
                    renderType: Text.NativeRendering
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 35
                    color: messageBubble.bubbleColor
                    visible: messageBubble.expandable && !messageDelegate.editing
                    z: 1
                }

                AbstractButton {
                    id: messageExpansionButton

                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.rightMargin: 10
                    anchors.bottomMargin: 9
                    width: 30
                    height: 20
                    padding: 0
                    hoverEnabled: true
                    visible: messageBubble.expandable && !messageDelegate.editing
                    z: 2

                    readonly property string actionText: messageDelegate.messageExpanded
                                                                 ? qsTr("Collapse message")
                                                                 : qsTr("Expand message")

                    Accessible.name: actionText
                    ToolTip.text: actionText
                    ToolTip.visible: hovered
                    ToolTip.delay: 400

                    background: Rectangle {
                        radius: height / 2
                        color: messageExpansionButton.down
                               ? (chatList.darkTheme ? "#252527" : "#d9d9de")
                               : messageExpansionButton.hovered
                                 ? (chatList.darkTheme ? "#3b3b3e" : "#e0e0e5")
                                 : (chatList.darkTheme ? "#353538" : "#e7e7eb")
                        border.width: 1
                        border.color: chatList.darkTheme ? "#454548" : "#d5d5da"
                    }

                    contentItem: Item {
                        Shape {
                            anchors.centerIn: parent
                            width: 10
                            height: 6
                            antialiasing: true

                            ShapePath {
                                strokeColor: chatList.darkTheme ? "#b9b9bd" : "#5f5f66"
                                strokeWidth: 1
                                fillColor: "transparent"
                                capStyle: ShapePath.RoundCap
                                joinStyle: ShapePath.RoundJoin
                                startX: 1
                                startY: messageDelegate.messageExpanded ? 5 : 1

                                PathLine {
                                    x: 5
                                    y: messageDelegate.messageExpanded ? 1 : 5
                                }

                                PathLine {
                                    x: 9
                                    y: messageDelegate.messageExpanded ? 5 : 1
                                }
                            }
                        }
                    }

                    onClicked: messageDelegate.messageExpanded = !messageDelegate.messageExpanded
                }

                TextArea {
                    id: editMessageInput

                    visible: messageDelegate.editing
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.leftMargin: 15
                    anchors.rightMargin: 15
                    anchors.topMargin: 11
                    anchors.bottom: editActionRow.top
                    anchors.bottomMargin: 7
                    text: chatList.editingMessageText
                    wrapMode: TextArea.Wrap
                    selectByMouse: true
                    color: chatList.primaryTextColor
                    selectedTextColor: "#ffffff"
                    selectionColor: chatList.accentColor
                    font.pixelSize: 13
                    padding: 0
                    leftPadding: 0
                    rightPadding: 0
                    topPadding: 1
                    bottomPadding: 1
                    implicitHeight: Math.min(170, Math.max(24, contentHeight + topPadding + bottomPadding))

                    background: Item {}

                    Keys.onEscapePressed: chatList.cancelEditMessage()
                    Keys.onPressed: event => {
                        if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                                && (event.modifiers
                                    & (Qt.ControlModifier | Qt.MetaModifier))) {
                            chatList.saveEditedMessage()
                            event.accepted = true
                        }
                    }

                    onTextChanged: {
                        if (messageDelegate.editing && chatList.editingMessageText !== text) {
                            chatList.editingMessageText = text
                        }
                    }

                    onVisibleChanged: {
                        if (visible) {
                            forceActiveFocus()
                            cursorPosition = text.length
                        }
                    }
                }

                Row {
                    id: editActionRow

                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.rightMargin: 10
                    anchors.bottomMargin: 8
                    spacing: 8
                    visible: messageDelegate.editing
                    height: visible ? 28 : 0

                    AbstractButton {
                        id: cancelEditButton

                        width: 62
                        height: 28
                        padding: 0
                        hoverEnabled: true
                        opacity: hovered ? 1.0 : 0.82

                        Accessible.name: qsTr("Cancel editing")
                        ToolTip.text: qsTr("Cancel")
                        ToolTip.visible: false
                        ToolTip.delay: 450

                        background: Rectangle {
                            radius: 7
                            color: cancelEditButton.hovered
                                   ? (chatList.darkTheme ? "#353535" : "#f5f6f7")
                                   : "transparent"
                            border.width: 1
                            border.color: chatList.darkTheme ? "#444444" : "#dedee2"
                        }

                        contentItem: Text {
                            text: qsTr("Cancel")
                            color: chatList.darkTheme ? "#c8c8c8" : "#4d6078"
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            renderType: Text.NativeRendering
                        }

                        onClicked: chatList.cancelEditMessage()
                    }

                    AbstractButton {
                        id: saveEditButton

                        width: 56
                        height: 28
                        padding: 0
                        hoverEnabled: true
                        enabled: chatList.editingMessageText.trim().length > 0
                        opacity: enabled ? 1.0 : 0.42

                        Accessible.name: qsTr("Save edited message")
                        ToolTip.text: qsTr("Send")
                        ToolTip.visible: false
                        ToolTip.delay: 450

                        background: Rectangle {
                            radius: 7
                            color: saveEditButton.hovered
                                   ? (chatList.darkTheme ? "#eef2f7" : "#030712")
                                   : (chatList.darkTheme ? "#d4d8de" : "#111827")
                            border.width: 0
                        }

                        contentItem: Text {
                            text: qsTr("Send")
                            color: chatList.darkTheme ? "#18181b" : "#ffffff"
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            renderType: Text.NativeRendering
                        }

                        onClicked: chatList.saveEditedMessage()
                    }
                }


            }



            RowLayout {
                Layout.alignment: messageDelegate.userMessage ? Qt.AlignRight : Qt.AlignLeft
                spacing: 8
                visible: !messageDelegate.activeAssistantMessage && (messageDelegate.showMessageBody || (messageDelegate.entry.images || []).length > 0)

                Label {
                    visible: messageDelegate.userMessage && chatList.agent.status === "submitting" && messageDelegate.index === chatList.count - 2
                    text: qsTr("Sending…")
                    color: chatList.mutedTextColor
                    font.pixelSize: 11
                }

                AbstractButton {
                    id: editButton
                    objectName: "editMessage" + messageDelegate.index

                    Layout.preferredWidth: 16
                    Layout.preferredHeight: 16
                    padding: 0
                    hoverEnabled: true
                    visible: messageDelegate.userMessage && !messageDelegate.entry.inputId && messageDelegate.showMessageBody && !messageDelegate.editing
                    enabled: chatList.canEditHistory
                    opacity: enabled ? (hovered ? 1.0 : 0.68) : 0.34

                    Accessible.name: qsTr("Edit message")
                    ToolTip.text: qsTr("Edit")
                    ToolTip.visible: hovered && enabled
                    ToolTip.delay: 450

                    background: Rectangle {
                        radius: 4
                        color: editButton.hovered
                               ? (chatList.darkTheme ? "#383838" : "#f0f1f3")
                               : "transparent"
                    }

                    contentItem: MessageIcon {
                        anchors.centerIn: parent
                        name: "pencil"
                        width: 10
                        height: 10
                        color: chatList.mutedTextColor
                    }

                    onClicked: chatList.beginEditMessage(messageDelegate.index, messageDelegate.messageText)
                }

                AbstractButton {
                    id: copyButton
                    objectName: "copyMessage" + messageDelegate.index

                    Layout.preferredWidth: 16
                    Layout.preferredHeight: 16
                    padding: 0
                    hoverEnabled: true
                    visible: !messageDelegate.editing && messageDelegate.showMessageBody
                    opacity: enabled ? (hovered || messageDelegate.copied ? 1.0 : 0.68) : 0.34

                    Accessible.name: qsTr("Copy message")
                    ToolTip.text: qsTr("Copy")
                    ToolTip.visible: hovered && enabled && !messageDelegate.copied
                    ToolTip.delay: 450

                    background: Rectangle {
                        radius: 4
                        color: messageDelegate.copied
                            ? (chatList.darkTheme ? "#243546" : "#dbeafe")
                            : copyButton.hovered
                            ? (chatList.darkTheme ? "#383838" : "#f0f1f3")
                            : "transparent"
                    }

                    contentItem: MessageIcon {
                        anchors.centerIn: parent
                        name: messageDelegate.copied ? "check" : "copy"
                        width: 10
                        height: 10
                        color: messageDelegate.copied ? chatList.accentColor : chatList.mutedTextColor
                    }

                    onClicked: {
                        if (chatList.clipboard !== null) {
                            chatList.clipboard.copyTextToClipboard(messageDelegate.messageText)
                        }
                        chatList.copiedMessageIndex = messageDelegate.index
                        copiedResetTimer.restart()
                    }
                }

                Label {
                    visible: !!messageDelegate.entry.inputId
                    font.pixelSize: 11
                    color: messageDelegate.entry.state === "unsent" ? chatList.accentColor : chatList.mutedTextColor
                    text: messageDelegate.entry.state === "unsent" ? qsTr("Not sent")
                        : messageDelegate.entry.state === "queued" ? qsTr("Queued")
                        : messageDelegate.entry.state === "answered" ? qsTr("Your reply") : qsTr("Sent to model")
                }
                AgentButton {
                    visible: messageDelegate.entry.state === "unsent" && chatList.agent.canSubmit
                    text: qsTr("Use as draft")
                    enabled: !chatList.agent.draftPrompt.length
                    implicitHeight: 24; padding: 5
                    onClicked: chatList.agent.draftPrompt = messageDelegate.messageText
                }
                AgentButton {
                    objectName: "rateAnswer" + messageDelegate.index
                    visible: !!messageDelegate.entry.canRate && !messageDelegate.streaming
                    enabled: chatList.agent.canSubmit && !chatList.agent.savingFeedback
                    implicitHeight: 24; padding: 5
                    text: messageDelegate.entry.feedbackKind ? qsTr("Edit feedback") : qsTr("Give feedback")
                    onClicked: chatList.rateAnswer(messageDelegate.entry)
                }
                AgentButton {
                    visible: !!messageDelegate.entry.canRate && messageDelegate.entry.feedbackKind === "correction" && chatList.agent.canSubmit
                    enabled: !chatList.agent.draftPrompt.length && !chatList.agent.savingFeedback
                    implicitHeight: 24; padding: 5
                    text: qsTr("Use correction")
                    onClicked: chatList.agent.loadFeedback(messageDelegate.entry.row, messageDelegate.entry.runId, true)
                }
                Label {
                    text: chatList.formatMessageTime(messageDelegate.entry.timestamp, "")
                    color: chatList.mutedTextColor
                    font.pixelSize: 11
                    verticalAlignment: Text.AlignVCenter
                    visible: text.length > 0 && !messageDelegate.editing
                }
            }
        }
    }
}
