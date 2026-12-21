import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppDialogWindow {
    id: editor
    objectName: "modelProfileWindow"
    required property var theme
    required property var controller
    property string profileId: ""
    readonly property bool customEndpoint: provider.currentText === "Ollama" || provider.currentText === "OpenAICompatible"
    readonly property string key: controller ? controller.keyVariable(provider.currentText) : ""
    width: Math.max(640, Math.min(780, Screen.desktopAvailableWidth - 32))
    height: Math.max(532, Math.min(752, Screen.desktopAvailableHeight - 32))
    minimumWidth: 640; minimumHeight: 532
    visible: false
    modality: Qt.WindowModal
    title: profileId ? qsTr("Edit model") : qsTr("New model")
    function edit(profile) {
        profileId = profile ? profile.id : ""
        nameField.text = profile ? profile.name : ""
        provider.currentIndex = provider.indexOfValue(profile ? profile.provider : "Ollama")
        endpoint.text = profile ? profile.endpoint : ""
        modelField.text = profile ? profile.model : ""
        problem.text = ""
        scroll.contentY = 0
        show()
        raise()
        requestActivate()
        nameField.forceActiveFocus()
    }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 24
        spacing: 16
        Flickable {
            id: scroll
            Layout.fillWidth: true; Layout.fillHeight: true
            contentWidth: width; contentHeight: form.implicitHeight
            clip: true; boundsBehavior: Flickable.StopAtBounds
            ColumnLayout {
                id: form
                width: scroll.width - 16
                spacing: 0
                SettingRow {
                    theme: editor.theme
                    title: qsTr("Name")
                    description: qsTr("A unique name to identify this connection.")
                    SettingsTextField {
                        id: nameField
                        objectName: "modelProfileName"
                        theme: editor.theme
                        maximumLength: 80
                        placeholderText: qsTr("Model profile name")
                    }
                }
                SettingRow {
                    theme: editor.theme
                    title: qsTr("Provider")
                    SettingsComboBox {
                        id: provider
                        objectName: "providerPicker"
                        theme: editor.theme
                        model: editor.controller ? editor.controller.providers : []
                        onActivated: { endpoint.clear(); modelField.clear(); problem.text = "" }
                    }
                }
                SettingRow {
                    theme: editor.theme
                    title: qsTr("Base URL")
                    description: editor.customEndpoint ? qsTr("Use HTTPS or local loopback HTTP. Omit credentials, query and fragment.")
                        : qsTr("This provider uses a fixed endpoint.")
                    SettingsTextField {
                        id: endpoint
                        objectName: "profileEndpoint"
                        theme: editor.theme
                        readOnly: !editor.customEndpoint
                        maximumLength: 2048
                        placeholderText: editor.controller ? editor.controller.defaultEndpoint(provider.currentText) || "https://…" : ""
                    }
                }
                SettingRow {
                    theme: editor.theme; title: qsTr("Model")
                    SettingsTextField {
                        id: modelField
                        objectName: "modelName"
                        theme: editor.theme
                        maximumLength: 256
                        placeholderText: qsTr("Exact model name")
                    }
                }
                SettingRow {
                    theme: editor.theme; title: qsTr("API key")
                    description: editor.key ? qsTr("Set %1 outside the app. Never enter credentials in these fields.").arg(editor.key)
                        : qsTr("No API key required. Use only a trusted endpoint.")
                }
            }
            ScrollBar.vertical: ScrollBar { }
        }
        Label {
            id: problem
            Layout.fillWidth: true; visible: text.length > 0
            color: editor.theme.dangerTextColor; wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            SettingsButton { theme: editor.theme; text: qsTr("Cancel"); tone: "quiet"; onClicked: editor.close() }
            SettingsButton {
                objectName: "saveSettings"; theme: editor.theme; text: qsTr("Save")
                onClicked: {
                    problem.text = editor.controller.saveModelProfile(editor.profileId, nameField.text,
                        provider.currentText, modelField.text, editor.customEndpoint ? endpoint.text : "")
                    if (!problem.text) editor.close()
                }
            }
        }
    }
}
