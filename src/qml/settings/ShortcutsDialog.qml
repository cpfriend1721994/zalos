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

    readonly property var shortcutGroups: [
        {
            title: I18n.t("Trò chuyện", "Conversations"),
            commands: ["chat.next", "chat.previous", "chat.pinned1", "chat.pinned2", "chat.pinned3", "chat.pinned4", "chat.pinned5", "chat.search", "chat.find"],
            extras: []
        },
        {
            title: I18n.t("Chỉnh sửa", "Editing"),
            commands: ["edit.undo", "edit.redo", "edit.cut", "edit.copy", "edit.paste", "edit.selectAll"],
            extras: []
        },
        {
            title: I18n.t("Soạn tin", "Composer"),
            commands: ["composer.replyPrevious", "composer.replyNext", "composer.voice"],
            extras: []
        },
        {
            title: I18n.t("Cuộc gọi", "Calls"),
            commands: ["call.answer", "call.decline", "call.toggleMic", "call.toggleCamera", "call.hangup"],
            extras: []
        },
        {
            title: I18n.t("Giao diện & ứng dụng", "Interface & app"),
            commands: ["privacy.antiPeeking", "app.zoomIn", "app.zoomOut", "app.zoomReset", "app.lock", "app.screenshot", "app.hide", "app.quit", "app.shortcuts"],
            extras: [
                { label: I18n.t("Phóng to / thu nhỏ giao diện", "Zoom interface in / out"), combos: [I18n.t("Ctrl+Cuộn chuột", "Ctrl+Scroll")] },
                { label: I18n.t("Đóng cửa sổ đang mở", "Close the open dialog"), combos: ["Esc"] }
            ]
        }
    ]

    readonly property var allGroups: root.groupsWithUncategorized()
    readonly property var leftGroups: root.twoColumns ? root.allGroups.slice(0, 2) : root.allGroups
    readonly property var rightGroups: root.twoColumns ? root.allGroups.slice(2) : []

    function labelFor(command: string): string {
        switch (command) {
        case "chat.next": return I18n.t("Hội thoại tiếp theo", "Next conversation");
        case "chat.previous": return I18n.t("Hội thoại trước", "Previous conversation");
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

    function isGrouped(command: string): bool {
        for (let g = 0; g < root.shortcutGroups.length; ++g) {
            if (root.shortcutGroups[g].commands.indexOf(command) >= 0)
                return true;
        }
        return false;
    }

    function groupsWithUncategorized(): var {
        const others = [];
        const all = ZaloClient.shortcuts.commands();
        for (let i = 0; i < all.length; ++i) {
            if (!root.isGrouped(all[i]))
                others.push(all[i]);
        }
        if (others.length === 0)
            return root.shortcutGroups;
        return root.shortcutGroups.concat([{ title: I18n.t("Khác", "Other"), commands: others, extras: [] }]);
    }

    function groupHasKeys(commands: var): bool {
        for (let i = 0; i < commands.length; ++i) {
            if (ZaloClient.shortcuts.keys(commands[i]).length > 0)
                return true;
        }
        return false;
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
            model: combo.keysText.endsWith("++")
                   ? combo.keysText.slice(0, combo.keysText.length - 2).split("+").concat(["+"])
                   : combo.keysText.split("+")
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
        required property var modelData
        visible: root.groupHasKeys(group.modelData.commands) || group.modelData.extras.length > 0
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
                text: group.modelData.title
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                font.weight: Font.DemiBold
                color: ThemeManager.secondaryTextColor
            }

            Repeater {
                model: group.modelData.commands
                delegate: ShortcutRow {
                    id: entry
                    required property string modelData
                    width: content.width
                    visible: entry.combos.length > 0
                    label: root.labelFor(entry.modelData)
                    combos: ZaloClient.shortcuts.keys(entry.modelData)
                }
            }

            Repeater {
                model: group.modelData.extras
                delegate: ShortcutRow {
                    required property var modelData
                    width: content.width
                    label: modelData.label
                    combos: modelData.combos
                }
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

                ZIcon { name: "info"; size: 20; color: Theme.zaloBlue }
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
                            model: root.leftGroups
                            delegate: ShortcutGroup {
                                width: leftColumn.width
                            }
                        }
                    }

                    Column {
                        id: rightColumn
                        visible: root.rightGroups.length > 0
                        width: columns.columnWidth
                        spacing: Theme.dp(16)

                        Repeater {
                            model: root.rightGroups
                            delegate: ShortcutGroup {
                                width: rightColumn.width
                            }
                        }
                    }
                }
            }
        }
    }
}
