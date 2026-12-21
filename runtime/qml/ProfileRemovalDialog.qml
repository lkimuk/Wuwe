import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    required property var theme
    required property string heading
    property string profileName: ""
    property string warning: ""
    signal confirmed()
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(420, parent ? parent.width - 40 : 420)
    padding: 24
    modal: true
    focus: true
    Overlay.modal: Rectangle { color: "#80000000" }
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { color: root.theme.pageColor; radius: 8; border.color: root.theme.borderColor }
    contentItem: ColumnLayout {
        spacing: 16
        Label { text: root.heading; color: root.theme.titleTextColor; font.pixelSize: 18; font.weight: Font.DemiBold }
        Label {
            Layout.fillWidth: true
            text: qsTr('Delete "%1"?').arg(root.profileName)
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: root.theme.primaryTextColor
            font.pixelSize: 13
        }
        Label {
            Layout.fillWidth: true
            visible: root.warning.length > 0
            text: root.warning
            wrapMode: Text.WordWrap
            color: root.theme.secondaryTextColor
            font.pixelSize: 12
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 8
            Item { Layout.fillWidth: true }
            SettingsButton {
                objectName: "cancelDeleteProfileButton"
                theme: root.theme; text: qsTr("Cancel"); tone: "quiet"
                onClicked: root.close()
            }
            SettingsButton {
                objectName: "confirmDeleteProfileButton"
                theme: root.theme; text: qsTr("Delete"); tone: "danger"
                onClicked: root.confirmed()
            }
        }
    }
}
