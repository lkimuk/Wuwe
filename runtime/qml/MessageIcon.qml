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
        } else if (name === "chevron") {
            c.lineWidth = 1.9
            c.moveTo(5.5, 3); c.lineTo(10.5, 8); c.lineTo(5.5, 13)
        } else if (name === "plus") {
            c.moveTo(2, 8); c.lineTo(14, 8); c.moveTo(8, 2); c.lineTo(8, 14)
        } else if (name === "branch") {
            c.lineWidth = 1.45
            for (const [x, y] of [[4, 3], [4, 13], [12, 3]]) {
                c.moveTo(x + 1.8, y); c.arc(x, y, 1.8, 0, Math.PI * 2)
            }
            c.moveTo(4, 5); c.lineTo(4, 11)
            c.moveTo(12, 5); c.bezierCurveTo(12, 9, 4, 6.5, 4, 11)
        } else if (name === "shield") {
            c.lineWidth = 1.35
            c.moveTo(8, 1.2); c.lineTo(14, 3.4); c.lineTo(14, 7)
            c.quadraticCurveTo(14, 12, 8, 14.8); c.quadraticCurveTo(2, 12, 2, 7)
            c.lineTo(2, 3.4); c.closePath()
            c.moveTo(5.4, 7.6); c.lineTo(7.3, 9.5); c.lineTo(10.8, 5.8)
        } else if (name === "local") {
            c.lineWidth = 1.35
            c.roundedRect(2.5, 2.5, 11, 8, 1.3, 1.3)
            c.moveTo(2.5, 10.5); c.lineTo(1, 13); c.lineTo(15, 13); c.lineTo(13.5, 10.5)
        } else if (name === "settings") {
            c.lineWidth = 1.3
            c.arc(8, 8, 2.3, 0, Math.PI * 2)
            for (let i = 0; i < 32; ++i) {
                const angle = Math.PI * (i - 0.5) / 16
                const radius = i % 4 < 2 ? 7.1 : 5.5
                const x = 8 + radius * Math.cos(angle), y = 8 + radius * Math.sin(angle)
                if (i === 0) c.moveTo(x, y)
                else c.lineTo(x, y)
            }
            c.closePath()
        } else if (name === "compose") {
            c.lineWidth = 1.3
            c.moveTo(8, 2); c.lineTo(3.5, 2); c.quadraticCurveTo(1.5, 2, 1.5, 4)
            c.lineTo(1.5, 12.5); c.quadraticCurveTo(1.5, 14.5, 3.5, 14.5)
            c.lineTo(12, 14.5); c.quadraticCurveTo(14, 14.5, 14, 12.5); c.lineTo(14, 8)
            c.moveTo(6, 10); c.lineTo(6.6, 7.5); c.lineTo(13, 1.1); c.lineTo(14.9, 3); c.lineTo(8.5, 9.4); c.closePath()
        } else if (name === "search") {
            c.lineWidth = 1.4
            c.arc(6.8, 6.8, 5.1, 0, Math.PI * 2); c.moveTo(10.6, 10.6); c.lineTo(14.5, 14.5)
        } else if (name === "pin") {
            c.lineWidth = 1.3
            c.moveTo(9, 1); c.lineTo(15, 7); c.lineTo(12.5, 7.5); c.lineTo(9.5, 10.5)
            c.lineTo(9, 14); c.lineTo(2, 7); c.lineTo(5.5, 6.5); c.lineTo(8.5, 3.5); c.closePath()
            c.moveTo(5.5, 10.5); c.lineTo(1, 15)
        } else if (name === "eye" || name === "hide") {
            c.lineWidth = 1.3
            c.moveTo(1, 8); c.quadraticCurveTo(8, -2, 15, 8); c.quadraticCurveTo(8, 18, 1, 8)
            c.moveTo(10, 8); c.arc(8, 8, 2, 0, Math.PI * 2)
            if (name === "hide") { c.moveTo(2, 1.5); c.lineTo(14, 14.5) }
        } else if (name === "dot") {
            c.arc(8, 8, 3.5, 0, Math.PI * 2); c.fill(); return
        } else if (name === "folder-add") {
            c.lineWidth = 1.3
            c.moveTo(7, 13.5); c.lineTo(2, 13.5); c.quadraticCurveTo(1, 13.5, 1, 12.5)
            c.lineTo(1, 3); c.quadraticCurveTo(1, 2, 2, 2); c.lineTo(6, 2); c.lineTo(8, 4)
            c.lineTo(14, 4); c.quadraticCurveTo(15, 4, 15, 5); c.lineTo(15, 7)
            c.moveTo(9, 11.5); c.lineTo(15, 11.5); c.moveTo(12, 8.5); c.lineTo(12, 14.5)
        } else if (name === "folder" || name === "folder-open") {
            c.lineWidth = 1.2
            c.moveTo(1, 12.5); c.lineTo(1, 3.5); c.quadraticCurveTo(1, 2.5, 2, 2.5)
            c.lineTo(6, 2.5); c.lineTo(8, 4.5); c.lineTo(13, 4.5); c.quadraticCurveTo(14, 4.5, 14, 5.5)
            if (name === "folder-open") {
                c.moveTo(1, 13); c.lineTo(3.5, 7); c.lineTo(15, 7); c.lineTo(12.5, 13)
            } else {
                c.lineTo(14, 13)
            }
            c.lineTo(1, 13)
        } else if (name === "trash") {
            c.moveTo(1, 4); c.lineTo(15, 4); c.moveTo(6, 1); c.lineTo(10, 1)
            c.moveTo(3, 4); c.lineTo(4, 15); c.lineTo(12, 15); c.lineTo(13, 4)
            c.moveTo(6.5, 7); c.lineTo(6.5, 12); c.moveTo(9.5, 7); c.lineTo(9.5, 12)
        } else if (name === "close") {
            c.moveTo(2, 2); c.lineTo(14, 14); c.moveTo(14, 2); c.lineTo(2, 14)
        } else if (name === "play") {
            c.moveTo(3, 2.6); c.quadraticCurveTo(3, 1, 4.5, 1.9)
            c.lineTo(13.4, 7.1); c.quadraticCurveTo(14.9, 8, 13.4, 8.9)
            c.lineTo(4.5, 14.1); c.quadraticCurveTo(3, 15, 3, 13.4); c.closePath()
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
