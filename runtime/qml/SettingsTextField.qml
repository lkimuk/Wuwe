import QtQuick
import QtQuick.Controls

TextField {
    id: field
    required property var theme
    implicitWidth: 460
    implicitHeight: 32
    leftPadding: 9; rightPadding: 9
    topPadding: 4; bottomPadding: 4
    font.pixelSize: 13
    color: theme.primaryTextColor
    placeholderTextColor: theme.subtleTextColor
    selectionColor: theme.inputFocusColor
    selectByMouse: true
    background: Rectangle {
        radius: 8
        color: field.theme.inputColor
        border.color: field.activeFocus ? field.theme.inputFocusColor : field.theme.borderColor
    }
}
