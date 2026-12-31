pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    readonly property bool notesOpen: notesLazy.item !== null
    objectName: "updateBanner"

    readonly property bool showUpdate: ZaloClient.updates.updateBannerVisible
    readonly property bool showWhatsNew: !root.showUpdate && ZaloClient.updates.whatsNewVersion !== ""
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
        anchors.left: root.left
        anchors.right: root.right
        anchors.verticalCenter: root.verticalCenter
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

                ZText {
                    objectName: "updateBannerTitle"
                    Layout.fillWidth: true
                    text: root.titleText()
                    wrapMode: Text.WordWrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    font.weight: Font.DemiBold
                }

                ZCaption {
                    visible: text !== ""
                    Layout.fillWidth: true
                    text: root.subtitleText()
                    wrapMode: Text.WordWrap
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
            id: progressTrack
            visible: root.busy
            Layout.fillWidth: true
            Layout.rightMargin: 6
            Layout.preferredHeight: 4
            radius: 2
            color: ThemeManager.hoverColor

            Rectangle {
                anchors.left: progressTrack.left
                anchors.top: progressTrack.top
                anchors.bottom: progressTrack.bottom
                width: progressTrack.width * Math.max(0.0, Math.min(1.0, ZaloClient.updates.updateProgress))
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
                    else ZaloClient.links.openExternalUrl(ZaloClient.updates.updateUrl);
                }
            }

            ZButton {
                objectName: "updateBannerNotes"
                visible: root.showWhatsNew || (!root.restart && ZaloClient.updates.updateAvailable)
                implicitHeight: 28
                variant: root.showWhatsNew ? "tonal" : "secondary"
                text: root.showWhatsNew ? I18n.t("Có gì mới", "What's new") : I18n.t("Xem thay đổi", "What changed")
                onClicked: {
                    if (root.showWhatsNew) ZaloClient.links.openExternalUrl(ZaloClient.updates.whatsNewUrl);
                    else if (ZaloClient.updates.updateNotes !== "") notesLazy.open();
                    else ZaloClient.links.openExternalUrl(ZaloClient.updates.updateUrl);
                }
            }
        }
    }

    LazyPopup {
        id: notesLazy
        destroyOnClose: true
        ZPopup {
            id: notesPopup
            objectName: "updateNotesPopup"
            parent: ZOverlay.overlay
            x: ZOverlay.overlay ? Math.round((ZOverlay.overlay.width - notesPopup.width) / 2) : 0
            y: ZOverlay.overlay ? Math.round((ZOverlay.overlay.height - notesPopup.height) / 2) : 0
            width: Math.min(ZOverlay.overlay ? ZOverlay.overlay.width - 32 : 480, 480)
            height: Math.min(ZOverlay.overlay ? ZOverlay.overlay.height - 40 : 520, 520)
            modal: true
            padding: 16
            closePolicy: ZPopupBase.CloseOnEscape | ZPopupBase.CloseOnPressOutside
            background: Rectangle {
                color: ThemeManager.surfaceColor
                radius: 12
                border.color: ThemeManager.popupBorderColor
            }
            contentItem: ColumnLayout {
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    ZText {
                        Layout.fillWidth: true
                        text: I18n.t("Có gì mới trong Zalos %1", "What's new in Zalos %1").arg(ZaloClient.updates.latestVersion)
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontSubtitle
                        font.weight: Font.DemiBold
                    }

                    ZIconButton {
                        iconName: "close"
                        iconSize: 16
                        tooltip: I18n.t("Đóng", "Close")
                        onClicked: notesPopup.close()
                    }
                }

                ZScrollView {
                    id: notesScroll
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: availableWidth

                    ZText {
                        width: notesScroll.contentWidth
                        text: ZaloClient.updates.updateNotes
                        wrapMode: Text.WordWrap
                        lineHeight: 1.2
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    ZButton {
                        variant: "secondary"
                        iconName: "open_external"
                        text: I18n.t("Trang phát hành", "Release page")
                        onClicked: ZaloClient.links.openExternalUrl(ZaloClient.updates.updateUrl)
                    }

                    Item { Layout.fillWidth: true }

                    ZButton {
                        visible: ZaloClient.updates.updateAvailable && !ZaloClient.updates.updatingApp && !ZaloClient.updates.updateInstalledRestartRequired
                        text: ZaloClient.updates.canInAppUpdate ? I18n.t("Cập nhật", "Update") : I18n.t("Tải về", "Download")
                        onClicked: {
                            notesPopup.close();
                            if (ZaloClient.updates.canInAppUpdate) ZaloClient.updates.installAvailableUpdate();
                            else ZaloClient.links.openExternalUrl(ZaloClient.updates.updateUrl);
                        }
                    }
                }
            }
        }
    }
}
