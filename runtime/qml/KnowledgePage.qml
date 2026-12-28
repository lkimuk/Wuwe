import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Files

Item {
    id: root
    required property var theme
    required property var service
    readonly property bool confirming: probe.visible || documentReview.visible || picker.visible
    readonly property bool dirty: service && (baseUrl.text !== service.knowledge.baseUrl ||
        modelName.text !== service.knowledge.model || requireKey.checked !== service.knowledge.requireKey ||
        tika.text !== service.knowledge.tikaUrl)
    property string error: ""
    property string message: ""
    function loadDraft() {
        if (!service) return
        const saved = service.knowledge
        baseUrl.text = saved.baseUrl
        modelName.text = saved.model
        requireKey.checked = saved.requireKey
        tika.text = saved.tikaUrl
        error = service.knowledgeInvalid ? qsTr("Invalid knowledge.json. Save or reset to replace it.") : ""
        message = ""
        scroll.contentY = 0
    }
    Connections {
        target: root.service
        function onImportFinished(ok, result) {
            root.message = ok ? result : ""
            root.error = ok ? "" : result
        }
        function onEmbeddingTested(ok, result) {
            root.message = ok ? result : ""
            root.error = ok ? "" : result
        }
    }
    Files.FileDialog {
        id: picker
        title: qsTr("Import document")
        nameFilters: [qsTr("Documents (*.txt *.md *.markdown *.pdf *.docx *.pptx *.xlsx)")]
        onAccepted: { documentReview.removing = false; documentReview.open() }
    }
    Dialog {
        id: documentReview
        property bool removing: false
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 500; padding: 22
        modal: true; focus: true
        background: Rectangle { radius: 14; color: root.theme.pageColor; border.color: root.theme.borderColor }
        contentItem: ColumnLayout {
            spacing: 16
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap; textFormat: Text.PlainText
                text: documentReview.removing ? qsTr("Clear all indexed documents for this endpoint and model? Original files and chat history are not removed.")
                    : qsTr("Import %1? Text goes to %2 for embedding and is stored locally. PDF and Office files go to Tika (%3) first. This may cost money. Limit: 256 KiB of UTF-8 text, 8 MiB for PDF or Office files.").arg(picker.selectedFile).arg(baseUrl.text).arg(tika.text || qsTr("not configured"))
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                SettingsButton { theme: root.theme; tone: "quiet"; text: qsTr("Cancel"); onClicked: documentReview.close() }
                SettingsButton {
                    theme: root.theme; tone: documentReview.removing ? "danger" : "primary"
                    text: documentReview.removing ? qsTr("Clear index") : qsTr("Import document")
                    onClicked: {
                        documentReview.close()
                        root.message = ""; root.error = ""
                        if (documentReview.removing) root.error = root.service.clearKnowledge()
                        else root.service.importKnowledge(picker.selectedFile)
                    }
                }
            }
        }
    }
    Dialog {
        id: probe
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 440; padding: 22
        modal: true; focus: true
        background: Rectangle { radius: 14; color: root.theme.pageColor; border.color: root.theme.borderColor }
        contentItem: ColumnLayout {
            spacing: 16
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap; textFormat: Text.PlainText
                text: qsTr("Send a short test string to %1 using %2? This may incur charges. No documents will be sent.").arg(baseUrl.text).arg(modelName.text)
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                SettingsButton { theme: root.theme; tone: "quiet"; text: qsTr("Cancel"); onClicked: probe.close() }
                SettingsButton { theme: root.theme; text: qsTr("Test connection"); onClicked: { probe.close(); root.service.testEmbedding() } }
            }
        }
    }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 32; spacing: 8
        RowLayout {
            Layout.fillWidth: true
            Label { Layout.fillWidth: true; text: qsTr("Knowledge"); font.pixelSize: 26; font.weight: Font.DemiBold }
            SettingsButton {
                objectName: "clearKnowledge"; theme: root.theme; tone: "quiet"; text: qsTr("Clear index")
                visible: !!root.service && root.service.hasKnowledge
                enabled: !!root.service && !root.dirty && !root.service.testing
                onClicked: { documentReview.removing = true; documentReview.open() }
            }
            SettingsButton {
                objectName: "importKnowledge"; theme: root.theme
                text: root.service && root.service.testing ? qsTr("Working…") : qsTr("Import document")
                enabled: !!root.service && !root.service.testing && !root.service.knowledgeInvalid && !root.dirty && !!baseUrl.text && !!modelName.text
                onClicked: picker.open()
            }
        }
        Label {
            Layout.fillWidth: true; color: root.theme.secondaryTextColor; wrapMode: Text.Wrap
            text: qsTr("Import documents, then start a new chat. Each search requires approval before sharing excerpts with the model.")
        }
        Flickable {
            id: scroll
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true; contentWidth: width; contentHeight: form.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { }
            ColumnLayout {
                id: form
                width: scroll.width - 12; spacing: 0
                SettingRow {
                    spacing: 3
                    id: baseRow
                    theme: root.theme; searchQuery: root.theme.searchQuery
                    title: qsTr("Embedding base URL")
                    description: qsTr("OpenAI-compatible service. Use HTTPS or a local loopback address.")
                    SettingsTextField { id: baseUrl; objectName: "embeddingBaseUrl"; theme: root.theme; maximumLength: 2048 }
                }
                SettingRow {
                    spacing: 3
                    id: modelRow
                    theme: root.theme; searchQuery: root.theme.searchQuery
                    title: qsTr("Embedding model")
                    description: qsTr("Model ID used to turn text into vectors.")
                    SettingsTextField { id: modelName; objectName: "embeddingModel"; theme: root.theme; maximumLength: 256 }
                }
                SettingRow {
                    spacing: 3
                    id: authRow
                    theme: root.theme; searchQuery: root.theme.searchQuery
                    title: qsTr("Embedding API key")
                    description: qsTr("Set WUWE_RUNTIME_EMBEDDING_API_KEY outside the app. Leave unchecked for local services without authentication.")
                    SettingsCheckBox { id: requireKey; objectName: "requireEmbeddingKey"; theme: root.theme; text: qsTr("Require embedding API key") }
                }
                SettingRow {
                    spacing: 3
                    id: tikaRow
                    theme: root.theme; searchQuery: root.theme.searchQuery
                    title: qsTr("Tika URL")
                    description: qsTr("Optional Apache Tika server for PDF and Office documents.")
                    SettingsTextField { id: tika; objectName: "tikaUrl"; theme: root.theme; maximumLength: 2048; placeholderText: "http://127.0.0.1:9998" }
                }
                Label { visible: !(baseRow.visible || modelRow.visible || authRow.visible || tikaRow.visible); text: qsTr("No settings found") }
            }
        }
        Label {
            Layout.fillWidth: true; visible: !!text; wrapMode: Text.Wrap
            text: root.error || (root.dirty ? "" : root.message)
            color: root.error ? root.theme.dangerTextColor : root.theme.successTextColor
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 10
            enabled: root.service && !root.service.testing
            SettingsButton {
                theme: root.theme; objectName: "saveKnowledge"; text: qsTr("Save")
                onClicked: {
                    root.error = root.service.saveKnowledgeSettings(baseUrl.text, modelName.text, requireKey.checked, tika.text)
                    if (!root.error) { root.loadDraft(); root.message = qsTr("Knowledge settings saved.") }
                }
            }
            SettingsButton {
                theme: root.theme; objectName: "resetKnowledge"; tone: "quiet"; text: qsTr("Reset")
                onClicked: {
                    root.error = root.service.resetKnowledgeSettings()
                    if (!root.error) { root.loadDraft(); root.message = qsTr("Knowledge settings reset.") }
                }
            }
            Item { Layout.fillWidth: true }
            SettingsButton {
                theme: root.theme; tone: "quiet"; text: qsTr("Test connection")
                enabled: !root.dirty && root.service && !root.service.knowledgeInvalid && !!baseUrl.text && !!modelName.text
                onClicked: probe.open()
            }
        }
    }
}
