import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    required property var settings
    required property bool darkTheme
    required property bool active
    required property string modelName
    signal configure()
    signal selected()
    property string errorMessage: ""
    readonly property var profiles: settings ? settings.modelProfiles.map(p => ({
        id: p.id, title: p.name, subtitle: p.provider
    })) : []
    readonly property int selectedProfileIndex: settings ? profiles.findIndex(p => p.id === settings.selectedModelProfileId) : -1
    readonly property var selectedProfile: selectedProfileIndex < 0 ? null : profiles[selectedProfileIndex]
    readonly property bool loading: !!settings && settings.loadingChatModels
    readonly property var models: {
        if (!selectedProfile) return []
        const ids = settings.chatModels
        if (ids.length) return ids.map(id => ({id: id, label: id}))
        return !loading && modelName ? [{id: modelName, label: modelName}] : []
    }
    readonly property int selectedModelIndex: models.findIndex(m => m.id === modelName)
    readonly property var selectedModel: selectedModelIndex < 0 ? null : models[selectedModelIndex]
    readonly property string compactText: modelName || (selectedProfile ? qsTr("Select model") : qsTr("Select model profile"))
    function profileActivated(index) {
        if (!active || !profiles[index]) return
        errorMessage = settings.selectModelProfile(profiles[index].id)
        if (!errorMessage) {
            settings.loadChatModels()
            selected()
        }
    }
    function modelActivated(index) {
        if (!active || !selectedProfile || !models[index]) return
        errorMessage = settings.selectChatModel(selectedProfile.id, models[index].id)
        if (!errorMessage) selected()
    }
    onActiveChanged: if (!active) {
        selectionPopup.close()
        profilePopup.close()
        modelPopup.close()
    }
    ToolTip.visible: errorMessage.length > 0
    ToolTip.text: errorMessage
    ToolTip.timeout: 4000
    implicitWidth: Math.max(96, Math.ceil(compactTextMetrics.advanceWidth) + 38)
    implicitHeight: 34
    // Keep the trigger as a content-sized pill.  Do not cap it to an arbitrary
    // fixed width: model labels vary substantially between providers.
    width: implicitWidth
    enabled: active

    readonly property color cardColor: darkTheme ? "#333335" : "#f5f6f7"
    readonly property color primaryColor: darkTheme ? "#e7e7e7" : "#3c4149"
    readonly property color secondaryColor: darkTheme ? "#a6a6a6" : "#737983"
    readonly property color accentColor: darkTheme ? "#7399e6" : "#5684df"
    readonly property color menuColor: darkTheme ? "#2d2d2d" : "#ffffff"
    readonly property color menuHoverColor: darkTheme ? "#3e3e3e" : "#f0f1f3"
    readonly property real selectionPopupWidth: Math.max(
        112,
        Math.ceil(profileSelectionTextMetrics.advanceWidth) + 40,
        Math.ceil(modelSelectionTextMetrics.advanceWidth) + 54)
    readonly property real profilePopupWidth: {
        let widest = 0
        for (const profile of (root.profiles || [])) {
            widest = Math.max(widest,
                              profileTitleMetrics.advanceWidth(profile.title || ""),
                              profileSubtitleMetrics.advanceWidth(profile.subtitle || ""))
        }
        return Math.max(112, Math.ceil(widest) + 28)
    }

    function openSelector() {
        if (!active) return
        errorMessage = ""
        if (!profiles.length) { configure(); return }
        selectionPopup.open()
        if (selectedProfile) settings.loadChatModels()
    }

    AbstractButton {
        id: compactButton

        objectName: "chatModelSelectorTrigger"
        anchors.fill: parent
        enabled: root.active
        hoverEnabled: true
        Accessible.name: root.compactText
        onClicked: root.openSelector()

        contentItem: RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            spacing: 5

            Label {
                textFormat: Text.PlainText
                id: compactLabel
                Layout.fillWidth: true
                text: root.compactText
                color: root.darkTheme ? "#d0d3d8" : "#2b333d"
                font.pixelSize: 13
                font.weight: Font.Medium
                renderType: Text.NativeRendering
                elide: Text.ElideMiddle
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }

            Canvas {
                width: 8
                height: 6
                Layout.preferredWidth: 8
                Layout.minimumWidth: 8
                Layout.maximumWidth: 8
                Layout.alignment: Qt.AlignVCenter
                onPaint: {
                    const context = getContext("2d")
                    context.reset()
                    context.lineWidth = 1.4
                    context.lineCap = "round"
                    context.lineJoin = "round"
                    context.strokeStyle = root.secondaryColor
                    context.beginPath()
                    context.moveTo(1, 1)
                    context.lineTo(width / 2, height - 1)
                    context.lineTo(width - 1, 1)
                    context.stroke()
                }
            }
        }

        background: Rectangle {
            radius: height / 2
            color: compactButton.hovered || selectionPopup.visible
                   ? (root.darkTheme ? "#343a42" : "#e6edf5")
                   : "transparent"
            border.width: 0
        }
    }

    TextMetrics {
        id: compactTextMetrics
        font: compactLabel.font
        text: root.compactText
    }

    Popup {
        id: selectionPopup
        objectName: "chatSelectionPopup"

        parent: root
        x: root.width - width
        y: -height - 8
        width: Math.min(root.selectionPopupWidth, root.Window.width - 24)
        height: padding * 2 + profileButton.height + 3 + modelButton.height
        padding: 8
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

        background: Rectangle {
            radius: 16
            color: root.cardColor
            border.width: 0
        }

        contentItem: Column {
            spacing: 3

            AbstractButton {
                id: profileButton

                objectName: "chatProfileSelector"
                width: parent.width
                height: Math.max(30, profileNameLabel.implicitHeight + 14)
                enabled: root.active
                hoverEnabled: true

                // Compatibility properties for the previous profile selector.
                property int count: root.profiles ? root.profiles.length : 0
                property int currentIndex: root.selectedProfileIndex
                property string currentValue: root.selectedProfile
                                                   ? (root.selectedProfile.id || "") : ""
                property string currentText: root.selectedProfile
                                                 ? (root.selectedProfile.title || "") : ""

                contentItem: Item {
                    anchors.fill: parent
                    Label {
                        textFormat: Text.PlainText
                        id: profileNameLabel
                        width: profileHighlight.width
                        height: profileHighlight.height
                        anchors.centerIn: parent
                        text: root.selectedProfile ? root.selectedProfile.title : qsTr("Select profile")
                        color: root.accentColor
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                }

                background: Rectangle {
                    id: profileHighlight
                    width: Math.min(profileButton.width - 16,
                                    Math.max(72, Math.ceil(profileSelectionTextMetrics.advanceWidth) + 24))
                    height: 28
                    anchors.centerIn: parent
                    radius: 7
                    color: profileButton.hovered ? root.menuHoverColor : "transparent"
                }

                onClicked: {
                    selectionPopup.close()
                    profilePopup.open()
                }
            }

            AbstractButton {
                id: modelButton

                objectName: "chatModelSelectorButton"
                height: Math.max(28, modelNameLabel.implicitHeight + 12)
                implicitWidth: Math.max(82, Math.ceil(modelButtonTextMetrics.advanceWidth) + 35)
                width: Math.min(implicitWidth, parent.width)
                anchors.horizontalCenter: parent.horizontalCenter
                enabled: root.active && root.selectedProfile !== null
                hoverEnabled: true

                contentItem: RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 9
                    anchors.rightMargin: 8
                    spacing: 4

                    Label {
                        textFormat: Text.PlainText
                        id: modelNameLabel
                        Layout.fillWidth: true
                        text: root.selectedModel ? root.selectedModel.label : root.loading ? root.modelName : qsTr("Select model")
                        color: root.primaryColor
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideMiddle
                        verticalAlignment: Text.AlignVCenter
                    }

                    Canvas {
                        width: 7
                        height: 10
                        Layout.preferredWidth: 7
                        Layout.minimumWidth: 7
                        Layout.maximumWidth: 7
                        Layout.alignment: Qt.AlignVCenter
                        onPaint: {
                            const context = getContext("2d")
                            context.reset()
                            context.lineWidth = 1.4
                            context.lineCap = "round"
                            context.lineJoin = "round"
                            context.strokeStyle = root.secondaryColor
                            context.beginPath()
                            context.moveTo(1, 1)
                            context.lineTo(width - 1, height / 2)
                            context.lineTo(1, height - 1)
                            context.stroke()
                        }
                    }
                }

                background: Rectangle {
                    width: Math.min(modelButton.width - 16,
                                    Math.max(82, modelNameLabel.implicitWidth + 28))
                    height: 28
                    anchors.centerIn: parent
                    radius: 8
                    color: modelButton.hovered ? root.menuHoverColor : "transparent"
                }

                onClicked: {
                    selectionPopup.close()
                    modelPopup.open()
                }
            }

            TextMetrics {
                id: modelButtonTextMetrics
                font: modelNameLabel.font
                text: modelNameLabel.text
            }
        }
    }

    TextMetrics {
        id: profileSelectionTextMetrics
        font: profileNameLabel.font
        text: profileNameLabel.text
    }

    TextMetrics {
        id: modelSelectionTextMetrics
        font: modelNameLabel.font
        text: modelNameLabel.text
    }

    Popup {
        id: profilePopup
        objectName: "chatProfilePopup"

        parent: root
        x: root.width - width
        y: -height - 8
        width: Math.min(root.profilePopupWidth, root.Window.width - 24)
        height: Math.min(230, Math.max(52, 10 + (root.profiles ? root.profiles.length : 0) * 42))
        padding: 1
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

        background: Rectangle {
            radius: 16
            color: root.menuColor
            border.width: 0
        }

        contentItem: ListView {
            anchors.leftMargin: 6
            anchors.rightMargin: 6
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            objectName: "chatProfileList"
            model: profilePopup.visible ? root.profiles : null
            delegate: ItemDelegate {
                objectName: "chatProfileOption_" + index
                required property int index
                required property var modelData
                width: ListView.view.width
                height: 42
                hoverEnabled: true

                contentItem: Column {
                    anchors.centerIn: parent
                    width: parent.width - 16
                    spacing: 0

                    Label {
                        textFormat: Text.PlainText
                        width: parent.width
                        text: modelData.title
                        color: root.primaryColor
                        font.pixelSize: 12
                        font.weight: root.selectedProfileIndex === index ? Font.DemiBold : Font.Normal
                        renderType: Text.NativeRendering
                        elide: Text.ElideRight
                    }

                    Label {
                        textFormat: Text.PlainText
                        width: parent.width
                        text: modelData.subtitle
                        color: root.secondaryColor
                        font.pixelSize: 10
                        renderType: Text.NativeRendering
                        elide: Text.ElideRight
                    }
                }

                background: Rectangle {
                    radius: 9
                    color: hovered ? root.menuHoverColor : "transparent"
                }

                onClicked: {
                    root.profileActivated(index)
                    profilePopup.close()
                }
            }
        }
    }

    FontMetrics {
        id: profileTitleMetrics
        font.pixelSize: 12
        font.weight: Font.DemiBold
    }

    FontMetrics {
        id: profileSubtitleMetrics
        font.pixelSize: 10
    }

    Popup {
        id: modelPopup
        objectName: "chatModelPopup"

        parent: root
        x: root.width - width
        y: -height - 8
        width: Math.max(252, root.width)
        height: Math.min(230, Math.max(76, 42 + (root.models ? root.models.length : 0) * 34))
        padding: 1
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

        background: Rectangle {
            radius: 16
            color: root.menuColor
            border.width: 0
        }

        contentItem: Column {
            width: parent.width
            height: parent.height
            spacing: 2

            Label {
                textFormat: Text.PlainText
                width: parent.width
                height: 29
                leftPadding: 10
                text: root.loading ? qsTr("Loading models…") : qsTr("Select model")
                color: root.darkTheme ? "#9b9b9b" : "#6b7280"
                font.pixelSize: 11
                verticalAlignment: Text.AlignVCenter
            }

            ListView {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 6
                anchors.rightMargin: 6
                height: Math.max(0, parent.height - 31)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                objectName: "chatModelList"
                model: modelPopup.visible ? root.models : null
                delegate: ItemDelegate {
                    objectName: "chatModelOption_" + index
                    required property int index
                    required property var modelData
                    width: ListView.view.width
                    height: 34
                    hoverEnabled: true

                    contentItem: RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 5
                        anchors.rightMargin: 5
                        spacing: 7

                        Label {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            text: modelData.label || modelData.name || modelData.id
                            color: root.primaryColor
                            font.pixelSize: 12
                            font.weight: root.selectedModelIndex === index ? Font.DemiBold : Font.Normal
                            elide: Text.ElideRight
                        }

                        Label {
                            textFormat: Text.PlainText
                            text: root.selectedModelIndex === index ? "✓" : ""
                            color: root.accentColor
                            font.pixelSize: 13
                        }
                    }

                    background: Rectangle {
                        radius: 9
                        color: hovered ? root.menuHoverColor : "transparent"
                    }

                    onClicked: {
                        root.modelActivated(index)
                        modelPopup.close()
                    }
                }

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }
            }
        }
    }
}
