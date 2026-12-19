pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Item {
    signal deleteRuleRequested(ruleId: real)
    id: autoReplyTab
    property real editingId: 0
    property int editingScope: 0
    property bool editingScopeEditable: true
    property string editingScopeLabel: ""
    property bool formOpen: false
    readonly property bool customRange: ruleRangeCombo.currentIndex === 1
    readonly property int startMinute: ruleStartCombo.currentIndex * ZaloClient.business.autoReplyTimeStep
    readonly property int endMinute: ruleEndCombo.currentIndex * ZaloClient.business.autoReplyTimeStep
    readonly property bool rangeValid: !autoReplyTab.customRange || autoReplyTab.startMinute !== autoReplyTab.endMinute

    function startCreate(): void {
        autoReplyTab.editingId = 0;
        autoReplyTab.editingScope = 0;
        autoReplyTab.editingScopeEditable = true;
        autoReplyTab.editingScopeLabel = "";
        ruleSwitch.checked = true;
        ruleContent.text = "";
        ruleScopeCombo.currentIndex = 0;
        ruleRangeCombo.currentIndex = 0;
        ruleStartCombo.currentIndex = 0;
        ruleEndCombo.currentIndex = 0;
        autoReplyTab.formOpen = true;
    }

    function startEdit(r: BusinessAutoReplyView): void {
        autoReplyTab.editingId = r.ruleId;
        autoReplyTab.editingScope = r.scope;
        autoReplyTab.editingScopeEditable = r.scopeEditable;
        autoReplyTab.editingScopeLabel = r.scopeLabel;
        ruleSwitch.checked = r.enable;
        ruleContent.text = r.content;
        ruleScopeCombo.currentIndex = r.scopeIndex;
        ruleRangeCombo.currentIndex = r.allDay ? 0 : 1;
        ruleStartCombo.currentIndex = Math.floor(r.startMinute / ZaloClient.business.autoReplyTimeStep);
        ruleEndCombo.currentIndex = Math.floor(r.endMinute / ZaloClient.business.autoReplyTimeStep);
        autoReplyTab.formOpen = true;
    }

    function save(): void {
        const scope = autoReplyTab.editingScopeEditable ? ruleScopeCombo.currentIndex : autoReplyTab.editingScope;
        if (autoReplyTab.editingId > 0) {
            ZaloClient.business.updateAutoReply(
                autoReplyTab.editingId,
                ruleContent.text,
                ruleSwitch.checked,
                scope,
                !autoReplyTab.customRange,
                autoReplyTab.startMinute,
                autoReplyTab.endMinute);
        } else {
            ZaloClient.business.createAutoReply(
                ruleContent.text,
                ruleSwitch.checked,
                scope,
                !autoReplyTab.customRange,
                autoReplyTab.startMinute,
                autoReplyTab.endMinute);
        }
        autoReplyTab.formOpen = false;
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            ZText {
                Layout.fillWidth: true
                text: I18n.t("Tin nhắn trả lời tự động", "Auto Reply Rules")
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            ZButton {
                variant: "secondary"
                text: I18n.t("Làm mới", "Refresh")
                enabled: !ZaloClient.business.loading
                onClicked: ZaloClient.business.loadAutoReplies()
            }
            ZButton {
                text: "+ " + I18n.t("Thêm quy tắc", "Add Rule")
                onClicked: {
                    if (autoReplyTab.formOpen && autoReplyTab.editingId === 0) {
                        autoReplyTab.formOpen = false;
                    } else {
                        autoReplyTab.startCreate();
                    }
                }
            }
        }

        Rectangle {
            visible: autoReplyTab.formOpen
            Layout.fillWidth: true
            height: autoFormCol.implicitHeight + 20
            radius: 8
            color: ThemeManager.cardBackgroundColor
            border.color: ThemeManager.borderColor

            ColumnLayout {
                id: autoFormCol
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    ZText {
                        Layout.fillWidth: true
                        text: I18n.t("Kích hoạt quy tắc", "Enable rule")
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.DemiBold
                    }
                    ZSwitch {
                        id: ruleSwitch
                        checked: true
                    }
                }
                ZTextField {
                    id: ruleContent
                    Layout.fillWidth: true
                    placeholderText: I18n.t("Nhập nội dung trả lời tự động *", "Enter auto reply content *")
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    ZText {
                        text: I18n.t("Đối tượng:", "Scope:")
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }
                    ZComboBox {
                        id: ruleScopeCombo
                        visible: autoReplyTab.editingScopeEditable
                        Layout.fillWidth: true
                        model: ZaloClient.business.autoReplyScopeLabels
                    }
                    ZText {
                        visible: !autoReplyTab.editingScopeEditable
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: I18n.t("%1 (Zalos chưa hỗ trợ đổi đối tượng này)", "%1 (Zalos can't change this audience yet)").arg(autoReplyTab.editingScopeLabel)
                        font.pixelSize: Theme.fontSmall
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    ZText {
                        text: I18n.t("Thời gian:", "Time:")
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }
                    ZComboBox {
                        id: ruleRangeCombo
                        readonly property list<string> rangeLabels: [I18n.t("Cả ngày", "All day"), I18n.t("Tùy chọn", "Custom")]
                        Layout.fillWidth: true
                        model: ruleRangeCombo.rangeLabels
                    }
                }
                RowLayout {
                    visible: autoReplyTab.customRange
                    Layout.fillWidth: true
                    spacing: 8
                    ZText {
                        text: I18n.t("Từ", "From")
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }
                    ZComboBox {
                        id: ruleStartCombo
                        chromeMinimumWidth: Theme.dp(96)
                        measureLabels: false
                        model: ZaloClient.business.autoReplyTimeLabels
                    }
                    ZText {
                        text: I18n.t("đến", "to")
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }
                    ZComboBox {
                        id: ruleEndCombo
                        chromeMinimumWidth: Theme.dp(96)
                        measureLabels: false
                        model: ZaloClient.business.autoReplyTimeLabels
                    }
                    Item { Layout.fillWidth: true }
                }
                ZText {
                    visible: !autoReplyTab.rangeValid
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: I18n.t("Thời gian kết thúc phải khác thời gian bắt đầu.", "End time must be different from start time.")
                    font.pixelSize: Theme.fontCaption
                    color: Theme.badgeRed
                }
                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    ZButton {
                        variant: "secondary"
                        text: I18n.t("Đóng", "Close")
                        onClicked: autoReplyTab.formOpen = false
                    }
                    ZButton {
                        text: autoReplyTab.editingId > 0
                              ? I18n.t("Cập nhật", "Update")
                              : I18n.t("Lưu quy tắc", "Save Rule")
                        enabled: !TextUtils.isBlank(ruleContent.text) && autoReplyTab.rangeValid
                        onClicked: autoReplyTab.save()
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: autoList
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                anchors.fill: parent
                clip: true
                spacing: 8
                model: ZaloClient.business.autoReplies

                delegate: Rectangle {
                    id: ruleRow
                    required property BusinessAutoReplyView modelData
                    readonly property real rId: ruleRow.modelData.ruleId
                    readonly property bool rEnable: ruleRow.modelData.enable
                    readonly property string rContent: ruleRow.modelData.content
                    readonly property int rScope: ruleRow.modelData.scope
                    readonly property bool rAllDay: ruleRow.modelData.allDay
                    readonly property int rStartMinute: ruleRow.modelData.startMinute
                    readonly property int rEndMinute: ruleRow.modelData.endMinute
                    width: autoList.width
                    height: ruleInner.implicitHeight + 20
                    radius: 8
                    color: ThemeManager.surfaceColor
                    border.color: ThemeManager.borderColor

                    RowLayout {
                        id: ruleInner
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 10

                        ZSwitch {
                            checked: ruleRow.rEnable
                            onToggled: function(val: bool): void {
                                ZaloClient.business.updateAutoReply(
                                    ruleRow.rId,
                                    ruleRow.rContent,
                                    val,
                                    ruleRow.rScope,
                                    ruleRow.rAllDay,
                                    ruleRow.rStartMinute,
                                    ruleRow.rEndMinute);
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3
                            Text {
                                id: ruleContentText
                                Layout.fillWidth: true
                                text: ZaloClient.linkifyText(ruleRow.rContent)
                                textFormat: Text.StyledText
                                linkColor: Theme.linkColor
                                onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }
                                HoverHandler { cursorShape: ruleContentText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                wrapMode: Text.Wrap
                                maximumLineCount: 3
                                elide: Text.ElideRight
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                font.weight: Font.Medium
                                color: ThemeManager.textColor
                            }
                            ZText {
                                Layout.fillWidth: true
                                text: ruleRow.modelData.scopeLabel + " · " + ruleRow.modelData.timeRangeLabel
                                font.pixelSize: Theme.fontCaption
                                color: ThemeManager.secondaryTextColor
                            }
                        }

                        ZButton {
                            variant: "secondary"
                            text: I18n.t("Sửa", "Edit")
                            onClicked: autoReplyTab.startEdit(ruleRow.modelData)
                        }
                        ZButton {
                            variant: "danger"
                            text: I18n.t("Xóa", "Delete")
                            onClicked: autoReplyTab.deleteRuleRequested(ruleRow.rId)
                        }
                    }
                }
            }

            ZEmptyState {
                anchors.centerIn: parent
                width: Math.min(autoReplyTab.width - 40, 380)
                visible: ZaloClient.business.autoReplyCount === 0
                busy: ZaloClient.business.loading
                iconName: "autoreply"
                title: ZaloClient.business.loading
                       ? I18n.t("Đang tải tin nhắn tự động…", "Loading auto-replies…")
                       : I18n.t("Chưa có cấu hình trả lời tự động", "No auto-reply rules yet")
                subtitle: ZaloClient.business.loading ? ""
                          : I18n.t("Bấm \"+ Thêm quy tắc\" phía trên để tạo câu trả lời tự động trên tài khoản zBusiness.",
                                   "Click \"+ Add Rule\" above to configure server-synced auto replies.")
            }
        }
    }
}
