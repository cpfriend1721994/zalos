pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

T.ComboBox {
    id: control
    property bool measureLabels: true
    property string fontFamilyRole: ""
    function labelOf(item: var): string {
        return control.textRole.length > 0 && typeof item === "object" && item !== null
               ? String(item[control.textRole])
               : String(item);
    }
    Item {
        visible: false
        Repeater {
            id: labelRepeater
            model: control.measureLabels ? control.model : 0
            Text {
                textFormat: Text.PlainText
                required property var modelData
                font: control.font
                color: ThemeManager.textColor
                text: control.labelOf(modelData)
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
        textFormat: Text.PlainText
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
    popup: ZPopupMenu {
        y: control.height + Theme.dp(4)
        minMenuWidth: control.width
        maxMenuWidth: Math.max(control.width, Theme.dp(360))
        contentItem: ListView {
            clip: true
            implicitWidth: Math.ceil(control.longestLabelWidth) + Theme.dp(20)
            implicitHeight: Math.min(Theme.dp(240), contentHeight)
            spacing: Theme.dp(2)
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            T.ScrollBar.vertical: ZScrollBar {}
        }
    }
    delegate: T.ItemDelegate {
        id: row
        required property var modelData
        required property int index
        width: ListView.view ? ListView.view.width : control.width
        height: Theme.dp(34)
        highlighted: control.highlightedIndex === row.index
        contentItem: Text {
            textFormat: Text.PlainText
            text: control.labelOf(row.modelData)
            color: control.currentIndex === row.index ? Theme.zaloBlueTonalText : ThemeManager.textColor
            font.family: control.fontFamilyRole.length > 0 && (row.highlighted || control.currentIndex === row.index)
                         && row.modelData[control.fontFamilyRole] ? row.modelData[control.fontFamilyRole] : control.font.family
            font.pixelSize: control.font.pixelSize
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        leftPadding: Theme.dp(10)
        rightPadding: Theme.dp(10)
        background: Rectangle {
            radius: Theme.radiusSmall
            color: row.highlighted ? ThemeManager.hoverColor
                 : (control.currentIndex === row.index ? ThemeManager.selectedColor : ThemeManager.hoverClearColor)
        }
    }
}
