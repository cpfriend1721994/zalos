pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: notificationsTab
    property var systemSounds
    spacing: 18

    OptionListModel { id: messageSoundOptions }
    OptionListModel { id: ringtoneOptions }
    OptionListModel { id: ringbackOptions }

    function appendCustomSound(list: OptionListModel, key: string): void {
        if (key.length === 0 || list.indexOfValue(key) >= 0) return;
        const name = ZaloClient.customSoundLabel(key);
        if (name !== "") list.append(key, I18n.t("Tệp tùy chỉnh: %1", "Custom: %1").arg(name));
    }

    function refreshSoundOptions(): void {
        messageSoundOptions.clear();
        messageSoundOptions.append("pop", I18n.t("Bong bóng pop", "Pop"));
        messageSoundOptions.append("bubble", I18n.t("Bọt nước", "Bubble"));
        messageSoundOptions.append("chime", I18n.t("Chuông thanh", "Chime"));
        messageSoundOptions.append("bell", I18n.t("Chuông ngân", "Bell"));
        messageSoundOptions.append("digital", I18n.t("Kỹ thuật số", "Digital"));
        messageSoundOptions.append("positive", I18n.t("Tích cực", "Positive"));
        messageSoundOptions.append("confirm", I18n.t("Xác nhận", "Confirm"));
        messageSoundOptions.append("magic", I18n.t("Phép thuật", "Magic"));
        messageSoundOptions.appendKeyLabelRows(notificationsTab.systemSounds);
        notificationsTab.appendCustomSound(messageSoundOptions, ZaloClient.selectedNotiSound);

        ringtoneOptions.clear();
        ringtoneOptions.append("classic", I18n.t("Điện thoại văn phòng (mặc định)", "Classic (default)"));
        ringtoneOptions.append("marimba", I18n.t("Marimba du dương", "Marimba"));
        ringtoneOptions.append("digital_ring", I18n.t("Chuông kỹ thuật số", "Digital Ring"));
        ringtoneOptions.append("soft", I18n.t("Giai điệu nhẹ nhàng", "Soft"));
        ringtoneOptions.appendKeyLabelRows(notificationsTab.systemSounds);
        notificationsTab.appendCustomSound(ringtoneOptions, ZaloClient.selectedRingtone);

        ringbackOptions.clear();
        ringbackOptions.append("classic", I18n.t("Điện thoại văn phòng (mặc định)", "Classic (default)"));
        ringbackOptions.append("marimba", I18n.t("Marimba du dương", "Marimba"));
        ringbackOptions.append("digital_ring", I18n.t("Chuông kỹ thuật số", "Digital Ring"));
        ringbackOptions.append("soft", I18n.t("Giai điệu nhẹ nhàng", "Soft"));
        ringbackOptions.append("none", I18n.t("Tắt âm chờ", "Off (silent)"));
        ringbackOptions.appendKeyLabelRows(notificationsTab.systemSounds);
        notificationsTab.appendCustomSound(ringbackOptions, ZaloClient.selectedRingback);
    }

    Component.onCompleted: notificationsTab.refreshSoundOptions()
    onSystemSoundsChanged: notificationsTab.refreshSoundOptions()

    Connections {
        target: I18n
        function onLanguageChanged(): void { notificationsTab.refreshSoundOptions() }
    }
    Connections {
        target: ZaloClient
        function onSoundSettingsChanged(): void { notificationsTab.refreshSoundOptions() }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 4
        SettingsSectionTitle { text: I18n.t("Thông báo", "Notifications") }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 12

        SettingsPreviewOption {
            id: notifyOnOption
            label: I18n.t("Bật", "On")
            selected: ZaloClient.notifyNewMessage
            previewColor: ThemeManager.cardBackgroundColor
            onChosen: ZaloClient.notifyNewMessage = true

            Item {
                id: notifyOnPreview
                anchors.centerIn: parent
                width: Math.min(96, notifyOnOption.previewArea.width - 8)
                height: 60

                Rectangle {
                    id: notifyOnBubble
                    anchors.top: notifyOnPreview.top
                    anchors.horizontalCenter: notifyOnPreview.horizontalCenter
                    width: notifyOnPreview.width * 0.84
                    height: 50
                    radius: Theme.radiusSmall
                    color: (ThemeManager.cardBackgroundColor)
                    border.color: ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                    border.width: 1.5

                    Rectangle {
                        anchors.top: notifyOnBubble.top
                        anchors.topMargin: 4
                        anchors.right: notifyOnBubble.right
                        anchors.rightMargin: 4
                        width: Math.min(38, notifyOnBubble.width - 8)
                        height: 16
                        radius: Theme.radiusSmall
                        color: ThemeManager.surfaceColor
                        border.color: Theme.zaloBlue
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 2
                            spacing: 2
                            Rectangle { Layout.preferredWidth: 4; Layout.preferredHeight: 4; radius: width / 2; color: Theme.zaloBlue }
                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 2; color: ThemeManager.placeholderColor }
                        }
                    }
                }

                Rectangle {
                    anchors.bottom: notifyOnPreview.bottom
                    anchors.horizontalCenter: notifyOnPreview.horizontalCenter
                    width: notifyOnPreview.width
                    height: 6
                    radius: Theme.radiusSmall
                    color: ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                }
            }
        }

        SettingsPreviewOption {
            id: notifyOffOption
            label: I18n.t("Tắt", "Off")
            selected: !ZaloClient.notifyNewMessage
            previewColor: ThemeManager.cardBackgroundColor
            onChosen: ZaloClient.notifyNewMessage = false

            Item {
                id: notifyOffPreview
                anchors.centerIn: parent
                width: Math.min(96, notifyOffOption.previewArea.width - 8)
                height: 60

                Rectangle {
                    anchors.top: notifyOffPreview.top
                    anchors.horizontalCenter: notifyOffPreview.horizontalCenter
                    width: notifyOffPreview.width * 0.84
                    height: 50
                    radius: Theme.radiusSmall
                    color: (ThemeManager.cardBackgroundColor)
                    border.color: !ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                    border.width: 1.5
                }

                Rectangle {
                    anchors.bottom: notifyOffPreview.bottom
                    anchors.horizontalCenter: notifyOffPreview.horizontalCenter
                    width: notifyOffPreview.width
                    height: 6
                    radius: Theme.radiusSmall
                    color: !ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                }
            }
        }

        Item { Layout.fillWidth: true }
    }

    SettingsToggleRow {
        objectName: "notifyWhileOpenToggle"
        title: I18n.t("Thông báo cả khi đang mở Zalos", "Notify even while Zalos is open")
        subtitle: I18n.t("Báo tin nhắn mới kể cả khi Zalos đang hiển thị trên màn hình",
                         "Show new messages even while Zalos is on screen")
        checked: ZaloClient.notifyWhileOpen
        onToggled: function(value: bool): void { ZaloClient.notifyWhileOpen = value; }
    }

    SettingsToggleRow {
        title: I18n.t("Thông báo khi có người bày tỏ cảm xúc với tin nhắn của bạn",
                      "Notify me when someone reacts to my messages")
        checked: ZaloClient.notifyReactions
        onToggled: function(value: bool): void { ZaloClient.setNotifyReactions(value); }
    }

    SettingsToggleRow {
        objectName: "notifyFriendRequestsToggle"
        title: I18n.t("Lời mời kết bạn mới", "New friend requests")
        subtitle: I18n.t("Báo khi có lời mời kết bạn mới",
                         "Notify on new friend requests")
        checked: ZaloClient.notifyFriendRequests
        onToggled: function(value: bool): void { ZaloClient.notifyFriendRequests = value; }
    }

    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsSectionTitle {
        text: I18n.t("Âm thanh", "Sounds")
    }

    SettingsToggleRow {
        title: I18n.t("Phát âm thanh khi có tin nhắn và thông báo mới",
                      "Play a sound for new messages and notifications")
        checked: ZaloClient.notifySound
        onToggled: function(value: bool): void { ZaloClient.notifySound = value; }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(10)

        SettingsSoundPicker {
            title: I18n.t("Âm báo tin nhắn", "Message sound")
            subtitle: I18n.t("Phát khi có tin nhắn mới",
                             "Played on new messages")
            iconName: "bell"
            soundType: "noti"
            selectedKey: ZaloClient.selectedNotiSound
            onPicked: function(key: string): void { ZaloClient.selectedNotiSound = key; }
            options: messageSoundOptions
        }

        SettingsSoundPicker {
            title: I18n.t("Nhạc chuông cuộc gọi đến", "Incoming call ringtone")
            subtitle: I18n.t("Phát khi có cuộc gọi đến",
                             "Played on incoming calls")
            iconName: "call_received"
            soundType: "ringtone"
            selectedKey: ZaloClient.selectedRingtone
            onPicked: function(key: string): void { ZaloClient.selectedRingtone = key; }
            options: ringtoneOptions
        }

        SettingsSoundPicker {
            objectName: "outgoingRingbackPicker"
            title: I18n.t("Nhạc chờ cuộc gọi đi", "Outgoing call ringback")
            subtitle: I18n.t("Phát khi chờ người nhận bắt máy",
                             "Played while waiting for answer")
            iconName: "call_made"
            soundType: "ringback"
            selectedKey: ZaloClient.selectedRingback
            onPicked: function(key: string): void { ZaloClient.selectedRingback = key; }
            options: ringbackOptions
        }
    }
}
