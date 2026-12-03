pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Zalos

ComboBox {
    id: control
    property bool measureLabels: true
    property string fontFamilyRole: ""
    Item {
        visible: false
        Repeater {
            id: labelRepeater
            model: control.measureLabels ? control.model : 0
            Text {
                textFormat: Text.PlainText
                required property var modelData
                font: control.font
                text: String(control.textRole.length > 0 ? modelData[control.textRole] : modelData)
            }
        }
    }
    readonly property real longestLabelWidth: {
        let widest = 0;
        for (let i = 0; i < labelRepeater.count; ++i)
            widest = Math.max(widest, labelRepeater.itemAt(i).implicitWidth);
        return widest;
    }
    implicitHeight: Theme.dp(34)
    property real chromeMinimumWidth: Theme.dp(160)
    implicitWidth: Math.max(chromeMinimumWidth, Math.ceil(longestLabelWidth) + Theme.dp(10 + 26 + 8))
    Layout.minimumWidth: implicitWidth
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
            font.family: control.fontFamilyRole.length > 0 && (row.highlighted || control.currentIndex === row.index)
                         && row.modelData[control.fontFamilyRole] ? row.modelData[control.fontFamilyRole] : control.font.family
            font.pixelSize: control.font.pixelSize
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: 4
            color: row.highlighted ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
        }
    }
}
