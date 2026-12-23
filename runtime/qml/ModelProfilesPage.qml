import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    objectName: "modelProfilesPage"
    required property var theme
    required property var settingsController
    required property string searchQuery
    property string errorMessage: ""
    property string testStatus: ""
    property var pendingRemoval: null
    readonly property bool confirming: removal.visible
    readonly property bool managed: !settingsController || settingsController.managed
    readonly property var profiles: settingsController ? settingsController.modelProfiles.filter(p =>
        !searchQuery || (p.name + " " + p.provider + " " + p.model).toLowerCase().includes(searchQuery)) : []
    function reset() { errorMessage = ""; testStatus = ""; pendingRemoval = null }
    function openEditor(profile) {
        reset()
        editor.edit(profile)
    }
    ModelProfileWindow {
        id: editor
        owner: root.theme.windowHost
        theme: root.theme
        controller: root.settingsController
    }
    ProfileRemovalDialog {
        id: removal
        heading: qsTr("Delete model")
        theme: root.theme
        profileName: root.pendingRemoval ? root.pendingRemoval.name : ""
        warning: root.pendingRemoval && root.pendingRemoval.id === root.settingsController.selectedModelProfileId
            ? qsTr("No other connection will be selected automatically.") : ""
        onConfirmed: {
            root.errorMessage = root.settingsController.deleteModelProfile(root.pendingRemoval.id)
            close()
        }
        onClosed: root.pendingRemoval = null
    }
    Connections {
        target: root.settingsController
        function onConnectionTested(ok, message) {
            root.errorMessage = ok ? "" : message
            root.testStatus = ok ? message : ""
        }
        function onSaved() { root.testStatus = "" }
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 32
        spacing: 16
        RowLayout {
            Layout.fillWidth: true
            Label {
                text: qsTr("Models")
                font.pixelSize: 26; font.weight: Font.DemiBold
                color: root.theme.titleTextColor
                Layout.fillWidth: true
            }
            SettingsButton {
                objectName: "newModelButton"
                theme: root.theme
                text: qsTr("New")
                enabled: !root.managed
                onClicked: root.openEditor(null)
            }
        }
        Label {
            Layout.fillWidth: true
            text: root.managed ? qsTr("Your launch environment controls this profile. Unset WUWE_RUNTIME_PROVIDER, WUWE_RUNTIME_MODEL and WUWE_RUNTIME_BASE_URL to edit it here.")
                : qsTr("Save named model connections for reuse.")
            color: root.theme.secondaryTextColor
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            visible: !!text
            text: root.settingsController && root.settingsController.selectedModelProfileId ? root.settingsController.issue : ""
            color: root.theme.warningTextColor
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: root.settingsController && root.settingsController.testing ? qsTr("Testing connection…") : root.errorMessage || root.testStatus
            color: root.errorMessage ? root.theme.dangerTextColor : root.theme.successTextColor
            wrapMode: Text.Wrap
        }
        SettingsCheckBox {
            objectName: "promptSuggestionsCheckBox"
            theme: root.theme
            text: qsTr("Suggest a follow-up prompt after replies")
            visible: !root.searchQuery || text.toLowerCase().includes(root.searchQuery)
            enabled: !!root.settingsController
            checked: enabled && root.settingsController.promptSuggestionsEnabled
            onToggled: root.errorMessage = root.settingsController.setPromptSuggestionsEnabled(checked)
        }
        ProfileTable {
            Layout.fillWidth: true; Layout.fillHeight: true
            theme: root.theme
            profiles: root.profiles
            listObjectName: "modelProfilesList"
            selectedId: root.settingsController ? root.settingsController.selectedModelProfileId : ""
            middleTitle: qsTr("Provider"); middleRole: "provider"
            detailTitle: qsTr("Model"); detailRole: "model"
            allowSelection: true; showTestButton: true
            testing: !!root.settingsController && root.settingsController.testing
            emptyText: root.managed ? "" : root.searchQuery ? qsTr("No matching models") : qsTr("No models yet. Click New to add one.")
            onEditRequested: profile => root.openEditor(profile)
            onRemoveRequested: profile => { root.reset(); root.pendingRemoval = profile; removal.open() }
            onSelectRequested: id => { root.reset(); root.errorMessage = root.settingsController.selectModelProfile(id) }
            onTestRequested: profile => { root.reset(); root.settingsController.testConnection(profile.id) }
        }
    }
}
