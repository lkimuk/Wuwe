pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Pane {
    id: panel
    objectName: "interactionPanel"
    required property var agent
    required property real maximumHeight
    // Keep delegate instances and in-progress edits across status notifications
    // (including a rejected submission that leaves the same form pending).
    readonly property string requestId: agent.interaction.id || ""
    property var request: ({})
    readonly property string kind: request.kind || ""
    readonly property bool asking: kind === "question"
    readonly property bool confirming: kind === "confirmation"
    readonly property bool reviewing: kind === "feedback"
    property bool revising: false
    readonly property bool ready: {
        if (reviewing) return review.valid
        if (confirming) return !revising || (!!changes.text.trim() && !changes.inputMethodComposing)
        for (let i = 0; i < questions.count; ++i) {
            const field = questions.itemAt(i) as QuestionField
            if (!field || !field.valid) return false
        }
        return asking && questions.count > 0
    }
    visible: !!requestId
    enabled: agent.running && agent.status === "waiting_for_input"
    padding: 16
    height: visible ? Math.min(maximumHeight, body.implicitHeight + 2 * padding) : 0
    background: Rectangle {
        color: panel.palette.base
        radius: 14
        border.color: panel.palette.mid
    }
    onRequestIdChanged: {
        request = requestId ? agent.interaction : ({})
        revising = false
        changes.clear()
        review.kind = ""
        review.comment = ""
        scroll.contentItem.contentY = 0
    }
    function send() {
        if (!ready) return
        if (reviewing) agent.respond(requestId, {action: "feedback", feedback: {kind: review.kind, comment: review.comment.trim()}})
        else if (confirming) agent.respond(requestId, revising ? {action: "revise", revision: changes.text.trim()} : {action: "confirm"})
        else {
            const values = []
            for (let i = 0; i < questions.count; ++i) values.push((questions.itemAt(i) as QuestionField).answer())
            agent.respond(requestId, {action: "answer", answers: values})
        }
    }
    component ResponseField: TextArea {
        id: input
        Layout.fillWidth: true
        padding: 10
        wrapMode: TextEdit.Wrap
        textFormat: TextEdit.PlainText
        selectByMouse: true
        background: Rectangle {
            radius: 7
            color: input.palette.base
            border.color: input.activeFocus ? input.palette.highlight : input.palette.mid
        }
    }

    component QuestionField: ColumnLayout {
        id: field
        required property var modelData
        required property int index
        Layout.fillWidth: true
        spacing: 5
        property var selected: []
        readonly property bool multiple: !!modelData.multiple
        readonly property bool freeText: !modelData.choices.length
        readonly property bool valid: (!!selected.length || !!other.text.trim()) && !other.inputMethodComposing
        function answer() { return {selected: selected, text: other.text.trim()} }
        Label {
            Layout.fillWidth: true
            textFormat: Text.PlainText; wrapMode: Text.Wrap
            text: field.modelData.prompt
            font.weight: Font.DemiBold
        }
        Label {
            visible: field.multiple
            color: palette.placeholderText; font.pixelSize: 12
            text: qsTr("Select all that apply")
        }
        Repeater {
            model: field.modelData.choices
            delegate: AbstractButton {
                id: option
                required property string modelData
                required property int index
                objectName: "choice-" + field.index + "-" + index
                Layout.fillWidth: true
                implicitHeight: optionLabel.implicitHeight + 16
                hoverEnabled: true
                readonly property bool chosen: field.selected.includes(modelData)
                readonly property bool suggested: field.modelData.recommended === modelData
                Accessible.name: optionLabel.text
                Accessible.checkable: true; Accessible.checked: chosen
                Accessible.role: field.multiple ? Accessible.CheckBox : Accessible.RadioButton
                background: Rectangle {
                    radius: 6
                    color: option.chosen || option.hovered ? panel.palette.button : "transparent"
                    border.color: option.visualFocus ? panel.palette.highlight : "transparent"
                }
                contentItem: RowLayout {
                    spacing: 10
                    Rectangle {
                        Layout.leftMargin: 9
                        implicitWidth: 15; implicitHeight: 15; radius: field.multiple ? 3 : 8
                        color: option.chosen ? panel.palette.highlight : "transparent"
                        border.color: option.chosen ? panel.palette.highlight : panel.palette.placeholderText
                        MessageIcon {
                            anchors.centerIn: parent; width: 11; height: 11
                            name: field.multiple ? "check" : "dot"; color: "white"; visible: option.chosen
                        }
                    }
                    Label {
                        id: optionLabel
                        Layout.fillWidth: true; Layout.rightMargin: 8
                        textFormat: Text.PlainText; wrapMode: Text.Wrap
                        text: option.suggested ? qsTr("%1 (recommended)").arg(option.modelData) : option.modelData
                    }
                }
                onClicked: {
                    if (!field.multiple) {
                        other.clear()
                        field.selected = [modelData]
                    } else field.selected = chosen ? field.selected.filter(x => x !== modelData) : field.selected.concat([modelData])
                }
            }
        }
        ResponseField {
            id: other
            objectName: "answer-" + field.index
            visible: field.freeText || field.modelData.allowOther
            Accessible.name: field.modelData.prompt
            placeholderText: field.freeText ? qsTr("Type your answer") : qsTr("Other — enter your own choice")
            onTextChanged: if (!field.multiple && text.trim()) field.selected = []
        }
    }

    contentItem: ColumnLayout {
        id: body
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                font.pixelSize: 15; font.weight: Font.DemiBold
                text: panel.confirming ? qsTr("Review the proposal") : panel.reviewing ? qsTr("Review the draft") : qsTr("Your input is needed")
                wrapMode: Text.Wrap
            }
            AgentButton {
                objectName: "stopInteraction"
                text: qsTr("Stop task")
                implicitHeight: 26
                onClicked: panel.agent.cancel()
            }
        }
        ScrollView {
            id: scroll
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.preferredHeight: fields.implicitHeight
            Layout.minimumHeight: 46
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                id: fields
                width: scroll.availableWidth - 12
                spacing: 12
                Label {
                    Layout.fillWidth: true
                    visible: !panel.asking
                    textFormat: Text.PlainText; wrapMode: Text.Wrap
                    text: panel.request.prompt || ""
                }
                Repeater {
                    id: questions
                    model: panel.request.questions || []
                    delegate: QuestionField {}
                }
                ResponseField {
                    id: changes
                    objectName: "proposalChanges"
                    visible: panel.confirming && panel.revising
                    placeholderText: qsTr("What should change?")
                    Accessible.name: placeholderText
                }
                FeedbackEditor { id: review; Layout.fillWidth: true; visible: panel.reviewing }
                Label {
                    Layout.fillWidth: true; color: palette.placeholderText; font.pixelSize: 12
                    wrapMode: Text.Wrap
                    text: panel.confirming ? qsTr("Confirming a plan does not grant tool permissions.")
                        : qsTr("Your response goes to the model. Do not include secrets.")
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            AgentButton {
                objectName: "declineInteraction"
                text: panel.confirming ? qsTr("Decline") : qsTr("Skip")
                enabled: !panel.agent.savePending
                onClicked: panel.agent.respond(panel.requestId, {action: "decline"})
            }
            Item { Layout.fillWidth: true }
            AgentButton {
                objectName: "reviseInteraction"
                visible: panel.confirming
                text: panel.revising ? qsTr("Back") : qsTr("Request changes")
                onClicked: {
                    panel.revising = !panel.revising
                    if (panel.revising) changes.forceActiveFocus()
                }
            }
            AgentButton {
                objectName: "sendInteraction"
                primary: true
                enabled: panel.ready && !panel.agent.savePending
                text: panel.confirming && !panel.revising ? qsTr("Confirm") : qsTr("Send")
                onClicked: panel.send()
            }
        }
    }
}
