pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

ZPopup {
    id: quickMsgPopup
    required property Item host
    required property ZTextArea input
    objectName: "quickMsgPopup"
    property bool formOpen: false
    property real editId: 0
    property real deleteTargetId: 0
    function askDelete(id: real): void {
        quickMsgPopup.deleteTargetId = id;
        qmDeleteConfirm.open();
    }
    function openQuickForm(id: real, keyword: string, content: string): void {
        quickMsgPopup.editId = id;
        qmKeywordField.text = keyword;
        qmTextField.text = content;
        quickMsgPopup.formOpen = true;
    }
    function closeQuickForm(): void {
        quickMsgPopup.formOpen = false;
        quickMsgPopup.editId = 0;
        qmKeywordField.text = "";
        qmTextField.text = "";
    }
    onClosed: quickMsgPopup.closeQuickForm()
    margins: Theme.dp(8)
    width: Math.min(Theme.dp(320), quickMsgPopup.host.width - Theme.dp(24))
    height: Math.min(quickMsgCol.implicitHeight + Theme.dp(16), Math.max(Theme.dp(160), quickMsgPopup.host.height - Theme.dp(40)))
    padding: Theme.dp(8)
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    anchors.centerIn: parent
    background: Rectangle {
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        radius: Theme.radiusMedium
    }

    ZConfirmDialog {
        id: qmDeleteConfirm
        objectName: "qmDeleteConfirmDialog"
        maxWidth: 340
        danger: true
        title: I18n.t("Xóa tin nhắn nhanh này?", "Delete this quick message?")
        okText: I18n.t("Xóa", "Delete")
        onAccepted: ZaloClient.deleteQuickMessage(quickMsgPopup.deleteTargetId)
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Tin nhắn nhanh sẽ bị xóa và không thể khôi phục.", "This quick message will be deleted and cannot be restored.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
    }

    contentItem: Flickable {
        clip: true
        contentWidth: width
        contentHeight: quickMsgCol.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: quickMsgCol
            width: parent.width
            spacing: 6

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 4
            Layout.topMargin: 2
            spacing: 6
            Text {
                Layout.fillWidth: true
                text: I18n.t("Tin nhắn nhanh", "Quick messages")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                font.weight: Font.DemiBold
                color: ThemeManager.textColor
            }
            Rectangle {
                width: Theme.dp(26)
                height: Theme.dp(26)
                radius: width / 2
                color: qmAddMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                ZIcon { anchors.centerIn: parent; name: "plus"; size: 16; color: Theme.zaloBlue }
                MouseArea {
                    id: qmAddMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (quickMsgPopup.formOpen && quickMsgPopup.editId === 0)
                            quickMsgPopup.closeQuickForm();
                        else
                            quickMsgPopup.openQuickForm(0, "", "");
                    }
                    ZTip {
                        shown: qmAddMouse.containsMouse
                        text: I18n.t("Tạo tin nhắn nhanh", "Create quick message")
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: ThemeManager.borderColor
        }

        ColumnLayout {
            visible: quickMsgPopup.formOpen
            Layout.fillWidth: true
            Layout.leftMargin: 4
            Layout.rightMargin: 4
            spacing: 6
            ZTextField {
                id: qmKeywordField
                objectName: "qmKeywordField"
                Layout.fillWidth: true
                placeholderText: I18n.t("Từ khóa (vd: chao)", "Keyword (e.g. hi)")
            }
            ZTextField {
                id: qmTextField
                objectName: "qmTextField"
                Layout.fillWidth: true
                placeholderText: I18n.t("Nội dung tin nhắn", "Message content")
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                ZButton {
                    variant: "secondary"
                    text: I18n.t("Hủy", "Cancel")
                    onClicked: quickMsgPopup.closeQuickForm()
                }
                ZButton {
                    enabled: !TextUtils.isBlank(qmKeywordField.text) && !TextUtils.isBlank(qmTextField.text)
                    text: quickMsgPopup.editId > 0 ? I18n.t("Lưu", "Save") : I18n.t("Tạo", "Create")
                    onClicked: {
                        if (quickMsgPopup.editId > 0)
                            ZaloClient.updateQuickMessage(quickMsgPopup.editId, qmKeywordField.text, qmTextField.text);
                        else
                            ZaloClient.createQuickMessage(qmKeywordField.text, qmTextField.text);
                        quickMsgPopup.closeQuickForm();
                    }
                }
            }
        }

        ZEmptyState {
            visible: ZaloClient.quickMessages.length === 0 && !quickMsgPopup.formOpen
            Layout.fillWidth: true
            Layout.margins: 4
            busy: ZaloClient.business.loading
            iconName: "quick_message"
            title: ZaloClient.business.loading
                   ? I18n.t("Đang tải tin nhắn nhanh…", "Loading quick messages…")
                   : I18n.t("Chưa có tin nhắn nhanh", "No quick messages yet")
            subtitle: ZaloClient.business.loading ? ""
                      : I18n.t("Nhấn + để tạo, rồi gõ \"/\" + từ khóa trong ô soạn tin.",
                               "Tap + to create one, then type \"/\" + keyword in the composer.")
        }

        Repeater {
            model: ZaloClient.quickMessages
            delegate: Rectangle {
                id: qmRow
                required property var modelData
                Layout.fillWidth: true
                height: Math.max(Theme.dp(40), qmRowLayout.implicitHeight + Theme.dp(8))
                radius: Theme.dp(4)
                color: qmMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

                MouseArea {
                    id: qmMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        quickMsgPopup.input.text = JsonField.str(qmRow.modelData, "text");
                        quickMsgPopup.input.cursorPosition = quickMsgPopup.input.text.length;
                        quickMsgPopup.close();
                        quickMsgPopup.input.forceActiveFocus();
                    }
                }

                RowLayout {
                    id: qmRowLayout
                    anchors.fill: parent
                    anchors.leftMargin: Theme.dp(8)
                    anchors.rightMargin: Theme.dp(4)
                    spacing: Theme.dp(4)
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text {
                            Layout.fillWidth: true
                            text: "/" + JsonField.str(qmRow.modelData, "keyword")
                            textFormat: Text.PlainText
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            font.weight: Font.DemiBold
                            color: Theme.zaloBlue
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: JsonField.str(qmRow.modelData, "text") + (JsonField.flag(qmRow.modelData, "hasMedia") ? I18n.t("  (kèm ảnh: chưa hỗ trợ gửi)", "  (with photo: not sent yet)") : "")
                            textFormat: Text.PlainText
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.textColor
                            elide: Text.ElideRight
                        }
                    }
                    Rectangle {
                        Layout.preferredWidth: Theme.dp(26)
                        Layout.preferredHeight: Theme.dp(26)
                        radius: width / 2
                        color: qmEditMouse.containsMouse ? ThemeManager.selectedColor : ThemeManager.hoverClearColor
                        ZIcon { anchors.centerIn: parent; name: "edit"; size: 14; color: ThemeManager.secondaryTextColor }
                        MouseArea {
                            id: qmEditMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: quickMsgPopup.openQuickForm(JsonField.num(qmRow.modelData, "id"), JsonField.str(qmRow.modelData, "keyword"), JsonField.str(qmRow.modelData, "text"))
                        }
                    }
                    ZIconButton {
                        Layout.preferredWidth: Theme.dp(26)
                        Layout.preferredHeight: Theme.dp(26)
                        iconName: "trash"
                        iconSize: 14
                        iconColor: Theme.badgeRed
                        tooltip: I18n.t("Xóa tin nhắn nhanh", "Delete quick message")
                        onClicked: quickMsgPopup.askDelete(JsonField.num(qmRow.modelData, "id"))
                    }
                }
            }
        }
        }
    }
}
