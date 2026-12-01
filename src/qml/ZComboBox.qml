pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Zalos

ComboBox {
    id: control
    implicitHeight: Theme.dp(34)
    implicitWidth: Theme.dp(160)
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody

    background: Rectangle {
        radius: Theme.radiusSmall
        color: control.hovered ? ThemeManager.controlFillHoverColor : ThemeManager.controlFillColor
        border.color: control.activeFocus || control.popup.visible ? Theme.zaloBlue : ThemeManager.controlBorderColor
        border.width: 1
    }
    contentItem: Text {
        leftPadding: Theme.dp(10)
        rightPadding: Theme.dp(26)
        text: control.displayText
        font: control.font
        color: ThemeManager.textColor
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: ZIcon {
        anchors.right: parent.right
        anchors.rightMargin: Theme.dp(8)
        anchors.verticalCenter: parent.verticalCenter
        name: "chevron_down"
        size: 14
        color: ThemeManager.secondaryTextColor
    }
    popup: Popup {
        y: control.height + Theme.dp(4)
        width: control.width
        padding: Theme.dp(4)
        contentItem: ListView {
            clip: true
            implicitHeight: Math.min(Theme.dp(240), contentHeight)
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator { }
        }
        background: Rectangle {
            radius: Theme.radiusSmall
            color: ThemeManager.surfaceColor
            border.color: ThemeManager.borderColor
            border.width: 1
        }
    }
    delegate: ItemDelegate {
        id: row
        required property var modelData
        required property int index
        width: control.width - Theme.dp(8)
        height: Theme.dp(32)
        highlighted: control.highlightedIndex === row.index
        contentItem: Text {
            text: control.textRole.length > 0 ? row.modelData[control.textRole] : row.modelData
            color: control.currentIndex === row.index ? Theme.zaloBlue : ThemeManager.textColor
            font: control.font
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: 4
            color: row.highlighted ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
        }
    }
}
