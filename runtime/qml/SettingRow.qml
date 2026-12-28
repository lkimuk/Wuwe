import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    required property var theme
    id: rowRoot

    property string title: ""
    property string description: ""
    property color descriptionColor: theme.secondaryTextColor
    default property alias controls: controlSlot.data

    Layout.fillWidth: true
    property string searchQuery: ""
    visible: !searchQuery.trim().length || (title + " " + description).toLowerCase().includes(searchQuery.trim().toLowerCase())
    spacing: 8

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: theme.borderColor
    }

    Label {
        Layout.fillWidth: true
        Layout.topMargin: 14
        text: rowRoot.title
        color: theme.primaryTextColor
        font.pixelSize: 13
        font.weight: Font.DemiBold
    }

    Label {
        Layout.fillWidth: true
        visible: text.length > 0
        text: rowRoot.description
        textFormat: Text.PlainText
        color: rowRoot.descriptionColor
        font.pixelSize: 12
        wrapMode: Text.WordWrap
    }

    RowLayout {
        id: controlSlot

        Layout.fillWidth: true
        Layout.bottomMargin: 16
    }
}
