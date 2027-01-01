pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    readonly property bool notesOpen: notesLazy.item !== null
    objectName: "updateBanner"

    readonly property bool busy: ZaloClient.updates.updatingApp
    readonly property bool restart: ZaloClient.updates.updateInstalledRestartRequired

    visible: notice.shown
    implicitHeight: visible ? content.implicitHeight + 20 : 0
    color: ThemeManager.infoBackgroundColor

    UpdateNotice { id: notice }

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
                name: notice.glyph
                size: 16
                color: notice.failed ? Theme.badgeRed : Theme.zaloBlueTonalText
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                ZText {
                    objectName: "updateBannerTitle"
                    Layout.fillWidth: true
                    text: notice.title
                    wrapMode: Text.WordWrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    font.weight: Font.DemiBold
                }

                ZCaption {
                    visible: text !== ""
                    Layout.fillWidth: true
                    text: notice.subtitle
                    wrapMode: Text.WordWrap
                }
            }

            ZIconButton {
                objectName: "updateBannerClose"
                Layout.alignment: Qt.AlignTop
                visible: !root.busy && !root.restart
                iconName: "close"
                iconSize: 12
                tooltip: notice.whatsNew ? I18n.t("Đóng", "Close") : I18n.t("Để sau", "Later")
                onClicked: notice.dismiss()
            }
        }

        ZProgressBar {
            visible: root.busy
            Layout.fillWidth: true
            Layout.rightMargin: 6
            Layout.preferredHeight: 4
            trackColor: ThemeManager.hoverColor
            value: ZaloClient.updates.updateProgress
        }

        Flow {
            visible: !root.busy
            Layout.fillWidth: true
            Layout.leftMargin: 24
            spacing: 8

            ZButton {
                objectName: "updateBannerPrimary"
                visible: !notice.whatsNew
                implicitHeight: 28
                variant: "primary"
                iconName: root.restart ? "refresh" : "download"
                text: notice.primaryText
                onClicked: notice.runPrimary()
            }

            ZButton {
                objectName: "updateBannerNotes"
                visible: notice.whatsNew || (!root.restart && ZaloClient.updates.updateAvailable)
                implicitHeight: 28
                variant: notice.whatsNew ? "tonal" : "secondary"
                text: notice.whatsNew ? I18n.t("Có gì mới", "What's new") : I18n.t("Xem thay đổi", "What changed")
                onClicked: {
                    if (notice.whatsNew) ZaloClient.links.openExternalUrl(ZaloClient.updates.whatsNewUrl);
                    else if (ZaloClient.updates.updateNotes !== "") notesLazy.open();
                    else ZaloClient.links.openExternalUrl(ZaloClient.updates.updateUrl);
                }
            }
        }
    }

    LazyPopup {
        id: notesLazy
        destroyOnClose: true
        ZDialog {
            id: notesPopup
            objectName: "updateNotesPopup"
            parent: ZOverlay.overlay
            x: ZOverlay.overlay ? Math.round((ZOverlay.overlay.width - notesPopup.width) / 2) : 0
            y: ZOverlay.overlay ? Math.round((ZOverlay.overlay.height - notesPopup.height) / 2) : 0
            width: Math.min(ZOverlay.overlay ? ZOverlay.overlay.width - Theme.dp32 : Theme.dp(480), Theme.dp(480))
            height: Math.min(ZOverlay.overlay ? ZOverlay.overlay.height - Theme.dp40 : Theme.dp(520), Theme.dp(520))
            title: I18n.t("Có gì mới trong Zalos %1", "What's new in Zalos %1").arg(ZaloClient.updates.latestVersion)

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
                    variant: "primary"
                    visible: ZaloClient.updates.updateAvailable && !ZaloClient.updates.updatingApp && !ZaloClient.updates.updateInstalledRestartRequired
                    text: notice.updateText
                    onClicked: {
                        notesPopup.close();
                        notice.runPrimary();
                    }
                }
            }
        }
    }
}
