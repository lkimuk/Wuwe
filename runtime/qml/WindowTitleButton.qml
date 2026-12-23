import QtQuick
import QtQuick.Controls

ToolButton {
    id: root

    property string buttonType: "minimize"
    required property bool darkTheme
    readonly property string iconName: "window-" + buttonType
    readonly property color iconColor: root.hovered && root.buttonType === "close"
                                      ? "#ffffff"
                                      : (root.darkTheme ? "#d9dde3" : "#202020")
    readonly property color hoverColor: root.buttonType === "close"
                                      ? "#c42b1c"
                                      : (root.darkTheme ? "#282b30" : "#e5e5e5")

    implicitWidth: 46
    implicitHeight: 32
    display: AbstractButton.IconOnly
    padding: 0

    background: Rectangle {
        color: root.hovered ? root.hoverColor : "transparent"
    }

    icon.source: "icons/" + iconName + ".svg"
    icon.width: 12
    icon.height: 12
    icon.color: iconColor
    hoverEnabled: true
    Accessible.name: text
    ToolTip.text: text
    ToolTip.visible: hovered
    ToolTip.delay: 500
}
