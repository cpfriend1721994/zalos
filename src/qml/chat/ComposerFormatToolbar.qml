pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: rtfToolbar
    objectName: "formatToolbar"
    required property bool active
    required property string undoShortcut
    required property string redoShortcut
    signal actionTriggered(string st, Item anchor)
    signal closeRequested()
    Layout.preferredHeight: rtfToolbar.active ? Theme.dp(34) : 0
    visible: rtfToolbar.active || Layout.preferredHeight > 0
    clip: true
    color: ThemeManager.cardBackgroundColor

    Behavior on Layout.preferredHeight {
        NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
    }

    ListModel {
        id: fmtToolbarModel
        ListElement { st: "b"; icon: "format_bold"; vi: "In đậm (Ctrl+B)"; en: "Bold (Ctrl+B)" }
        ListElement { st: "i"; icon: "format_italic"; vi: "In nghiêng (Ctrl+I)"; en: "Italic (Ctrl+I)" }
        ListElement { st: "u"; icon: "format_underlined"; vi: "Gạch chân (Ctrl+U)"; en: "Underline (Ctrl+U)" }
        ListElement { st: "s"; icon: "format_strikethrough"; vi: "Gạch ngang (Ctrl+Shift+X)"; en: "Strikethrough (Ctrl+Shift+X)" }
        ListElement { st: "size"; icon: "format_size"; vi: "Cỡ chữ"; en: "Text size" }
        ListElement { st: "color"; icon: "palette"; vi: "Màu chữ"; en: "Text colour" }
        ListElement { st: "lst_1"; icon: "format_list_bulleted"; vi: "Danh sách gạch đầu dòng"; en: "Bulleted list" }
        ListElement { st: "lst_2"; icon: "format_list_numbered"; vi: "Danh sách đánh số"; en: "Numbered list" }
        ListElement { st: "ind_inc"; icon: "format_indent_increase"; vi: "Tăng thụt lề"; en: "Increase indent" }
        ListElement { st: "ind_dec"; icon: "format_indent_decrease"; vi: "Giảm thụt lề"; en: "Decrease indent" }
        ListElement { st: "undo"; icon: "undo"; vi: "Hoàn tác"; en: "Undo" }
        ListElement { st: "redo"; icon: "redo"; vi: "Làm lại"; en: "Redo" }
        ListElement { st: "clear"; icon: "format_clear"; vi: "Xóa định dạng"; en: "Clear formatting" }
    }

    Loader {
        anchors.fill: rtfToolbar
        anchors.leftMargin: Theme.dp(10)
        anchors.rightMargin: Theme.dp(10)
        active: rtfToolbar.active || rtfToolbar.Layout.preferredHeight > 0
        sourceComponent: RowLayout {
            spacing: Theme.dp(4)

            Repeater {
                model: fmtToolbarModel
                delegate: Rectangle {
                    id: fmtButton
                    required property string st
                    required property string icon
                    required property string vi
                    required property string en
                    FormatStateView {
                        id: fmtView
                        source: ZaloClient.composer.active
                    }
                    readonly property string fmtColor: fmtView.color
                    readonly property bool on: fmtButton.st === "lst_1" || fmtButton.st === "lst_2"
                                               ? fmtView.list === fmtButton.st
                                               : fmtButton.st === "ind_inc" ? fmtView.indent > 0
                                               : fmtButton.st === "size" ? fmtView.size !== ""
                                               : fmtButton.st === "color" ? fmtButton.fmtColor !== ""
                                               : fmtView.isOn(fmtButton.st)
                    Layout.preferredWidth: Theme.dp(26)
                    Layout.preferredHeight: Theme.dp(26)
                    radius: Theme.dp(4)
                    color: fmtButton.on ? ThemeManager.selectedColor
                           : fmtMouse.pressed ? ThemeManager.selectedColor
                           : fmtMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    ZIcon {
                        anchors.centerIn: fmtButton
                        name: fmtButton.icon
                        size: 16
                        color: fmtButton.st === "color" && fmtButton.fmtColor.length > 2
                               ? "#" + TextUtils.substring(fmtButton.fmtColor, 2, fmtButton.fmtColor.length)
                               : (fmtButton.on ? ThemeManager.textColor : ThemeManager.secondaryTextColor)
                    }
                    MouseArea {
                        id: fmtMouse
                        anchors.fill: fmtButton
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: rtfToolbar.actionTriggered(fmtButton.st, fmtButton)
                        ZLazyTip {
                            host: fmtMouse
                            shown: fmtMouse.containsMouse
                            openDelay: 300
                            text: I18n.t(fmtButton.vi, fmtButton.en)
                                  + (fmtButton.st === "undo" ? " (" + rtfToolbar.undoShortcut + ")"
                                     : fmtButton.st === "redo" ? " (" + rtfToolbar.redoShortcut + ")" : "")
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }

            ZIconButton {
                objectName: "formatToolbarClose"
                iconName: "close"
                iconSize: 14
                width: Theme.dp(24)
                height: Theme.dp(24)
                tooltip: I18n.t("Tắt định dạng tin nhắn", "Hide message formatting")
                onClicked: rtfToolbar.closeRequested()
            }
        }
    }
}
