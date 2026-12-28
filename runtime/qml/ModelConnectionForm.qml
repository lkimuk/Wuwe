import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: form
    required property var theme
    required property var settingsController
    required property string profileId
    readonly property var providers: settingsController ? settingsController.modelProviders : []
    property var drafts: ({})
    property string activeProvider: ""
    property var original: null
    property var models: []
    property string status: ""
    property bool busy: false
    property bool manual: false
    property bool applying: false
    property bool endpointEdited: false
    property bool clearKey: false
    property string keyAddress: ""
    property string addressProblem: ""
    signal draftChanged()
    readonly property bool loopback: /^https?:\/\/(localhost|127\.0\.0\.1|\[::1\])(:\d+)?(\/|$)/i.test(endpoint.text.trim())
    readonly property bool remoteHttp: /^http:\/\//i.test(endpoint.text.trim()) && !loopback
    readonly property bool canUseEnvironment: !remoteHttp && (activeProvider === "OpenAICompatible" ||
        (settingsController && endpoint.text.trim() === settingsController.defaultEndpoint(activeProvider)))
    readonly property bool stored: !!original && original.hasKey && !clearKey && original.provider === activeProvider
        && (original.endpoint || settingsController.defaultEndpoint(activeProvider)) === endpoint.text.trim()
    readonly property bool useEnv: requireKey.checked && environment.checked && canUseEnvironment
    readonly property bool hasModels: models.length > 0 && !manual
    readonly property string variable: settingsController ? settingsController.keyVariable(activeProvider) : ""
    spacing: 0

    function values() {
        return {provider: activeProvider, endpoint: endpoint.text, model: chat.text,
                analysisModel: analysis.text, requireKey: requireKey.checked,
                useEnvironment: useEnv, clearKey: clearKey}
    }
    function save(name) {
        return settingsController.saveConnection(profileId, name, values(), useEnv ? "" : apiKey.text)
    }
    function discard() {
        invalidate()
        original = null
        drafts = ({})
        activeProvider = ""
        reveal.checked = false
        apiKey.clear()
    }
    function setValues(profile) {
        discard()
        original = profile
        const id = profile ? profile.provider : "Ollama"
        provider.currentIndex = provider.indexOfValue(id)
        applyValues(id, profile || providers[provider.currentIndex])
    }
    function applyValues(id, item) {
        applying = true
        activeProvider = id
        endpointEdited = false
        endpoint.text = item.endpoint || item.baseUrl || settingsController.defaultEndpoint(id)
        chat.text = item.model || ""
        analysis.text = item.analysisModel || ""
        requireKey.checked = !!item.requireKey
        environment.checked = !!item.useEnvironment && requireKey.checked
        clearKey = !!item.clearKey
        reveal.checked = false
        apiKey.clear()
        keyAddress = ""
        applying = false
        scheduleDiscovery()
    }
    function switchProvider(index) {
        const next = providers[index]
        if (!next || next.id === activeProvider) return
        drafts[activeProvider] = values()
        // Preserve non-secret fields, never copy a key into a different provider draft.
        applyValues(next.id, drafts[next.id] || (original && original.provider === next.id ? original : next))
    }
    function invalidate() {
        debounce.stop()
        draftChanged()
        addressProblem = ""
        if (settingsController) settingsController.cancelDiscovery()
        busy = false
        models = []
        manual = false
        status = ""
    }
    function scheduleDiscovery() {
        if (applying || !activeProvider) return
        invalidate()
        addressProblem = settingsController.addressError(values())
        if (addressProblem) {
            status = addressProblem
            return
        }
        if (requireKey.checked && !apiKey.text && !stored && !useEnv) {
            status = qsTr("Enter an API key to load models automatically.")
            return
        }
        if (apiKey.text && !keyAddress) keyAddress = endpoint.text.trim()
        // Provider presets alone should not send process-wide credentials.
        if (useEnv || (!apiKey.text && !stored && !loopback && !endpointEdited)) {
            status = qsTr("Refresh to query this endpoint.")
            return
        }
        debounce.restart()
    }
    function discover() {
        debounce.stop()
        addressProblem = settingsController.addressError(values())
        if (addressProblem) { status = addressProblem; return }
        busy = true
        status = qsTr("Loading models…")
        settingsController.discoverModels(profileId, values(), useEnv ? "" : apiKey.text)
    }
    Timer { id: debounce; interval: 550; onTriggered: form.discover() }
    Connections {
        target: form.settingsController
        function onModelsDiscovered(ids, message) {
            form.busy = false
            form.status = message
            form.models = ids
            form.manual = false
        }
    }
    SettingRow {
        theme: form.theme
        title: qsTr("Provider")
        description: qsTr("Wuwe LLM provider preset or OpenAI-compatible endpoint.")
        SettingsComboBox {
            id: provider; objectName: "providerPicker"
            theme: form.theme; Layout.preferredWidth: 260
            model: form.providers; textRole: "displayName"; valueRole: "id"
            onActivated: index => form.switchProvider(index)
        }
    }
    SettingRow {
        theme: form.theme
        title: qsTr("Base URL")
        description: form.addressProblem || (form.remoteHttp
            ? qsTr("HTTP sends keys and chat content without encryption. Use only on trusted networks.")
            : qsTr("Provider endpoint. Keep provider defaults here, or override for compatible gateways."))
        descriptionColor: form.addressProblem ? form.theme.dangerTextColor : form.theme.secondaryTextColor
        SettingsTextField {
            id: endpoint; objectName: "profileEndpoint"; theme: form.theme
            Layout.preferredWidth: 460; maximumLength: 2048
            placeholderText: "https://example.com/v1"
            onTextEdited: {
                form.invalidate()
                form.endpointEdited = true
                if (form.keyAddress && form.keyAddress !== text.trim()) apiKey.clear()
                reveal.checked = false
                environment.checked = false
            }
            onEditingFinished: form.scheduleDiscovery()
        }
    }
    SettingRow {
        theme: form.theme
        title: qsTr("API Key")
        description: qsTr("Leave empty for local OpenAI-compatible services that do not require authentication.")
        ColumnLayout {
            spacing: 8
            RowLayout {
                spacing: 12
                SettingsTextField {
                    id: apiKey; objectName: "profileApiKey"; theme: form.theme
                    Layout.preferredWidth: 460; maximumLength: 4096
                    enabled: !form.useEnv
                    echoMode: reveal.checked ? TextInput.Normal : TextInput.Password
                    passwordMaskDelay: 0
                    inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                    placeholderText: form.useEnv ? form.variable : form.stored ? qsTr("Saved securely · enter a new key to replace") : ""
                    onTextEdited: {
                        form.keyAddress = text.length ? endpoint.text.trim() : ""
                        form.scheduleDiscovery()
                    }
                }
                AbstractButton {
                    id: reveal; objectName: "showApiKey"
                    implicitWidth: 32; implicitHeight: 32; hoverEnabled: true; checkable: true
                    enabled: apiKey.enabled
                    ToolTip.text: checked ? qsTr("Hide password") : qsTr("Show password")
                    ToolTip.visible: hovered; ToolTip.delay: 450
                    Accessible.name: ToolTip.text
                    background: Rectangle { radius: 8; color: reveal.checked ? form.theme.rowSelectedColor : reveal.hovered ? form.theme.rowHoverColor : "transparent" }
                    contentItem: Canvas {
                        property color ink: form.theme.secondaryTextColor
                        property bool hidden: reveal.checked
                        onHiddenChanged: requestPaint()
                        onInkChanged: requestPaint()
                        onPaint: {
                            const c = getContext("2d")
                            c.reset(); c.strokeStyle = ink; c.lineWidth = 1.5; c.lineCap = "round"
                            c.beginPath(); c.moveTo(8,16); c.bezierCurveTo(12,8,20,8,24,16)
                            c.bezierCurveTo(20,24,12,24,8,16); c.stroke()
                            c.beginPath(); c.arc(16,16,2.5,0,Math.PI*2); c.stroke()
                            if (hidden) { c.beginPath(); c.moveTo(9,9); c.lineTo(23,23); c.stroke() }
                        }
                    }
                }
                SettingsButton {
                    visible: form.stored; theme: form.theme; tone: "quiet"; text: qsTr("Remove key")
                    onClicked: { form.clearKey = true; apiKey.clear(); form.scheduleDiscovery() }
                }
            }
        }
    }
    component ModelRow: SettingRow {
        id: row
        required property bool optional
        property alias text: field.text
        readonly property var options: {
            const ids = form.models.slice()
            if (field.text && !ids.includes(field.text)) ids.push(field.text)
            if (optional) ids.unshift("")
            return ids.map(id => ({id: id, label: id || qsTr("Use chat model")}))
        }
        theme: form.theme
        SettingsComboBox {
            objectName: row.optional ? "analysisPicker" : "modelPicker"
            theme: form.theme; Layout.preferredWidth: 460
            visible: form.hasModels
            model: row.options; textRole: "label"; valueRole: "id"
            currentIndex: row.options.findIndex(item => item.id === field.text)
            displayText: currentIndex < 0 ? qsTr("Select a model") : currentText
            onActivated: index => { field.text = row.options[index].id; form.draftChanged() }
        }
        SettingsTextField {
            onTextEdited: form.draftChanged()
            id: field; objectName: row.optional ? "analysisModel" : "modelName"
            theme: form.theme; Layout.preferredWidth: 460; maximumLength: 256
            visible: !form.hasModels
            placeholderText: row.optional ? qsTr("Use chat model") : qsTr("Enter model ID manually")
        }
    }
    ModelRow {
        id: chat; optional: false
        title: qsTr("Chat Model")
        description: form.busy ? qsTr("Loading models…") : qsTr("Default model used for conversation and as the fallback for analysis.")
    }
    ModelRow {
        id: analysis; optional: true
        title: qsTr("Analysis Model")
        description: qsTr("Optional model used after tool results arrive. The chat model handles the first response. Leave empty to use it throughout.")
    }
    SettingRow {
        theme: form.theme
        title: qsTr("Require API Key")
        description: qsTr("Require an API key for remote model endpoints.")
        SettingsCheckBox {
            id: requireKey; objectName: "requireApiKey"; theme: form.theme
            enabled: form.activeProvider !== "Ollama"
            text: qsTr("Require API key")
            onToggled: { environment.checked = false; form.scheduleDiscovery() }
        }
        SettingsCheckBox {
            id: environment; objectName: "useEnvironmentKey"; theme: form.theme
            visible: requireKey.checked && !!form.variable && form.canUseEnvironment
            text: qsTr("Use %1").arg(form.variable)
            onToggled: { apiKey.clear(); reveal.checked = false; form.scheduleDiscovery() }
        }
    }
    SettingRow {
        theme: form.theme
        title: qsTr("Model catalog")
        description: qsTr("Models are loaded automatically for the selected provider.")
        Label {
            objectName: "catalogStatus"; Layout.fillWidth: true
            text: form.status; textFormat: Text.PlainText; wrapMode: Text.Wrap
            color: form.addressProblem ? form.theme.dangerTextColor : form.theme.secondaryTextColor; font.pixelSize: 12
        }
        SettingsButton {
            theme: form.theme; tone: "quiet"; visible: form.models.length > 0
            text: form.manual ? qsTr("Select from list") : qsTr("Enter manually")
            onClicked: form.manual = !form.manual
        }
        SettingsButton {
            theme: form.theme; tone: "quiet"; text: qsTr("Refresh")
            enabled: !form.busy; onClicked: form.discover()
        }
    }
}
