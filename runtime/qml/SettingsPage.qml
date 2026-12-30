import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    required property var settingsController
    required property var windowHost

    AppPalette { id: appPalette; darkTheme: root.darkTheme }
    readonly property bool darkTheme: windowHost.dark
    readonly property color pageColor: appPalette.panel
    readonly property color sidebarColor: appPalette.sidebar
    readonly property color rowHoverColor: appPalette.hover
    readonly property color rowSelectedColor: appPalette.selected
    readonly property color primaryTextColor: appPalette.foreground
    readonly property color titleTextColor: appPalette.foreground
    readonly property color secondaryTextColor: appPalette.secondary
    readonly property color subtleTextColor: appPalette.muted
    readonly property color borderColor: appPalette.border
    readonly property color inputColor: appPalette.input
    readonly property color inputFocusColor: appPalette.accent
    readonly property color buttonColor: appPalette.accent
    readonly property color buttonHoverColor: appPalette.accentHover
    readonly property color dangerTextColor: darkTheme ? "#f48771" : "#a1260d"
    readonly property color successTextColor: darkTheme ? "#89d185" : "#187c31"
    readonly property color warningTextColor: darkTheme ? "#d7ba7d" : "#996f00"

    readonly property string searchQuery: searchInput.text.trim().toLowerCase()
    readonly property var services: typeof serviceSettings !== "undefined" ? serviceSettings : null
    readonly property bool confirming: models.confirming || mcp.confirming || knowledge.confirming
    function reset() {
        searchInput.clear()
        settingsNavigation.currentIndex = 0
        models.reset()
        knowledge.loadDraft()
        mcp.reset()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 52
            color: "transparent"
            SettingsTextField {
                id: searchInput
                objectName: "searchSettings"
                theme: root
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 26 }
                height: 28
                placeholderText: qsTr("Search settings")
            }
        }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: root.borderColor }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                Layout.preferredWidth: 150
                Layout.fillHeight: true
                color: root.sidebarColor
                radius: windowHost.customFrame ? 19 : 0
                Rectangle { width: parent.width; height: 22; color: root.sidebarColor }
                Rectangle { anchors.right: parent.right; width: 22; height: parent.height; color: root.sidebarColor }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 22
                    anchors.rightMargin: 12
                    anchors.topMargin: 16
                    anchors.bottomMargin: 16
                    spacing: 0

                    ListView {
                        id: settingsNavigation
                        objectName: "settingsNavigation"

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: 0
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        interactive: contentHeight > height
                        model: [qsTr("Models"), qsTr("Knowledge"), qsTr("MCP"), qsTr("Skills"), qsTr("Appearance")]

                        delegate: ItemDelegate {
                            id: navDelegate

                            required property int index
                            required property string modelData

                            width: settingsNavigation.width
                            height: 26
                            padding: 0
                            hoverEnabled: true
                            onClicked: settingsNavigation.currentIndex = index

                            background: Rectangle {
                                radius: 8
                                color: settingsNavigation.currentIndex === navDelegate.index
                                       ? root.rowSelectedColor
                                       : (navDelegate.hovered ? root.rowHoverColor : "transparent")
                            }

                            contentItem: Label {
                                leftPadding: 10
                                rightPadding: 8
                                verticalAlignment: Text.AlignVCenter
                                text: navDelegate.modelData
                                color: settingsNavigation.currentIndex === navDelegate.index
                                       ? root.titleTextColor
                                       : root.secondaryTextColor
                                font.pixelSize: 13
                                font.weight: settingsNavigation.currentIndex === navDelegate.index
                                             ? Font.DemiBold
                                             : Font.Normal
                                elide: Text.ElideRight
                            }
                        }
                    }
                }

                Rectangle {
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.right: parent.right
                    width: 1
                    color: root.borderColor
                }
            }

            StackLayout {
                id: settingsStack

                currentIndex: settingsNavigation.currentIndex
                Layout.fillWidth: true
                Layout.fillHeight: true

                ModelProfilesPage {
                    id: models
                    theme: root
                    settingsController: root.settingsController
                    searchQuery: root.searchQuery
                }

                KnowledgePage {
                    id: knowledge
                    theme: root
                    service: root.services
                }
                McpPage {
                    id: mcp
                    theme: root
                    service: root.services
                }
                Item {
                    id: skillsPage
                    readonly property var shell: root.windowHost.owner
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 32
                        spacing: 16
                        Label { text: qsTr("Skills"); font.pixelSize: 26; font.weight: Font.DemiBold }
                        SettingRow {
                            id: libraryRow
                            theme: root; title: qsTr("Skill library"); searchQuery: root.searchQuery
                            description: qsTr("Create, import and test skills, or choose which ones to enable.")
                            SettingsButton {
                                objectName: "openSkillLibrary"
                                theme: root; text: qsTr("Manage skills")
                                enabled: !!skillsPage.shell.skills
                                onClicked: skillsPage.shell.manageSkills()
                            }
                        }
                        Label { visible: !libraryRow.visible; text: qsTr("No settings found") }
                        Item { Layout.fillHeight: true }
                    }
                }
                Item {
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 32
                        spacing: 16
                        Label { text: qsTr("Appearance"); font.pixelSize: 26; font.weight: Font.DemiBold }
                        SettingRow {
                            id: themeRow
                            theme: root; title: qsTr("Theme"); searchQuery: root.searchQuery
                            SettingsComboBox {
                                theme: root
                                model: [qsTr("Dark"), qsTr("Light"), qsTr("System")]
                                readonly property var modes: ["dark", "light", "system"]
                                currentIndex: modes.indexOf(root.windowHost.owner.themeMode)
                                onActivated: index => root.windowHost.owner.themeMode = modes[index]
                            }
                        }
                        SettingRow {
                            id: languageRow
                            theme: root; title: qsTr("Language"); searchQuery: root.searchQuery
                            SettingsComboBox {
                                theme: root
                                model: [qsTr("English"), qsTr("Simplified Chinese"), qsTr("System")]
                                readonly property var modes: ["en_US", "zh_CN", "system"]
                                currentIndex: modes.indexOf(root.windowHost.owner.languageMode)
                                onActivated: index => root.windowHost.owner.languageMode = modes[index]
                            }
                        }
                        Label { visible: !themeRow.visible && !languageRow.visible; text: qsTr("No settings found") }
                        Item { Layout.fillHeight: true }
                    }
                }
            }
        }
    }
}
