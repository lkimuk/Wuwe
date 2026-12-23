import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ComboBox {
    required property var theme
    id: comboRoot

    implicitWidth: 260
    implicitHeight: 32
    leftPadding: 0
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0
    font.pixelSize: 13
    hoverEnabled: true

    contentItem: Text {
        leftPadding: 9
        rightPadding: 26
        textFormat: Text.PlainText
        text: comboRoot.displayText
        color: theme.primaryTextColor
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        font: comboRoot.font
    }

    indicator: Canvas {
        id: settingsComboChevron

        x: comboRoot.width - width - 10
        y: Math.round((comboRoot.height - height) / 2)
        width: 9
        height: 6
        opacity: comboRoot.enabled ? 1.0 : 0.45

        Connections {
            target: comboRoot.popup

            function onVisibleChanged() {
                settingsComboChevron.requestPaint()
            }
        }

        onPaint: {
            const context = getContext("2d")
            context.reset()
            context.lineWidth = 1.6
            context.lineCap = "round"
            context.lineJoin = "round"
            context.strokeStyle = theme.secondaryTextColor
            context.beginPath()
            if (comboRoot.popup.visible) {
                context.moveTo(1, 5)
                context.lineTo(width / 2, 1)
                context.lineTo(width - 1, 5)
            } else {
                context.moveTo(1, 1)
                context.lineTo(width / 2, 5)
                context.lineTo(width - 1, 1)
            }
            context.stroke()
        }
    }

    background: Rectangle {
        radius: 8
        color: comboRoot.hovered || comboRoot.popup.visible
               ? (theme.darkTheme ? "#353535" : "#f0f1f3")
               : theme.inputColor
        border.width: 1
        border.color: comboRoot.activeFocus || comboRoot.popup.visible
                      ? theme.inputFocusColor
                      : theme.borderColor
    }

    delegate: ItemDelegate {
        id: comboDelegate

        required property int index
        required property var model
        required property var modelData

        width: comboRoot.width
        height: 28
        padding: 0
        highlighted: comboRoot.highlightedIndex === index

        contentItem: Text {
            leftPadding: 9
            rightPadding: 9
            textFormat: Text.PlainText
            text: comboRoot.delegateText(comboDelegate.model, comboDelegate.modelData)
            color: comboDelegate.enabled ? theme.primaryTextColor : theme.subtleTextColor
            font: comboRoot.font
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: 8
            color: comboDelegate.highlighted
                   ? (theme.darkTheme ? "#383838" : "#ecedef")
                   : comboDelegate.hovered
                     ? theme.rowHoverColor
                     : theme.inputColor
        }
    }

    popup: Popup {
        y: comboRoot.height + 4
        width: comboRoot.width
        implicitHeight: Math.min(contentItem.implicitHeight + 10, 220)
        padding: 5
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

        contentItem: ListView {
            implicitHeight: contentHeight
            clip: true
            model: comboRoot.popup.visible ? comboRoot.delegateModel : null
            currentIndex: comboRoot.highlightedIndex
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }
        }

        background: Rectangle {
            radius: 12
            color: theme.inputColor
            border.width: 1
            border.color: theme.borderColor
        }
    }

    function delegateText(model, modelData) {
        const role = comboRoot.textRole || ""
        if (role.length > 0
                && model !== null
                && model !== undefined
                && model[role] !== undefined
                && model[role] !== null) {
            return model[role]
        }
        if (role && modelData && modelData[role] !== undefined) return modelData[role]
        return modelData === null || modelData === undefined ? "" : modelData
    }
}
