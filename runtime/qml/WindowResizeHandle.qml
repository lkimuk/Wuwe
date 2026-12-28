import QtQuick
import QtQuick.Window

MouseArea {
    id: root

    required property Window targetWindow
    required property int edges
    required property bool maximized
    property bool customFrame: true

    acceptedButtons: Qt.LeftButton
    cursorShape: Qt.ArrowCursor
    enabled: customFrame && targetWindow && !maximized
    hoverEnabled: true
    visible: enabled

    onPressed: function(mouse) {
        if (mouse.button === Qt.LeftButton && targetWindow) {
            targetWindow.startSystemResize(edges)
        }
    }
}
