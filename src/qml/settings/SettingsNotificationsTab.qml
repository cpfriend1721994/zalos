pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: notificationsTab
    property var systemSounds
    spacing: 12

    OptionListModel { id: messageSoundOptions }
    OptionListModel { id: ringtoneOptions }
    OptionListModel { id: ringbackOptions }

    function appendCustomSound(list: OptionListModel, key: string): void {
        if (key.length === 0 || list.indexOfValue(key) >= 0) return;
        const name = ZaloClient.soundPreview.customSoundLabel(key);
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
        notificationsTab.appendCustomSound(messageSoundOptions, ZaloClient.settings.selectedNotiSound);

        ringtoneOptions.clear();
        ringtoneOptions.append("classic", I18n.t("Điện thoại văn phòng (mặc định)", "Classic (default)"));
        ringtoneOptions.append("marimba", I18n.t("Marimba du dương", "Marimba"));
        ringtoneOptions.append("digital_ring", I18n.t("Chuông kỹ thuật số", "Digital Ring"));
        ringtoneOptions.append("soft", I18n.t("Giai điệu nhẹ nhàng", "Soft"));
        ringtoneOptions.appendKeyLabelRows(notificationsTab.systemSounds);
        notificationsTab.appendCustomSound(ringtoneOptions, ZaloClient.settings.selectedRingtone);

        ringbackOptions.clear();
        ringbackOptions.append("classic", I18n.t("Điện thoại văn phòng (mặc định)", "Classic (default)"));
        ringbackOptions.append("marimba", I18n.t("Marimba du dương", "Marimba"));
        ringbackOptions.append("digital_ring", I18n.t("Chuông kỹ thuật số", "Digital Ring"));
        ringbackOptions.append("soft", I18n.t("Giai điệu nhẹ nhàng", "Soft"));
        ringbackOptions.append("none", I18n.t("Tắt âm chờ", "Off (silent)"));
        ringbackOptions.appendKeyLabelRows(notificationsTab.systemSounds);
        notificationsTab.appendCustomSound(ringbackOptions, ZaloClient.settings.selectedRingback);
    }

    Component.onCompleted: notificationsTab.refreshSoundOptions()
    onSystemSoundsChanged: notificationsTab.refreshSoundOptions()

    Connections {
        target: I18n
        function onLanguageChanged(): void { notificationsTab.refreshSoundOptions() }
    }
    Connections {
        target: ZaloClient.settings
        function onSoundsChanged(): void { notificationsTab.refreshSoundOptions() }
    }

    SettingsSectionTitle { text: I18n.t("Thông báo", "Notifications") }

    SettingsGroupCard {
        objectName: "notificationSwitches"

        SettingsToggleRow {
            objectName: "notifyNewMessageToggle"
            grouped: true
            title: I18n.t("Tin nhắn mới", "New messages")
            checked: ZaloClient.settings.notifyNewMessage
            onToggled: function(value: bool): void { ZaloClient.settings.notifyNewMessage = value; }
        }
        SettingsToggleRow {
            objectName: "notifyReactionsToggle"
            grouped: true
            title: I18n.t("Cảm xúc với tin nhắn của bạn", "Reactions to your messages")
            checked: ZaloClient.settings.notifyReactions
            onToggled: function(value: bool): void { ZaloClient.settings.notifyReactions = value; }
        }
        SettingsToggleRow {
            objectName: "notifyFriendRequestsToggle"
            grouped: true
            title: I18n.t("Lời mời kết bạn", "Friend requests")
            checked: ZaloClient.settings.notifyFriendRequests
            onToggled: function(value: bool): void { ZaloClient.settings.notifyFriendRequests = value; }
        }
        SettingsToggleRow {
            objectName: "notifyWhileOpenToggle"
            grouped: true
            title: I18n.t("Báo tin nhắn cả khi đang mở Zalos", "Notify about messages while Zalos is open")
            checked: ZaloClient.settings.notifyWhileOpen
            onToggled: function(value: bool): void { ZaloClient.settings.notifyWhileOpen = value; }
        }
    }

    SettingsSectionTitle {
        Layout.topMargin: Theme.dp(8)
        text: I18n.t("Âm thanh", "Sounds")
    }

    SettingsGroupCard {
        SettingsToggleRow {
            objectName: "notifySoundToggle"
            grouped: true
            title: I18n.t("Phát âm thanh khi có thông báo", "Play a sound for notifications")
            checked: ZaloClient.settings.notifySound
            onToggled: function(value: bool): void { ZaloClient.settings.notifySound = value; }
        }
        SettingsSoundPicker {
            objectName: "messageSoundPicker"
            visible: ZaloClient.settings.notifySound
            title: I18n.t("Âm báo tin nhắn", "Message sound")
            soundType: "noti"
            selectedKey: ZaloClient.settings.selectedNotiSound
            onPicked: function(key: string): void { ZaloClient.settings.selectedNotiSound = key; }
            options: messageSoundOptions
        }
        SettingsSoundPicker {
            title: I18n.t("Chuông cuộc gọi đến", "Incoming call ringtone")
            soundType: "ringtone"
            selectedKey: ZaloClient.settings.selectedRingtone
            onPicked: function(key: string): void { ZaloClient.settings.selectedRingtone = key; }
            options: ringtoneOptions
        }
        SettingsSoundPicker {
            objectName: "outgoingRingbackPicker"
            title: I18n.t("Nhạc chờ cuộc gọi đi", "Outgoing call ringback")
            soundType: "ringback"
            selectedKey: ZaloClient.settings.selectedRingback
            onPicked: function(key: string): void { ZaloClient.settings.selectedRingback = key; }
            options: ringbackOptions
        }
    }
}
