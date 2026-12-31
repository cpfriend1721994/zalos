pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: control
    property var model: null
    property string textRole: ""
    property string fontFamilyRole: ""
    property string iconRole: ""
    property bool measureLabels: true
    property int currentIndex: 0
    property int highlightedIndex: control.currentIndex
    property real chromeMinimumWidth: Theme.dp(160)
    property font font
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    property int modelRevision: 0
    readonly property int count: VariantRoles.modelCount(control.model) + (control.modelRevision * 0)
    readonly property string displayText: control.modelRevision >= 0 ? VariantRoles.modelTextAt(control.model, control.currentIndex, control.textRole) : ""
    Connections {
        target: VariantRoles.asItemModel(control.model)
        function onModelReset(): void { control.modelRevision += 1; }
        function onRowsInserted(): void { control.modelRevision += 1; }
        function onRowsRemoved(): void { control.modelRevision += 1; }
        function onDataChanged(): void { control.modelRevision += 1; }
    }
    readonly property string currentText: control.displayText
    Component.onCompleted: control.modelRevision += 1
    readonly property bool hovered: comboMouse.containsMouse
    readonly property real availableWidth: Math.max(0, control.width - Theme.dp34)
    readonly property real longestLabelWidth: control.measureLabels && control.count > 0 && control.modelRevision >= 0
        ? TextUtils.maxModelTextWidth(control.model, control.textRole, control.font)
        : 0
    readonly property ZPopupMenu popup: comboPopup
    signal activated(int index)

    function textAt(index: int): string {
        return VariantRoles.modelTextAt(control.model, index, control.textRole);
    }

    property int pendingIndex: -1
    Timer {
        id: pickTimer
        interval: 0
        onTriggered: {
            const idx = control.pendingIndex;
            if (idx < 0) return;
            control.pendingIndex = -1;
            comboPopup.close();
            control.currentIndex = idx;
            control.activated(idx);
        }
    }

    implicitHeight: Theme.dp34
    implicitWidth: Math.max(control.chromeMinimumWidth,
                            Math.ceil(control.longestLabelWidth) + Theme.dp(10 + 26 + 8) + (control.iconRole !== "" ? Theme.dp24 : 0))
    Layout.minimumWidth: control.implicitWidth
    focus: true

    Keys.onDownPressed: function(event: KeyEvent): void {
        if (control.count <= 0) return;
        const next = Math.min(control.count - 1, control.currentIndex + 1);
        if (next !== control.currentIndex) { control.currentIndex = next; control.activated(next); }
        event.accepted = true;
    }
    Keys.onUpPressed: function(event: KeyEvent): void {
        if (control.count <= 0) return;
        const next = Math.max(0, control.currentIndex - 1);
        if (next !== control.currentIndex) { control.currentIndex = next; control.activated(next); }
        event.accepted = true;
    }
    Keys.onReturnPressed: function(event: KeyEvent): void { comboPopup.toggle(); event.accepted = true; }
    Keys.onSpacePressed: function(event: KeyEvent): void { comboPopup.toggle(); event.accepted = true; }

    Rectangle {
        anchors.fill: control
        radius: Theme.radiusSmall
        color: control.hovered ? ThemeManager.controlFillHoverColor : ThemeManager.controlFillColor
        border.color: control.activeFocus || comboPopup.visible ? Theme.zaloBlue : ThemeManager.controlBorderColor
        border.width: 1
    }

    RowLayout {
        anchors.fill: control
        spacing: Theme.dp8
        ZIcon {
            id: comboIcon
            objectName: "comboIcon"
            visible: control.iconRole !== "" && comboIcon.name !== ""
            Layout.leftMargin: Theme.dp10
            Layout.alignment: Qt.AlignVCenter
            name: control.modelRevision >= 0 ? VariantRoles.indexedRoleText(control.model, control.currentIndex, control.iconRole) : ""
            size: 16
            color: ThemeManager.iconColor
        }
        Text {
            Layout.fillWidth: true
            Layout.leftMargin: control.iconRole !== "" ? 0 : Theme.dp10
            Layout.rightMargin: Theme.dp26
            Layout.alignment: Qt.AlignVCenter
            textFormat: Text.PlainText
            text: control.displayText
            font: control.font
            color: ThemeManager.textColor
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    ZIcon {
        anchors.right: control.right
        anchors.rightMargin: Theme.dp8
        anchors.verticalCenter: control.verticalCenter
        name: "chevron_down"
        size: 14
        color: ThemeManager.secondaryTextColor
    }

    MouseArea {
        id: comboMouse
        anchors.fill: control
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            control.forceActiveFocus();
            control.highlightedIndex = control.currentIndex;
            comboPopup.toggle();
        }
    }

    ZPopupMenu {
        id: comboPopup
        y: control.height + Theme.dp4
        minMenuWidth: control.width
        maxMenuWidth: Math.max(control.width, Theme.dp(360))
        contentItem: ListView {
            id: popupList
            clip: true
            reuseItems: true
            implicitWidth: Math.ceil(control.longestLabelWidth) + Theme.dp20 + (control.iconRole !== "" ? Theme.dp24 : 0)
            implicitHeight: Math.min(Theme.dp(240), popupList.contentHeight)
            spacing: Theme.dp2
            model: comboPopup.visible ? control.model : null
            currentIndex: control.highlightedIndex
            ZScroll.vertical: ZScrollBar {}
            delegate: ZTile {
                id: row
                objectName: "comboBoxItem"
                required property int index
                ListView.onPooled: row.reusing = true
                ListView.onReused: row.reusing = false
                width: row.ListView.view ? row.ListView.view.width : control.width
                height: Theme.dp34
                radius: Theme.radiusSmall
                selected: control.currentIndex === row.index && !row.highlighted && !row.pointed
                highlighted: control.highlightedIndex === row.index
                readonly property bool pointed: row.hovered && !row.reusing
                leftAligned: true
                leftInset: Theme.dp10
                rightInset: Theme.dp10
                itemSpacing: Theme.dp8
                iconName: control.iconRole !== "" && control.modelRevision >= 0
                          ? VariantRoles.indexedRoleText(control.model, row.index, control.iconRole) : ""
                iconColor: control.currentIndex === row.index ? Theme.zaloBlueTonalText : ThemeManager.iconColor
                text: control.modelRevision >= 0 ? control.textAt(row.index) : ""
                fontPx: control.font.pixelSize
                fontFamily: control.modelRevision >= 0
                            ? VariantRoles.familyAt(control.model, row.index, control.fontFamilyRole, row.pointed || control.currentIndex === row.index, control.font.family)
                            : control.font.family
                onClicked: {
                    control.pendingIndex = row.index;
                    pickTimer.start();
                }
            }
        }
    }
}
