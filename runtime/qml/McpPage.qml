import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var theme
    required property var service
    property bool editing: false
    property string original: ""
    property string error: ""
    property string message: ""
    property var pending: null
    readonly property bool confirming: confirmation.visible
    readonly property bool stdio: transport.currentIndex === 0
    readonly property var servers: service ? service.mcpServers.filter(server => {
        const text = [server.id, server.command || server.url, server.type].join(" ").toLowerCase()
        return text.includes(root.theme.searchQuery) && text.includes(filter.text.trim().toLowerCase())
    }) : []
    function reset() {
        editing = false
        original = ""
        filter.clear()
        args.clear(); env.clear()
        name.clear(); command.clear(); cwd.clear(); url.clear()
        error = service && service.serversInvalid ? qsTr("Invalid mcp.json. Repair the file and restart before editing.") : ""
        message = ""
    }
    function edit(server) {
        reset()
        original = server.id || ""
        name.text = original
        transport.currentIndex = server.type === "http" ? 1 : 0
        command.text = server.command || ""
        cwd.text = server.cwd || ""
        url.text = server.url || ""
        for (const arg of server.args || []) args.append({value: arg})
        for (const key of server.passEnv || []) env.append({value: key})
        editing = true
        scroll.contentY = 0
        name.forceActiveFocus()
    }
    function values(rows) {
        const result = []
        for (let i = 0; i < rows.count; ++i) {
            const value = rows.get(i).value
            if (value.trim()) result.push(value)
        }
        return result
    }
    function save() {
        error = service.saveMcpServer(original, {id: name.text, type: stdio ? "stdio" : "http",
            command: command.text, cwd: cwd.text, url: url.text, args: values(args), passEnv: values(env)})
        if (!error) { reset(); message = qsTr("Server saved. Enable it to allow connection tests.") }
    }
    function confirm(server, remove) {
        pending = server
        confirmation.removeServer = remove
        confirmation.open()
    }
    ListModel { id: args }
    ListModel { id: env }
    Connections {
        target: root.service
        function onMcpTested(ok, result) {
            root.message = ok ? result : ""
            root.error = ok ? "" : result
        }
    }
    Dialog {
        id: confirmation
        property bool removeServer: false
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 480; padding: 22
        modal: true; focus: true
        background: Rectangle { radius: 14; color: root.theme.pageColor; border.color: root.theme.borderColor }
        contentItem: ColumnLayout {
            spacing: 16
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap; textFormat: Text.PlainText
                font.pixelSize: 17; font.weight: Font.DemiBold
                text: !root.pending ? "" : confirmation.removeServer ? qsTr('Remove "%1"?').arg(root.pending.id) : qsTr('Test "%1"?').arg(root.pending.id)
            }
            ScrollView {
                Layout.fillWidth: true; Layout.preferredHeight: Math.min(230, summary.implicitHeight + 8)
                visible: !confirmation.removeServer; contentWidth: availableWidth; clip: true
                TextArea {
                    id: summary
                    readOnly: true; textFormat: TextEdit.PlainText; wrapMode: TextEdit.Wrap; background: null
                    text: !root.pending ? "" : root.pending.type === "http"
                        ? qsTr("Send an MCP initialize request to this address?") + "\n\n" + root.pending.url
                        : qsTr("This launches an unsandboxed program with your account permissions. Only run trusted servers. No tools will be called.")
                          + "\n\n" + [root.pending.command, JSON.stringify(root.pending.args), root.pending.cwd,
                            root.pending.passEnv.join(", ")].filter(Boolean).join("\n")
                }
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                SettingsButton { theme: root.theme; tone: "quiet"; text: qsTr("Cancel"); onClicked: confirmation.close() }
                SettingsButton {
                    theme: root.theme; tone: confirmation.removeServer ? "danger" : "primary"
                    text: confirmation.removeServer ? qsTr("Delete") : qsTr("Test connection")
                    onClicked: {
                        root.error = ""; root.message = ""
                        if (confirmation.removeServer) root.error = root.service.removeMcpServer(root.pending.id)
                        else root.service.testMcpServer(root.pending.id)
                        confirmation.close()
                    }
                }
            }
        }
    }
    component RowEditor: ColumnLayout {
        id: editor
        required property var rows
        required property string label
        required property string hint
        Layout.fillWidth: true
        spacing: 6
        RowLayout {
            Label { Layout.fillWidth: true; text: editor.label; font.weight: Font.DemiBold }
            AgentButton { symbol: "plus"; text: editor.label; onClicked: editor.rows.append({value: ""}) }
        }
        Repeater {
            model: editor.rows
            delegate: RowLayout {
                required property int index
                required property string value
                SettingsTextField {
                    Layout.fillWidth: true; theme: root.theme; text: value
                    placeholderText: editor.hint
                    onTextEdited: editor.rows.setProperty(index, "value", text)
                }
                AgentButton { symbol: "delete"; text: qsTr("Remove row"); onClicked: editor.rows.remove(index) }
            }
        }
    }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 32; spacing: 14
        Label { text: root.editing ? qsTr("Connect to a custom MCP") : qsTr("Servers"); font.pixelSize: 26; font.weight: Font.DemiBold }
        Label {
            Layout.fillWidth: true; wrapMode: Text.Wrap; color: root.theme.secondaryTextColor
            text: root.editing ? qsTr("Do not put credentials in commands or arguments. Saved servers start disabled.")
                : qsTr("New chats share enabled server names with the model. Discovery and calls each require approval. STDIO runs without a sandbox.")
        }
        RowLayout {
            Layout.fillWidth: true; visible: !root.editing
            SettingsTextField { id: filter; theme: root.theme; Layout.fillWidth: true; placeholderText: qsTr("Search MCP servers") }
            SettingsButton {
                theme: root.theme; objectName: "addMcpServer"; text: qsTr("Add MCP server")
                enabled: root.service && !root.service.serversInvalid && !root.service.testing
                onClicked: root.edit({})
            }
        }
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: Math.min(320, Math.max(64, list.contentHeight + 16))
            visible: !root.editing; radius: 14; color: root.theme.pageColor; border.color: root.theme.borderColor
            Label {
                anchors.centerIn: parent; visible: !list.count; color: root.theme.secondaryTextColor
                text: filter.text || root.theme.searchQuery ? qsTr("No matching MCP servers.") : qsTr("No MCP servers configured yet.")
            }
            ListView {
                id: list
                objectName: "mcpServerList"
                anchors.fill: parent; anchors.margins: 8; clip: true
                model: root.servers
                ScrollBar.vertical: ScrollBar { }
                delegate: RowLayout {
                    id: row
                    required property var modelData
                    width: list.width; height: 52; spacing: 6
                    enabled: !root.service.testing
                    ColumnLayout {
                        Layout.leftMargin: 10; Layout.fillWidth: true; spacing: 2
                        Label { Layout.fillWidth: true; text: row.modelData.id; font.weight: Font.DemiBold; textFormat: Text.PlainText; elide: Text.ElideRight }
                        Label { Layout.fillWidth: true; text: row.modelData.command || row.modelData.url; textFormat: Text.PlainText; color: root.theme.secondaryTextColor; elide: Text.ElideMiddle; font.pixelSize: 12 }
                    }
                    AgentButton { symbol: "connection"; enabled: row.modelData.enabled; text: qsTr("Test connection"); onClicked: root.confirm(row.modelData, false) }
                    AgentButton { symbol: "pencil"; text: qsTr("Edit server"); onClicked: root.edit(row.modelData) }
                    AgentButton { symbol: "delete"; text: qsTr("Delete"); onClicked: root.confirm(row.modelData, true) }
                    Switch {
                        id: toggle
                        Layout.preferredWidth: 34; Layout.preferredHeight: 24; Layout.rightMargin: 10; padding: 0
                        checked: row.modelData.enabled
                        Accessible.name: qsTr("Enable server")
                        onToggled: {
                            root.message = ""
                            root.error = root.service.setMcpServerEnabled(row.modelData.id, checked)
                            if (root.error) checked = row.modelData.enabled
                        }
                        indicator: Rectangle {
                            anchors.centerIn: parent; width: 34; height: 20; radius: 10
                            color: toggle.checked ? "#3398f2" : "#585858"
                            Rectangle { width: 16; height: 16; radius: 8; y: 2; x: toggle.checked ? 16 : 2; color: "white" }
                        }
                    }
                }
            }
        }
        Item { Layout.fillHeight: true; visible: !root.editing }
        Flickable {
            id: scroll
            visible: root.editing; Layout.fillWidth: true; Layout.fillHeight: true; clip: true
            contentWidth: width; contentHeight: form.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { }
            ColumnLayout {
                id: form
                width: scroll.width - 16; spacing: 10
                Label { text: qsTr("Name"); font.weight: Font.DemiBold }
                SettingsTextField { id: name; objectName: "mcpName"; maximumLength: 80; theme: root.theme; Layout.fillWidth: true; placeholderText: qsTr("MCP server name") }
                Label { text: qsTr("Type"); font.weight: Font.DemiBold }
                SettingsComboBox { id: transport; objectName: "mcpType"; theme: root.theme; model: ["STDIO", "Streamable HTTP"] }
                Label { text: root.stdio ? qsTr("Command to launch") : qsTr("Server URL"); font.weight: Font.DemiBold }
                SettingsTextField { id: command; objectName: "mcpCommand"; visible: root.stdio; theme: root.theme; Layout.fillWidth: true; placeholderText: qsTr("Executable path or program name") }
                SettingsTextField { id: url; objectName: "mcpUrl"; visible: !root.stdio; theme: root.theme; Layout.fillWidth: true; placeholderText: "http://127.0.0.1:8080/mcp" }
                RowEditor { rows: args; visible: root.stdio; label: qsTr("Arguments"); hint: qsTr("One argument per row") }
                RowEditor { rows: env; visible: root.stdio; label: qsTr("Environment variable passthrough"); hint: qsTr("Variable name only") }
                Label { visible: root.stdio; text: qsTr("Working directory"); font.weight: Font.DemiBold }
                SettingsTextField { id: cwd; visible: root.stdio; theme: root.theme; Layout.fillWidth: true; placeholderText: qsTr("Optional absolute path") }
            }
        }
        Label {
            Layout.fillWidth: true; visible: !!text; wrapMode: Text.Wrap
            text: root.error || root.message
            color: root.error ? root.theme.dangerTextColor : root.theme.successTextColor
        }
        RowLayout {
            visible: root.editing; Layout.fillWidth: true
            SettingsButton { theme: root.theme; tone: "quiet"; text: qsTr("Back"); onClicked: root.reset() }
            Item { Layout.fillWidth: true }
            SettingsButton { theme: root.theme; objectName: "saveMcpServer"; text: qsTr("Save"); onClicked: root.save() }
        }
    }
}
