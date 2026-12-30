pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: notificationsTab
    property var systemSounds
    spacing: Theme.dp(8)

    OptionListModel { id: messageSoundOptions }
    OptionListModel { id: ringtoneOptions }
    OptionListModel { id: ringbackOptions }

    function appendCustomSound(list: OptionListModel, key: string): void {
        if (key === "" || list.valueAt(list.indexOfValue(key)) === key) return;
        const name = ZaloClient.soundPreview.customSoundLabel(key);
        if (name !== "") list.append(key, I18n.t("Tệp tùy chỉnh: %1", "Custom: %1").arg(name));
    }

    function refreshSoundOptions(): void {
        const english = I18n.currentLanguage === "en";
        messageSoundOptions.fillSounds("noti", ZaloClient.soundPreview.systemSounds, english);
        notificationsTab.appendCustomSound(messageSoundOptions, ZaloClient.settings.selectedNotiSound);
        ringtoneOptions.fillSounds("ringtone", ZaloClient.soundPreview.systemSounds, english);
        notificationsTab.appendCustomSound(ringtoneOptions, ZaloClient.settings.selectedRingtone);
        ringbackOptions.fillSounds("ringback", ZaloClient.soundPreview.systemSounds, english);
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

    SettingsSectionTitle { text: I18n.t("Loại thông báo", "Notification types") }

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
        Layout.topMargin: Theme.dp(12)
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
