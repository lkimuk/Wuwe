pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: editor
    spacing: 10
    property string kind: ""
    property alias comment: note.text
    readonly property bool needsText: kind === "correction" || kind === "preference"
    readonly property bool valid: !!kind && (!needsText || !!note.text.trim()) && !note.inputMethodComposing
    readonly property var kinds: ["positive", "negative", "correction", "preference"]
    readonly property var labels: [qsTr("Helpful"), qsTr("Not helpful"), qsTr("Correction"), qsTr("Preference")]

    Flow {
        Layout.fillWidth: true
        Layout.preferredHeight: childrenRect.height
        spacing: 4
        Repeater {
            model: editor.kinds
            delegate: AgentButton {
                required property int index
                required property string modelData
                objectName: "feedback-" + modelData
                text: editor.labels[index]
                primary: editor.kind === modelData
                Accessible.checkable: true
                Accessible.checked: primary
                padding: 10
                onClicked: editor.kind = modelData
            }
        }
    }
    ScrollView {
        Layout.fillWidth: true
        Layout.preferredHeight: 84
        clip: true
        contentWidth: availableWidth
        TextArea {
            id: note
            objectName: "feedbackComment"
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.Wrap
            placeholderText: editor.kind === "correction" ? qsTr("What should the answer say?")
                : editor.kind === "preference" ? qsTr("What would you prefer?") : qsTr("Add a comment (optional)")
            Accessible.name: placeholderText
            padding: 10
            background: Rectangle {
                radius: 7
                color: note.palette.base
                border.color: note.activeFocus ? note.palette.highlight : note.palette.mid
            }
        }
    }
}
