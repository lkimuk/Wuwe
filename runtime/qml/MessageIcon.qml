import QtQuick

Canvas {
    id: glyph
    required property string name
    required property color color
    onNameChanged: requestPaint()
    onColorChanged: requestPaint()
    onPaint: {
        const c = getContext("2d")
        c.reset(); c.scale(width / 16, height / 16)
        c.strokeStyle = color; c.fillStyle = color
        c.lineWidth = 1.6; c.lineCap = "round"; c.lineJoin = "round"
        c.beginPath()
        if (name === "runtime-more") {
            for (const x of [2.5, 8, 13.5]) {
                c.moveTo(x + 1.4, 8); c.arc(x, 8, 1.4, 0, 2 * Math.PI)
            }
            c.fill(); return
        } else if (name === "trash") {
            c.moveTo(1, 4); c.lineTo(15, 4); c.moveTo(6, 1); c.lineTo(10, 1)
            c.moveTo(3, 4); c.lineTo(4, 15); c.lineTo(12, 15); c.lineTo(13, 4)
            c.moveTo(6.5, 7); c.lineTo(6.5, 12); c.moveTo(9.5, 7); c.lineTo(9.5, 12)
        } else if (name === "close") {
            c.moveTo(2, 2); c.lineTo(14, 14); c.moveTo(14, 2); c.lineTo(2, 14)
        } else if (name === "copy") {
            c.roundedRect(5, 5, 10, 10, 2, 2)
            c.moveTo(2, 11); c.lineTo(1, 10); c.lineTo(1, 3); c.quadraticCurveTo(1, 1, 3, 1); c.lineTo(10, 1); c.lineTo(11, 2)
        } else if (name === "pencil") {
            c.moveTo(1, 15); c.lineTo(2, 11); c.lineTo(12, 1); c.lineTo(15, 4); c.lineTo(5, 14); c.closePath()
            c.moveTo(10, 3); c.lineTo(13, 6)
        } else if (name === "check") {
            c.moveTo(1, 8); c.lineTo(6, 13); c.lineTo(15, 3)
        } else {
            c.moveTo(2, 4); c.lineTo(6, 8); c.lineTo(2, 12); c.moveTo(8, 12); c.lineTo(14, 12)
        }
        c.stroke()
    }
}
