import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppDialogWindow {
    id: editor
    objectName: "modelProfileWindow"
    required property var theme
    required property var controller
    property string profileId: ""
    property string errorMessage: ""
    width: Math.max(640, Math.min(780, Screen.desktopAvailableWidth - 32))
    height: Math.max(532, Math.min(752, Screen.desktopAvailableHeight - 32))
    minimumWidth: 640; minimumHeight: 532
    visible: false
    modality: Qt.WindowModal
    title: profileId ? qsTr("Edit model") : qsTr("New model")
    function edit(profile) {
        profileId = profile ? profile.id : ""
        nameField.text = profile ? profile.name : ""
        errorMessage = ""
        connectionForm.setValues(profile)
        scroll.contentY = 0
        show()
        raise()
        requestActivate()
        nameField.forceActiveFocus()
    }
    onClosing: connectionForm.discard()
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
                ModelConnectionForm {
                    id: connectionForm
                    objectName: "modelProfileConnection"
                    Layout.fillWidth: true
                    theme: editor.theme
                    settingsController: editor.controller
                    profileId: editor.profileId
                    onDraftChanged: editor.errorMessage = ""
                }
            }
            ScrollBar.vertical: ScrollBar {
                id: bar
                padding: 2; hoverEnabled: true
                background: Item {}
                contentItem: Rectangle {
                    implicitWidth: 6; implicitHeight: 6; radius: 3
                    color: editor.theme.darkTheme ? "#747b84" : "#9aa8b5"
                    opacity: bar.active || bar.hovered ? 0.82 : 0.45
                }
            }
        }
        Label {
            Layout.fillWidth: true; visible: text.length > 0
            text: editor.errorMessage; textFormat: Text.PlainText
            color: editor.theme.dangerTextColor; wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            SettingsButton { theme: editor.theme; text: qsTr("Cancel"); tone: "quiet"; onClicked: editor.close() }
            SettingsButton {
                objectName: "saveSettings"; theme: editor.theme; text: qsTr("Save")
                onClicked: {
                    editor.errorMessage = connectionForm.save(nameField.text)
                    if (!editor.errorMessage) editor.close()
                }
            }
        }
    }
}
