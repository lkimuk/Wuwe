import QtQuick
import QtQuick.Controls

AbstractButton {
    id: button
    property string symbol: ""
    property bool primary: false
    property bool round: false
    property bool filled: false
    property bool compact: symbol !== ""
    readonly property color ink: primary ? "#ffffff" : (hovered || !compact ? palette.windowText : palette.placeholderText)
    hoverEnabled: true
    padding: compact ? 7 : 14
    implicitWidth: compact ? 32 : contentItem.implicitWidth + padding * 2
    implicitHeight: compact ? 32 : 34
    Accessible.name: text
    ToolTip.visible: compact && hovered && text.length > 0
    ToolTip.delay: 550
    ToolTip.text: text
    background: Rectangle {
        radius: button.round ? height / 2 : 6
        color: button.primary ? (button.enabled ? (button.hovered ? "#4579d1" : "#386bc2") : "#435574")
            : button.down || button.hovered ? button.palette.mid : button.filled ? button.palette.button : "transparent"
        border.color: button.palette.highlight
        border.width: button.visualFocus ? 1 : 0
    }
    contentItem: Item {
        implicitWidth: button.compact ? 18 : label.implicitWidth
        implicitHeight: 18
        opacity: button.enabled ? 1 : 0.56
        Label {
            id: label
            anchors.centerIn: parent
            text: button.compact ? "" : button.text
            textFormat: Text.PlainText
            color: button.ink
        }
        SidebarToggleIcon {
            visible: button.symbol === "sidebar"
            color: button.ink
            anchors.centerIn: parent
        }
        Canvas {
            anchors.centerIn: parent
            width: 20; height: 20
            visible: button.compact && button.symbol !== "sidebar"
            property color stroke: button.ink
            property string shape: button.symbol
            onStrokeChanged: requestPaint()
            onShapeChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.reset(); c.strokeStyle = stroke; c.fillStyle = stroke
                c.lineWidth = 1.5; c.lineCap = "round"; c.lineJoin = "round"
                function line(x,y,X,Y) { c.moveTo(x,y); c.lineTo(X,Y) }
                function circle(x,y,r) { c.moveTo(x+r,y); c.arc(x,y,r,0,2*Math.PI) }
                c.beginPath()
                switch (shape) {
                case "menu": line(3,5,17,5); line(3,10,17,10); line(3,15,10,15); break
                case "check": line(3,10,8,15); c.lineTo(17,5); break
                case "pencil": line(4,13,14,3); c.lineTo(17,6); c.lineTo(7,16); c.lineTo(3,17); c.closePath(); line(12,5,15,8); break
                case "connection": line(8,4,8,8); line(12,4,12,8); line(5,8,15,8); c.lineTo(15,10); c.arc(10,10,5,0,Math.PI); c.closePath(); line(10,15,10,18); break
                case "plus": line(4,10,16,10); line(10,4,10,16); break
                case "search": circle(8.5,8.5,5); line(12,12,16.5,16.5); break
                case "close": line(5,5,15,15); line(5,15,15,5); break
                case "delete": line(4,6,16,6); line(8,3.5,12,3.5); line(6,6,7,16); c.lineTo(13,16); c.lineTo(14,6); line(10,9,10,13); break
                case "send": c.lineWidth=2; line(10,16,10,4); line(5,9,10,4); c.lineTo(15,9); break
                case "stop": c.fillRect(5,5,10,10); break
                case "sun": case "settings":
                    circle(10,10,shape === "sun" ? 3.5 : 2.4)
                    if (shape === "settings") circle(10,10,6)
                    for (let i=0;i<8;i++) {
                        let a=i*Math.PI/4, x=Math.cos(a), y=Math.sin(a)
                        line(10+6*x,10+6*y,10+8*x,10+8*y)
                    }
                    break
                case "moon": c.arc(10,10,7,0,1.5*Math.PI); c.quadraticCurveTo(9,11,17,10); break
                }
                c.stroke()
            }
        }
    }
}
