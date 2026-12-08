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
        if (name.length > 0) list.append(key, I18n.t("Tệp tùy chỉnh: %1", "Custom: %1").arg(name));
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
        SettingsSectionHint {
            text: I18n.t("Nhận thông báo mỗi khi có tin nhắn mới",
                         "Get notified whenever a new message arrives")
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 12

        SettingsPreviewOption {
            label: I18n.t("Bật", "On")
            selected: ZaloClient.notifyNewMessage
            previewColor: ThemeManager.cardBackgroundColor
            onChosen: ZaloClient.notifyNewMessage = true

            Item {
                anchors.centerIn: parent
                width: Math.min(96, parent.width - 8)
                height: 60

                Rectangle {
                    anchors.top: parent.top
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width * 0.84
                    height: 50
                    radius: 4
                    color: (ThemeManager.cardBackgroundColor)
                    border.color: ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                    border.width: 1.5

                    Rectangle {
                        anchors.top: parent.top
                        anchors.topMargin: 4
                        anchors.right: parent.right
                        anchors.rightMargin: 4
                        width: Math.min(38, parent.width - 8)
                        height: 16
                        radius: 3
                        color: "#FFFFFF"
                        border.color: Theme.zaloBlue
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 2
                            spacing: 2
                            Rectangle { Layout.preferredWidth: 4; Layout.preferredHeight: 4; radius: 2; color: Theme.zaloBlue }
                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 2; color: "#94A3B8" }
                        }
                    }
                }

                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width
                    height: 6
                    radius: 3
                    color: ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                }
            }
        }

        SettingsPreviewOption {
            label: I18n.t("Tắt", "Off")
            selected: !ZaloClient.notifyNewMessage
            previewColor: ThemeManager.cardBackgroundColor
            onChosen: ZaloClient.notifyNewMessage = false

            Item {
                anchors.centerIn: parent
                width: Math.min(96, parent.width - 8)
                height: 60

                Rectangle {
                    anchors.top: parent.top
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width * 0.84
                    height: 50
                    radius: 4
                    color: (ThemeManager.cardBackgroundColor)
                    border.color: !ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                    border.width: 1.5
                }

                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width
                    height: 6
                    radius: 3
                    color: !ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                }
            }
        }

        Item { Layout.fillWidth: true }
    }

    SettingsToggleRow {
        title: I18n.t("Thông báo khi có người bày tỏ cảm xúc với tin nhắn của bạn",
                      "Notify me when someone reacts to my messages")
        checked: ZaloClient.notifyReactions
        onToggled: function(value) { ZaloClient.setNotifyReactions(value); }
    }

    SettingsToggleRow {
        objectName: "notifyFriendRequestsToggle"
        title: I18n.t("Lời mời kết bạn mới", "New friend requests")
        subtitle: I18n.t("Thông báo khi có người gửi lời mời kết bạn",
                         "Notify when someone sends you a friend request")
        checked: ZaloClient.notifyFriendRequests
        onToggled: function(value) { ZaloClient.notifyFriendRequests = value; }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    Text {
        Layout.fillWidth: true
        text: I18n.t("Âm thanh", "Sounds")
        font.family: Theme.fontFamily
        font.weight: Font.DemiBold
        font.pixelSize: Theme.fontBodyLarge
        color: ThemeManager.textColor
    }

    SettingsToggleRow {
        title: I18n.t("Phát âm thanh khi có tin nhắn và thông báo mới",
                      "Play a sound for new messages and notifications")
        checked: ZaloClient.notifySound
        onToggled: (value) => ZaloClient.notifySound = value
    }

    SettingsSoundPicker {
        title: I18n.t("Âm báo tin nhắn", "Message sound")
        subtitle: I18n.t("Âm thanh phát khi có tin nhắn mới",
                         "Sound played when a new message arrives")
        iconName: "bell"
        soundType: "noti"
        selectedKey: ZaloClient.selectedNotiSound
        onPicked: (key) => ZaloClient.selectedNotiSound = key
        options: messageSoundOptions
    }

    GridLayout {
        Layout.fillWidth: true
        columns: notificationsTab.width >= Theme.dp(480) ? 2 : 1
        columnSpacing: 12
        rowSpacing: 12

        SettingsSoundPicker {
            title: I18n.t("Nhạc chuông cuộc gọi đến", "Incoming call ringtone")
            subtitle: I18n.t("Giai điệu phát khi có người gọi tới",
                             "Tune played when someone calls you")
            iconName: "call_received"
            soundType: "ringtone"
            selectedKey: ZaloClient.selectedRingtone
            onPicked: (key) => ZaloClient.selectedRingtone = key
            options: ringtoneOptions
        }

        SettingsSoundPicker {
            objectName: "outgoingRingbackPicker"
            title: I18n.t("Nhạc chờ cuộc gọi đi", "Outgoing call ringback")
            subtitle: I18n.t("Âm thanh phát trong lúc chờ người nhận bắt máy",
                             "Tone played while waiting for the other person to answer")
            iconName: "call_made"
            soundType: "ringback"
            selectedKey: ZaloClient.selectedRingback
            onPicked: (key) => ZaloClient.selectedRingback = key
            options: ringbackOptions
        }
    }
}
