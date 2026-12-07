import QtQuick.Templates as T
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    objectName: "updateBanner"

    readonly property bool showUpdate: ZaloClient.updates.updateBannerVisible
    readonly property bool showWhatsNew: !root.showUpdate && ZaloClient.updates.whatsNewVersion.length > 0
    readonly property bool busy: ZaloClient.updates.updatingApp
    readonly property bool restart: ZaloClient.updates.updateInstalledRestartRequired
    readonly property bool failed: ZaloClient.updates.updateFailed && !root.busy && !root.restart

    visible: root.showUpdate || root.showWhatsNew
    implicitHeight: visible ? content.implicitHeight + 20 : 0
    color: ThemeManager.infoBackgroundColor

    function titleText(): string {
        if (root.showWhatsNew)
            return I18n.t("Zalos đã được cập nhật lên %1", "Zalos was updated to %1").arg(ZaloClient.updates.whatsNewVersion);
        if (root.restart)
            return I18n.t("Đã cài xong Zalos %1", "Zalos %1 is installed").arg(ZaloClient.updates.latestVersion);
        if (root.busy || root.failed)
            return ZaloClient.updates.updateStatus;
        return I18n.t("Đã có Zalos %1", "Zalos %1 is available").arg(ZaloClient.updates.latestVersion);
    }

    function subtitleText(): string {
        if (root.showWhatsNew) return I18n.t("Xem những thay đổi trong bản này.", "See what changed in this version.");
        if (root.restart) return I18n.t("Khởi động lại để dùng bản mới. Tin nhắn vẫn được giữ nguyên.",
                                        "Restart to use the new version. Your messages stay as they are.");
        if (root.busy || root.failed) return "";
        return ZaloClient.updates.canInAppUpdate
               ? I18n.t("Zalos sẽ tải, kiểm tra tệp rồi cài đặt. Bạn vẫn nhắn tin được trong lúc chờ.",
                        "Zalos downloads, verifies and installs it. You can keep chatting meanwhile.")
               : I18n.t("Tải bản mới từ trang phát hành của Zalos.", "Download it from the Zalos release page.");
    }

    ColumnLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 12
        anchors.rightMargin: 6
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            ZIcon {
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 2
                name: root.showWhatsNew || root.restart ? "check" : (root.failed ? "info" : "download")
                size: 16
                color: root.failed ? Theme.badgeRed : Theme.zaloBlueTonalText
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Text {
                    objectName: "updateBannerTitle"
                    Layout.fillWidth: true
                    text: root.titleText()
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }

                Text {
                    visible: text.length > 0
                    Layout.fillWidth: true
                    text: root.subtitleText()
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                }
            }

            ZIconButton {
                objectName: "updateBannerClose"
                Layout.alignment: Qt.AlignTop
                visible: !root.busy && !root.restart
                iconName: "close"
                iconSize: 12
                tooltip: root.showWhatsNew ? I18n.t("Đóng", "Close") : I18n.t("Để sau", "Later")
                onClicked: root.showWhatsNew ? ZaloClient.updates.dismissWhatsNew() : ZaloClient.updates.dismissUpdateBanner()
            }
        }

        Rectangle {
            visible: root.busy
            Layout.fillWidth: true
            Layout.rightMargin: 6
            Layout.preferredHeight: 4
            radius: 2
            color: ThemeManager.hoverColor

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: parent.width * Math.max(0.0, Math.min(1.0, ZaloClient.updates.updateProgress))
                radius: 2
                color: Theme.zaloBlue
            }
        }

        Flow {
            visible: !root.busy
            Layout.fillWidth: true
            Layout.leftMargin: 24
            spacing: 8

            ZButton {
                objectName: "updateBannerPrimary"
                visible: !root.showWhatsNew
                implicitHeight: 28
                variant: "primary"
                iconName: root.restart ? "refresh" : "download"
                text: root.restart ? I18n.t("Khởi động lại", "Restart")
                      : root.failed && ZaloClient.updates.canInAppUpdate ? I18n.t("Thử lại", "Try again")
                      : ZaloClient.updates.canInAppUpdate ? I18n.t("Cập nhật", "Update") : I18n.t("Tải về", "Download")
                onClicked: {
                    if (root.restart) ZaloClient.restartApp();
                    else if (ZaloClient.updates.canInAppUpdate) ZaloClient.updates.installAvailableUpdate();
                    else ZaloClient.openExternalUrl(ZaloClient.updates.updateUrl);
                }
            }

            ZButton {
                objectName: "updateBannerNotes"
                visible: root.showWhatsNew || (!root.restart && ZaloClient.updates.updateAvailable)
                implicitHeight: 28
                variant: root.showWhatsNew ? "tonal" : "secondary"
                text: root.showWhatsNew ? I18n.t("Có gì mới", "What's new") : I18n.t("Xem thay đổi", "What changed")
                onClicked: {
                    if (root.showWhatsNew) ZaloClient.openExternalUrl(ZaloClient.updates.whatsNewUrl);
                    else if (ZaloClient.updates.updateNotes.length > 0) notesPopup.open();
                    else ZaloClient.openExternalUrl(ZaloClient.updates.updateUrl);
                }
            }
        }
    }

    ZPopup {
        id: notesPopup
        objectName: "updateNotesPopup"
        parent: T.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent ? parent.width - 32 : 480, 480)
        height: Math.min(parent ? parent.height - 40 : 520, 520)
        modal: true
        padding: 16
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
        background: Rectangle {
            color: ThemeManager.surfaceColor
            radius: 12
            border.color: ThemeManager.borderColor
        }
        contentItem: ColumnLayout {
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Text {
                    Layout.fillWidth: true
                    text: I18n.t("Có gì mới trong Zalos %1", "What's new in Zalos %1").arg(ZaloClient.updates.latestVersion)
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSubtitle
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }

                ZIconButton {
                    iconName: "close"
                    iconSize: 16
                    tooltip: I18n.t("Đóng", "Close")
                    onClicked: notesPopup.close()
                }
            }

            ZScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth

                Text {
                    width: parent ? parent.width : 0
                    text: ZaloClient.updates.updateNotes
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                    lineHeight: 1.2
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.textColor
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ZButton {
                    variant: "secondary"
                    iconName: "open_external"
                    text: I18n.t("Trang phát hành", "Release page")
                    onClicked: ZaloClient.openExternalUrl(ZaloClient.updates.updateUrl)
                }

                Item { Layout.fillWidth: true }

                ZButton {
                    visible: ZaloClient.updates.updateAvailable && !ZaloClient.updates.updatingApp && !ZaloClient.updates.updateInstalledRestartRequired
                    text: ZaloClient.updates.canInAppUpdate ? I18n.t("Cập nhật", "Update") : I18n.t("Tải về", "Download")
                    onClicked: {
                        notesPopup.close();
                        if (ZaloClient.updates.canInAppUpdate) ZaloClient.updates.installAvailableUpdate();
                        else ZaloClient.openExternalUrl(ZaloClient.updates.updateUrl);
                    }
                }
            }
        }
    }
}
