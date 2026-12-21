import QtQuick

Item {
    id: root
    property color color: "#9aa1aa"
    implicitWidth: 17
    implicitHeight: 15

    Rectangle {
        anchors.centerIn: parent
        width: 17
        height: 15
        radius: 3
        color: "transparent"
        border.width: 1
        border.color: root.color

        Rectangle {
            x: 5
            y: 1
            width: 1
            height: parent.height - 2
            color: root.color
        }
    }
}
