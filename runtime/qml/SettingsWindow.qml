import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppDialogWindow {
    id: settingsWindow
    width: Math.max(780, Math.min(980, Screen.desktopAvailableWidth - 32))
    height: Math.max(532, Math.min(692, Screen.desktopAvailableHeight - 32))
    minimumWidth: 780
    minimumHeight: 532
    visible: false
    title: qsTr("Settings")
    modality: Qt.ApplicationModal
    readonly property bool dark: owner.dark
    readonly property var controller: owner.settings
    escapeEnabled: !page.confirming
    function open() {
        page.reset()
        show()
        raise()
        requestActivate()
    }
    SettingsPage {
        id: page
        anchors.fill: parent
        anchors.bottomMargin: 1
        anchors.leftMargin: 1
        windowHost: settingsWindow
        settingsController: settingsWindow.controller
    }
}
