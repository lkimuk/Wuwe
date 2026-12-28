import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

CheckBox {
    required property var theme
    id: checkRoot

    implicitHeight: 24
    spacing: 8
    hoverEnabled: true
    font.pixelSize: 13

    indicator: Rectangle {
        implicitWidth: 16
        implicitHeight: 16
        x: 0
        y: Math.round((checkRoot.height - height) / 2)
        radius: 2
        color: checkRoot.checked
               ? theme.buttonColor
               : (checkRoot.hovered ? theme.rowHoverColor : theme.inputColor)
        border.width: 1
        border.color: checkRoot.checked
                      ? theme.buttonColor
                      : (checkRoot.activeFocus ? theme.inputFocusColor : theme.borderColor)

        Item {
            anchors.centerIn: parent
            width: 10
            height: 8
            visible: checkRoot.checked

            Rectangle {
                x: 1
                y: 4
                width: 2
                height: 5
                radius: 1
                rotation: -45
                color: "#ffffff"
            }

            Rectangle {
                x: 5
                y: 0
                width: 2
                height: 10
                radius: 1
                rotation: 45
                color: "#ffffff"
            }
        }
    }

    contentItem: Text {
        leftPadding: checkRoot.indicator.width + checkRoot.spacing
        text: checkRoot.text
        color: checkRoot.enabled ? theme.primaryTextColor : theme.subtleTextColor
        font: checkRoot.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
