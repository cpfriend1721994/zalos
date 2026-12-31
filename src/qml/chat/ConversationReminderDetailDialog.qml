pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZDialog {
    id: reminderDetailDialog
    objectName: "reminderDetailDialog"

    required property ReminderDetailView reminderDetail
    required property real hostWidth
    required property real hostHeight

    signal editRequested(string id, string title, string emoji, real startTime, int repeat)
    signal deleteRequested(string id)

    function dueLabel(ms: real): string {
        return TextUtils.dueLabel(ms, I18n.currentLanguage === "en");
    }
    function repeatLabel(repeat: int): string {
        switch (repeat) {
        case 1: return I18n.t("Hàng ngày", "Daily");
        case 2: return I18n.t("Hàng tuần", "Weekly");
        case 3: return I18n.t("Hàng tháng", "Monthly");
        default: return "";
        }
    }

    readonly property real overlayHeight: ZOverlay.overlay !== null ? ZOverlay.overlay.height : reminderDetailDialog.hostHeight
    readonly property int visiblePeople: Math.max(3, Math.min(7, Math.floor((reminderDetailDialog.overlayHeight - Theme.dp(330)) / Theme.dp(36))))
    readonly property int acceptedTotal: reminderDetailDialog.reminderDetail.accepted.length
    readonly property int rejectedTotal: reminderDetailDialog.reminderDetail.rejected.length
    readonly property int hiddenPeople: Math.max(0, reminderDetailDialog.acceptedTotal + reminderDetailDialog.rejectedTotal
                                                    - reminderDetailDialog.visiblePeople)
    property bool peopleExpanded: false
    readonly property int acceptedShown: reminderDetailDialog.peopleExpanded ? reminderDetailDialog.acceptedTotal
        : Math.min(reminderDetailDialog.acceptedTotal, reminderDetailDialog.visiblePeople)
    readonly property int rejectedShown: reminderDetailDialog.peopleExpanded ? reminderDetailDialog.rejectedTotal
        : Math.min(reminderDetailDialog.rejectedTotal, reminderDetailDialog.visiblePeople - reminderDetailDialog.acceptedShown)

    parent: ZOverlay.overlay
    x: ZOverlay.overlay ? Math.round((ZOverlay.overlay.width - reminderDetailDialog.width) / 2) : 0
    y: ZOverlay.overlay ? Math.round((ZOverlay.overlay.height - reminderDetailDialog.height) / 2) : 0
    focus: true
    width: Math.min((ZOverlay.overlay !== null ? ZOverlay.overlay.width : reminderDetailDialog.hostWidth) - Theme.dp(32), Theme.dp(480))
    property real fitHeight: Theme.dp(200)
    height: Math.min(reminderDetailDialog.overlayHeight - Theme.dp(24), reminderDetailDialog.fitHeight)
    onImplicitContentHeightChanged: reminderDetailDialog.fitHeight = reminderDetailDialog.implicitContentHeight + Theme.dp(36)
    padding: Theme.dp(18)
    cornerRadius: Theme.dp(12)
    contentSpacing: Theme.dp(12)
    title: I18n.t("Nhắc hẹn", "Reminder")
    headerIcon: "reminder"
    headerDivider: true
    headerTrailing: [
        ZIconButton {
            objectName: "reminderEdit"
            iconName: "edit"
            iconColor: ThemeManager.secondaryTextColor
            tooltip: I18n.t("Sửa nhắc hẹn", "Edit reminder")
            onClicked: {
                const rd = reminderDetailDialog.reminderDetail;
                reminderDetailDialog.editRequested(rd.reminderId, rd.title, rd.emoji, rd.startTime, rd.repeat);
                reminderDetailDialog.close();
            }
        },
        ZIconButton {
            objectName: "reminderDelete"
            iconName: "trash"
            iconColor: ThemeManager.secondaryTextColor
            tooltip: I18n.t("Xóa nhắc hẹn", "Delete reminder")
            onClicked: {
                const reminderId = reminderDetailDialog.reminderDetail.reminderId;
                reminderDetailDialog.close();
                reminderDetailDialog.deleteRequested(reminderId);
            }
        }
    ]
    onAboutToShow: reminderDetailDialog.peopleExpanded = false

    Item {
        id: reminderHeading
        Layout.fillWidth: true
        implicitHeight: reminderHeadingText.height
        ZText {
            id: reminderEmoji
            objectName: "reminderDetailEmoji"
            anchors.left: reminderHeading.left
            anchors.top: reminderHeading.top
            visible: reminderDetailDialog.reminderDetail.emoji !== ""
            text: reminderDetailDialog.reminderDetail.emoji
            font.pixelSize: Theme.fontTitle
        }
        Column {
            id: reminderHeadingText
            x: reminderEmoji.visible ? Math.ceil(reminderEmoji.implicitWidth) + Theme.dp(10) : 0
            width: reminderHeading.width - reminderHeadingText.x
            spacing: Theme.dp(4)
            ZTitle {
                objectName: "reminderDetailTitle"
                width: reminderHeadingText.width
                text: reminderDetailDialog.reminderDetail.title
                wrapMode: Text.Wrap
                maximumLineCount: 6
                elide: Text.ElideRight
            }
            ZHint {
                objectName: "reminderDetailDue"
                width: reminderHeadingText.width
                visible: reminderDetailDialog.reminderDetail.startTime > 0
                text: reminderDetailDialog.dueLabel(reminderDetailDialog.reminderDetail.startTime)
                      + (reminderDetailDialog.repeatLabel(reminderDetailDialog.reminderDetail.repeat) !== "" ? " · " + reminderDetailDialog.repeatLabel(reminderDetailDialog.reminderDetail.repeat) : "")
                wrapMode: Text.Wrap
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        visible: reminderDetailDialog.reminderDetail.isGroup
        spacing: Theme.dp(8)
        ZButton {
            objectName: "reminderAccept"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            variant: active ? "tonal" : "secondary"
            active: reminderDetailDialog.reminderDetail.myResponse === 1
            text: I18n.t("Tham gia", "Join") + " (" + reminderDetailDialog.reminderDetail.acceptCount + ")"
            onClicked: if (reminderDetailDialog.reminderDetail.myResponse !== 1) ZaloClient.reminderBoard.respond(1)
        }
        ZButton {
            objectName: "reminderReject"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            variant: active ? "tonal" : "secondary"
            active: reminderDetailDialog.reminderDetail.myResponse === 2
            text: I18n.t("Từ chối", "Decline") + " (" + reminderDetailDialog.reminderDetail.rejectCount + ")"
            onClicked: if (reminderDetailDialog.reminderDetail.myResponse !== 2) ZaloClient.reminderBoard.respond(2)
        }
    }

    ZCaption {
        Layout.fillWidth: true
        visible: reminderDetailDialog.reminderDetail.loading
        text: I18n.t("Đang tải…", "Loading…")
    }

    Flickable {
        id: reminderPeopleFlick
        objectName: "reminderPeople"
        readonly property int labelCount: (reminderDetailDialog.rejectedShown > 0 ? 1 : 0)
            + (reminderDetailDialog.acceptedTotal > 0 && reminderDetailDialog.rejectedTotal > 0 ? 1 : 0)
        readonly property real listHeight: (reminderDetailDialog.acceptedShown + reminderDetailDialog.rejectedShown) * Theme.dp(36)
            + reminderPeopleFlick.labelCount * Theme.dp(26)
        readonly property bool overflowing: reminderPeopleFlick.listHeight > reminderPeopleFlick.height + 1
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(reminderPeopleFlick.listHeight,
            reminderDetailDialog.visiblePeople * Theme.dp(36) + reminderPeopleFlick.labelCount * Theme.dp(26))
        visible: reminderDetailDialog.reminderDetail.isGroup && reminderDetailDialog.acceptedTotal + reminderDetailDialog.rejectedTotal > 0
        contentHeight: reminderPeopleFlick.listHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ZScroll.vertical: ZScrollBar {
            visible: reminderPeopleFlick.overflowing
            policy: ZScroll.AlwaysOn
        }
        ColumnLayout {
            width: reminderPeopleFlick.width - Theme.dp(12)
            height: reminderPeopleFlick.listHeight
            spacing: 0
            ReminderGroupLabel {
                visible: reminderDetailDialog.acceptedTotal > 0 && reminderDetailDialog.rejectedTotal > 0
                text: I18n.t("Tham gia", "Joining")
            }
            Repeater {
                model: VariantRowModel { rows: TextUtils.sliceList(reminderDetailDialog.reminderDetail.accepted, 0, reminderDetailDialog.acceptedShown) }
                delegate: ReminderPersonRow {}
            }
            ReminderGroupLabel {
                visible: reminderDetailDialog.rejectedShown > 0
                text: I18n.t("Từ chối", "Declined")
            }
            Repeater {
                model: VariantRowModel { rows: TextUtils.sliceList(reminderDetailDialog.reminderDetail.rejected, 0, reminderDetailDialog.rejectedShown) }
                delegate: ReminderPersonRow {}
            }
        }
    }

    ZLinkText {
        objectName: "reminderMore"
        Layout.alignment: Qt.AlignRight
        visible: reminderPeopleFlick.visible && reminderDetailDialog.hiddenPeople > 0
        text: reminderDetailDialog.peopleExpanded ? I18n.t("Thu gọn", "Show less")
              : I18n.t("Xem thêm", "Show more") + " (" + reminderDetailDialog.hiddenPeople + ")"
        hitMargin: Theme.dp(4)
        onClicked: {
            reminderPeopleFlick.contentY = 0;
            reminderDetailDialog.peopleExpanded = !reminderDetailDialog.peopleExpanded;
        }
    }

    component ReminderGroupLabel: ZCaption {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(26)
        verticalAlignment: Text.AlignVCenter
        font.weight: Font.DemiBold
    }

    component ReminderPersonRow: RowLayout {
        id: personRow
        required property string id
        required property string name
        required property string avatar
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(36)
        spacing: Theme.dp(10)
        ZAvatar {
            size: 28
            avatarUrl: personRow.avatar
            name: personRow.name
            showStatusDot: false
        }
        ZText {
            Layout.fillWidth: true
            text: personRow.name !== "" ? personRow.name : I18n.t("Thành viên", "Member")
            color: personRow.name !== "" ? ThemeManager.textColor : ThemeManager.secondaryTextColor
            elide: Text.ElideRight
        }
    }
}
