import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AbstractButton {
    required property var theme
    id: buttonRoot

    property string tone: "normal"

    implicitWidth: Math.max(72, buttonLabel.implicitWidth + 28)
    implicitHeight: 32
    Layout.preferredHeight: implicitHeight
    leftPadding: 14
    rightPadding: 14
    topPadding: 0
    bottomPadding: 0
    hoverEnabled: true

    contentItem: Label {
        id: buttonLabel

        text: buttonRoot.text
        color: !buttonRoot.enabled
               ? theme.subtleTextColor
               : buttonRoot.tone === "quiet"
                 ? theme.primaryTextColor
                 : "#ffffff"
        font.pixelSize: 13
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: 8
        color: !buttonRoot.enabled
               ? (theme.darkTheme ? "#303030" : "#eeeeee")
               : buttonRoot.tone === "quiet"
                   ? (buttonRoot.hovered ? theme.rowHoverColor : "transparent")
                   : buttonRoot.tone === "danger"
                     ? (buttonRoot.hovered ? "#c94f4f" : "#b84242")
                   : (buttonRoot.hovered ? theme.buttonHoverColor : theme.buttonColor)
        border.width: 0
    }
}
