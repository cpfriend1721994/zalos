pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

FocusScope {
    id: box

    property alias text: field.text
    property alias placeholderText: field.placeholderText
    property alias placeholderTextColor: field.placeholderTextColor
    property alias placeholderOnFocus: field.placeholderOnFocus
    property alias font: field.font
    readonly property alias length: field.length
    readonly property alias preeditText: field.preeditText
    property alias cursorPosition: field.cursorPosition
    readonly property alias input: field
    readonly property alias searchIcon: icon
    property alias iconOverlay: icon.data
    property bool showIcon: true
    property real iconSize: 16
    property color iconColor: ThemeManager.secondaryTextColor
    property real startInset: Theme.dp10
    property real iconGap: Theme.dp6
    property real endInset: Theme.dp10
    property color fillColor: ThemeManager.pinnedColor
    property color focusFillColor: ThemeManager.surfaceColor
    property color idleBorderColor: "transparent"
    property color focusBorderColor: Theme.zaloBlue
    property real borderWidth: 1
    property real cornerRadius: Theme.dp8
    property bool clearable: false
    property string clearObjectName: ""
    property real clearSize: Theme.dp28
    property real clearInset: Theme.dp4
    property real clearGap: 4
    property int clearIconSize: 12
    property color clearIconColor: ThemeManager.secondaryTextColor
    property string clearTooltip: I18n.t("Xóa tìm kiếm", "Clear search")
    property bool refocusOnClear: true
    property bool resetInputMethodOnClear: false
    property bool focusOnBoxPress: false
    property string boxObjectName: ""
    property int debounceInterval: 150
    readonly property bool hasInput: field.length > 0 || field.preeditText !== ""
    property bool clearOffered: box.hasInput

    signal accepted()
    signal textEdited()
    signal searchRequested(string query)
    signal cleared()

    function clear(): void {
        if (box.resetInputMethodOnClear) InputMethodControl.reset();
        field.text = "";
        if (box.refocusOnClear) field.forceActiveFocus();
        box.cleared();
    }

    function selectAll(): void {
        field.selectAll();
    }

    implicitWidth: row.implicitWidth + row.anchors.leftMargin + row.anchors.rightMargin
    implicitHeight: Theme.dp36

    Rectangle {
        anchors.fill: box
        radius: box.cornerRadius
        color: field.activeFocus ? box.focusFillColor : box.fillColor
        border.color: field.activeFocus ? box.focusBorderColor : box.idleBorderColor
        border.width: box.borderWidth
    }

    MouseArea {
        objectName: box.boxObjectName
        anchors.fill: box
        enabled: box.focusOnBoxPress
        cursorShape: Qt.IBeamCursor
        acceptedButtons: Qt.LeftButton
        onPressed: field.forceActiveFocus()
    }

    Timer {
        id: debounce
        interval: box.debounceInterval
        onTriggered: box.searchRequested(field.text)
    }

    RowLayout {
        id: row
        anchors.fill: box
        anchors.leftMargin: box.startInset
        anchors.rightMargin: clearButton.visible ? box.clearInset : box.endInset
        spacing: 0

        ZIcon {
            id: icon
            visible: box.showIcon
            name: "search"
            size: box.iconSize
            color: box.iconColor
        }

        ZTextField {
            id: field
            focus: true
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: box.showIcon ? box.iconGap : 0
            Layout.rightMargin: clearButton.visible ? box.clearGap : 0
            leftPadding: 0
            rightPadding: 0
            clip: true
            framed: false
            font.pixelSize: Theme.fontCompact
            placeholderTextColor: ThemeManager.secondaryTextColor
            placeholderOnFocus: false
            onAccepted: box.accepted()
            onTextEdited: box.textEdited()
            onTextChanged: {
                if (box.debounceInterval <= 0) return;
                if (field.text === "") {
                    debounce.stop();
                    box.searchRequested("");
                } else {
                    debounce.restart();
                }
            }
        }

        ZIconButton {
            id: clearButton
            objectName: box.clearObjectName
            visible: box.clearable && box.clearOffered
            Layout.preferredWidth: box.clearSize
            Layout.preferredHeight: box.clearSize
            width: box.clearSize
            height: box.clearSize
            iconName: "close"
            iconSize: box.clearIconSize
            iconColor: box.clearIconColor
            tooltip: box.clearTooltip
            onClicked: box.clear()
        }
    }
}
