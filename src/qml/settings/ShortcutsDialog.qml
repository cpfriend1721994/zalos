pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    id: root
    objectName: "shortcutsDialog"
    anchors.fill: parent

    signal closeRequested()

    readonly property bool twoColumns: root.width >= Theme.dp(760)

    ShortcutLayout {
        id: shortcutLayout
        shortcuts: ZaloClient.shortcuts
    }

    function labelFor(command: string): string {
        switch (command) {
        case "chat.next": return I18n.t("Hội thoại tiếp theo", "Next conversation");
        case "chat.previous": return I18n.t("Hội thoại trước", "Previous conversation");
        case "chat.nextPane": return I18n.t("Chuyển sang khung kế tiếp", "Move to next pane");
        case "chat.previousPane": return I18n.t("Chuyển về khung trước", "Move to previous pane");
        case "chat.pinned1": return I18n.t("Mở hội thoại ghim thứ 1", "Open pinned chat 1");
        case "chat.pinned2": return I18n.t("Mở hội thoại ghim thứ 2", "Open pinned chat 2");
        case "chat.pinned3": return I18n.t("Mở hội thoại ghim thứ 3", "Open pinned chat 3");
        case "chat.pinned4": return I18n.t("Mở hội thoại ghim thứ 4", "Open pinned chat 4");
        case "chat.pinned5": return I18n.t("Mở hội thoại ghim thứ 5", "Open pinned chat 5");
        case "chat.search": return I18n.t("Tìm kiếm", "Search");
        case "chat.find": return I18n.t("Tìm trong hội thoại", "Find in conversation");
        case "composer.replyPrevious": return I18n.t("Trả lời tin nhắn trước", "Reply to previous message");
        case "composer.replyNext": return I18n.t("Trả lời tin nhắn sau", "Reply to next message");
        case "composer.voice": return I18n.t("Ghi âm tin nhắn thoại", "Record a voice message");
        case "call.answer": return I18n.t("Trả lời cuộc gọi", "Answer call");
        case "call.decline": return I18n.t("Từ chối cuộc gọi", "Decline call");
        case "call.toggleMic": return I18n.t("Bật/tắt micro trong cuộc gọi", "Mute or unmute during a call");
        case "call.toggleCamera": return I18n.t("Bật/tắt camera trong cuộc gọi", "Turn camera on or off during a call");
        case "call.hangup": return I18n.t("Kết thúc cuộc gọi", "End call");
        case "privacy.antiPeeking": return I18n.t("Bật/tắt chống nhìn trộm", "Toggle anti-peeking");
        case "app.zoomIn": return I18n.t("Phóng to giao diện", "Zoom in interface");
        case "app.zoomOut": return I18n.t("Thu nhỏ giao diện", "Zoom out interface");
        case "app.zoomReset": return I18n.t("Đặt lại tỉ lệ giao diện (100%)", "Reset interface scale (100%)");
        case "app.lock": return I18n.t("Khóa Zalos", "Lock Zalos");
        case "app.screenshot": return I18n.t("Chụp màn hình", "Take a screenshot");
        case "app.screenshotWindow": return I18n.t("Chụp cửa sổ Zalos", "Capture Zalos window");
        case "app.hide": return I18n.t("Ẩn cửa sổ", "Hide window");
        case "app.quit": return I18n.t("Thoát Zalos", "Quit Zalos");
        case "app.shortcuts": return I18n.t("Xem phím tắt", "Show keyboard shortcuts");
        case "edit.undo": return I18n.t("Hoàn tác", "Undo");
        case "edit.redo": return I18n.t("Làm lại", "Redo");
        case "edit.cut": return I18n.t("Cắt", "Cut");
        case "edit.copy": return I18n.t("Sao chép", "Copy");
        case "edit.paste": return I18n.t("Dán", "Paste");
        case "edit.selectAll": return I18n.t("Chọn tất cả", "Select all");
        }
        return command;
    }

    function groupTitle(key: string): string {
        switch (key) {
        case "chat": return I18n.t("Trò chuyện", "Conversations");
        case "edit": return I18n.t("Chỉnh sửa", "Editing");
        case "composer": return I18n.t("Soạn tin", "Composer");
        case "call": return I18n.t("Cuộc gọi", "Calls");
        case "interface": return I18n.t("Giao diện & ứng dụng", "Interface & app");
        }
        return I18n.t("Khác", "Other");
    }

    ZModalScrim {
        onDismissed: root.closeRequested()
    }

    component KeyChip: Rectangle {
        id: chip
        property string label: ""
        implicitWidth: Math.max(Theme.dp(24), chipText.implicitWidth + Theme.dp(12))
        implicitHeight: Theme.dp(24)
        radius: Theme.dp(5)
        color: ThemeManager.inputFillColor
        border.color: ThemeManager.borderColor
        border.width: 1

        Text {
            textFormat: Text.PlainText
            id: chipText
            anchors.centerIn: parent
            text: chip.label
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
            color: ThemeManager.textColor
        }
    }

    component KeyCombo: Row {
        id: combo
        property string keysText: ""
        spacing: 3

        Repeater {
            model: shortcutLayout.chipsFor(combo.keysText)
            delegate: KeyChip {
                required property string modelData
                label: modelData
            }
        }
    }

    component ShortcutRow: RowLayout {
        id: shortcutRow
        property string label: ""
        property list<string> combos: []
        spacing: 12

        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            text: shortcutRow.label
            elide: Text.ElideRight
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }

        Row {
            spacing: 8

            Repeater {
                model: shortcutRow.combos
                delegate: KeyCombo {
                    required property string modelData
                    keysText: modelData
                }
            }
        }
    }

    component ShortcutGroup: Rectangle {
        id: group
        required property ShortcutGroupView groupData
        visible: group.groupData.hasKeys || group.groupData.key === "interface"
        implicitHeight: content.implicitHeight + Theme.dp(24)
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor

        Column {
            id: content
            anchors.fill: parent
            anchors.margins: Theme.dp(12)
            spacing: 6

            Text {
                textFormat: Text.PlainText
                text: root.groupTitle(group.groupData.key)
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                font.weight: Font.DemiBold
                color: ThemeManager.secondaryTextColor
            }

            Repeater {
                model: group.groupData.commands
                delegate: ShortcutRow {
                    id: entry
                    required property ShortcutCommandView modelData
                    width: content.width
                    visible: entry.combos.length > 0
                    label: root.labelFor(entry.modelData.command)
                    combos: entry.modelData.keys
                }
            }

            ShortcutRow {
                width: content.width
                visible: group.groupData.key === "interface"
                label: I18n.t("Phóng to / thu nhỏ giao diện", "Zoom interface in / out")
                combos: [I18n.t("Ctrl+Cuộn chuột", "Ctrl+Scroll")]
            }

            ShortcutRow {
                width: content.width
                visible: group.groupData.key === "interface"
                label: I18n.t("Đóng cửa sổ đang mở", "Close the open dialog")
                combos: ["Esc"]
            }
        }
    }

    Rectangle {
        objectName: "shortcutsDialogCard"
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.dp(32), root.twoColumns ? Theme.dp(760) : Theme.dp(520))
        height: Math.min(root.height - Theme.dp(40), Theme.dp(660))
        radius: Theme.dp(12)
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        MouseArea { anchors.fill: parent }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Theme.dp(20)
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ZIcon { name: "keyboard"; size: 20; color: Theme.zaloBlue }
                Text {
                    Layout.fillWidth: true
                    text: I18n.t("Phím tắt", "Keyboard shortcuts")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }
                ZIconButton {
                    iconName: "close"
                    iconSize: 16
                    tooltip: I18n.t("Đóng", "Close")
                    onClicked: root.closeRequested()
                }
            }

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: I18n.t("Có thể đổi phím tắt trong tệp shortcuts-custom.json ở thư mục cấu hình Zalos.",
                             "Shortcuts can be changed in shortcuts-custom.json in the Zalos config folder.")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }

            Flickable {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: width
                contentHeight: columns.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                T.ScrollBar.vertical: ZScrollBar { width: 6 }

                Row {
                    id: columns
                    width: parent.width
                    spacing: Theme.dp(24)

                    readonly property real columnWidth: root.twoColumns ? Math.floor((columns.width - columns.spacing) / 2) : columns.width

                    Column {
                        id: leftColumn
                        width: columns.columnWidth
                        spacing: Theme.dp(16)

                        Repeater {
                            model: root.twoColumns ? Math.min(2, shortcutLayout.groupCount) : shortcutLayout.groupCount
                            delegate: ShortcutGroup {
                                required property int index
                                groupData: shortcutLayout.groupAt(index)
                                width: leftColumn.width
                            }
                        }
                    }

                    Column {
                        id: rightColumn
                        visible: root.twoColumns && shortcutLayout.groupCount > 2
                        width: columns.columnWidth
                        spacing: Theme.dp(16)

                        Repeater {
                            model: root.twoColumns ? Math.max(0, shortcutLayout.groupCount - 2) : 0
                            delegate: ShortcutGroup {
                                required property int index
                                groupData: shortcutLayout.groupAt(index + 2)
                                width: rightColumn.width
                            }
                        }
                    }
                }
            }
        }
    }
}
