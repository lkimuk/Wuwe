import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var theme
    required property var profiles
    property string selectedId: ""
    property string listObjectName: "profilesList"
    required property string middleTitle
    required property string middleRole
    required property string detailTitle
    required property string detailRole
    property string emptyText: ""
    property bool allowSelection: false
    property bool showTestButton: false
    property bool testing: false
    readonly property int actionWidth: (allowSelection ? 96 : 64) + (showTestButton ? 32 : 0)
    readonly property real nameColumnWidth: Math.max(110, width * 0.28)
    readonly property real middleColumnWidth: width < 586 ? 88 : 112
    signal editRequested(var profile)
    signal removeRequested(var profile)
    signal selectRequested(string id)
    signal testRequested(var profile)
    ColumnLayout {
        anchors.fill: parent
        spacing: 16
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.topMargin: 6
            spacing: 16
            Label {
                Layout.preferredWidth: root.nameColumnWidth
                text: qsTr("Name")
                color: root.theme.subtleTextColor
                font.pixelSize: 11
            }
            Label {
                Layout.preferredWidth: root.middleColumnWidth
                text: root.middleTitle
                color: root.theme.subtleTextColor
                font.pixelSize: 11
            }
            Label {
                Layout.fillWidth: true
                text: root.detailTitle
                color: root.theme.subtleTextColor
                font.pixelSize: 11
            }
            Item { Layout.preferredWidth: root.actionWidth }
        }
        ListView {
            id: profilesList
            objectName: root.listObjectName
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: root.profiles
            clip: true
            spacing: 0
            boundsBehavior: Flickable.StopAtBounds
            delegate: Rectangle {
                id: profileRow
                required property var modelData
                width: profilesList.width
                height: 62
                radius: 4
                color: rowHover.hovered ? root.theme.rowHoverColor : "transparent"
                HoverHandler { id: rowHover }
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: 1
                    color: root.theme.borderColor
                    opacity: 0.55
                }
                RowLayout {
                    id: row
                    anchors.left: parent.left; anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: 12
                    spacing: 16
                    ColumnLayout {
                        Layout.preferredWidth: root.nameColumnWidth
                        Layout.minimumWidth: root.nameColumnWidth
                        Layout.maximumWidth: root.nameColumnWidth
                        spacing: 4
                        Label {
                            Layout.fillWidth: true
                            text: profileRow.modelData.name; textFormat: Text.PlainText
                            color: root.theme.primaryTextColor
                            font.pixelSize: 13; font.weight: Font.Medium
                            elide: Text.ElideRight
                            ToolTip.text: text.replace(/&/g, "&amp;").replace(/</g, "&lt;")
                            ToolTip.visible: rowHover.hovered && truncated
                        }
                        Label {
                            Layout.fillWidth: true
                            visible: profileRow.modelData.id === root.selectedId
                            text: qsTr("Current")
                            color: root.theme.inputFocusColor
                            font.pixelSize: 10
                        }
                    }
                    Label {
                        Layout.preferredWidth: root.middleColumnWidth
                        Layout.minimumWidth: root.middleColumnWidth
                        Layout.maximumWidth: root.middleColumnWidth
                        text: profileRow.modelData[root.middleRole]
                        textFormat: Text.PlainText
                        color: root.theme.secondaryTextColor
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        ToolTip.text: text.replace(/&/g, "&amp;").replace(/</g, "&lt;")
                        ToolTip.visible: rowHover.hovered && truncated
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 4
                        Label {
                            Layout.fillWidth: true
                            text: profileRow.modelData[root.detailRole]
                            textFormat: Text.PlainText
                            color: root.theme.primaryTextColor
                            font.pixelSize: 12
                            elide: Text.ElideRight
                            ToolTip.text: text.replace(/&/g, "&amp;").replace(/</g, "&lt;")
                            ToolTip.visible: rowHover.hovered && truncated
                        }
                    }
                    RowLayout {
                        Layout.preferredWidth: root.actionWidth
                        Layout.minimumWidth: root.actionWidth
                        Layout.maximumWidth: root.actionWidth
                        spacing: 0
                        AgentButton {
                            visible: root.showTestButton
                            objectName: "testProfileButton_" + profileRow.modelData.id
                            symbol: "connection"; text: qsTr("Test connection")
                            enabled: !root.testing
                            onClicked: root.testRequested(profileRow.modelData)
                        }
                        AgentButton {
                            visible: root.allowSelection
                            symbol: "check"; text: qsTr("Use this profile")
                            enabled: profileRow.modelData.id !== root.selectedId
                            onClicked: root.selectRequested(profileRow.modelData.id)
                        }
                        AgentButton {
                            symbol: "pencil"; text: qsTr("Edit")
                            onClicked: root.editRequested(profileRow.modelData)
                        }
                        AgentButton {
                            objectName: "deleteProfileButton_" + profileRow.modelData.id
                            symbol: "delete"; text: qsTr("Delete")
                            onClicked: root.removeRequested(profileRow.modelData)
                        }
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                visible: profilesList.count === 0
                text: root.emptyText
                color: root.theme.secondaryTextColor
                font.pixelSize: 13
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }
}
