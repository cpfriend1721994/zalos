pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: root
    visible: ZaloClient.ui.showCreatePollModal
    anchors.fill: parent
    z: 220

    PollCreateDraft {
        id: draft
    }
    readonly property int optionCount: draft.count
    property bool multiChoice: true
    property bool allowAddOption: true
    property bool hideResults: false
    property bool hideVoters: false
    property bool pinToTop: false
    property int deadlineIndex: 0
    property bool submitting: false
    readonly property list<real> deadlineMs: [0, 3600000, 86400000, 259200000, 604800000]
    readonly property string problem: ZaloClient.polls.draftError(questionInput.text, draft.options)
    readonly property bool touched: questionInput.length > 0

    component SettingRow: Item {
        id: settingRow
        property string label: ""
        property bool checked: false
        property bool available: true
        property bool divider: true
        signal toggled(bool value)
        Layout.fillWidth: true
        implicitHeight: Theme.dp(40)
        opacity: settingRow.available ? 1.0 : 0.5
        Rectangle {
            antialiasing: true
            visible: settingRow.divider
            anchors.top: settingRow.top
            anchors.left: settingRow.left
            anchors.right: settingRow.right
            anchors.leftMargin: Theme.dp(14)
            height: 1
            color: ThemeManager.dividerColor
        }
        RowLayout {
            anchors.fill: settingRow
            anchors.leftMargin: Theme.dp(14)
            anchors.rightMargin: Theme.dp(12)
            spacing: Theme.dp(10)
            ZText {
                Layout.fillWidth: true
                text: settingRow.label
                elide: Text.ElideRight
            }
            ZSwitch {
                enabled: settingRow.available
                checked: settingRow.checked
                onToggled: settingRow.toggled(!settingRow.checked)
            }
        }
        TapHandler {
            enabled: settingRow.available
            onTapped: settingRow.toggled(!settingRow.checked)
        }
    }

    component SectionLabel: ZText {
        Layout.topMargin: Theme.dp(6)
        font.pixelSize: Theme.fontSmall
        font.weight: Font.DemiBold
        color: ThemeManager.secondaryTextColor
    }

    function reset(): void {
        questionInput.text = "";
        draft.reset();
        root.multiChoice = true;
        root.allowAddOption = true;
        root.hideResults = false;
        root.hideVoters = false;
        root.pinToTop = false;
        root.deadlineIndex = 0;
        root.submitting = false;
    }
    function closeModal(): void {
        root.submitting = false;
        ZaloClient.ui.closeCreatePollModal();
        root.reset();
    }
    function create(): void {
        if (root.submitting) return;
        const problem = root.problem;
        if (problem !== "") {
            ZaloClient.notice(problem);
            return;
        }
        root.submitting = true;
        const nowMs = TextUtils.nowMs();
        const ms = root.deadlineMs[root.deadlineIndex];
        const expiredTime = ms > 0 ? nowMs + ms : 0;
        const question = TextUtils.trimmed(questionInput.text);
        const conversationId = ZaloClient.currentConversationId;
        const options = draft.options;
        const allowMulti = root.multiChoice;
        const allowNew = root.allowAddOption && !root.hideResults;
        const hideVotes = root.hideResults;
        const anonymous = root.hideVoters;
        const pinAct = root.pinToTop;
        ZaloClient.polls.create(conversationId, question, options, {
            allowMultiChoices: allowMulti,
            allowAddNewOption: allowNew,
            hideVotePreview: hideVotes,
            isAnonymous: anonymous,
            pinAct: pinAct,
            expiredTime: expiredTime
        });
    }

    Connections {
        target: ZaloClient
        function onNotice(message: string): void {
            root.submitting = false;
        }
    }

    Component.onCompleted: visibleChanged()
    onVisibleChanged: {
        if (visible) {
            root.reset();
            questionInput.forceActiveFocus();
        } else {
            root.submitting = false;
        }
    }

    ZModalScrim {
        onDismissed: root.closeModal()
    }

    ZModalCard {
        id: card
        width: Math.min(root.width - Theme.dp(32), Theme.dp(440))
        height: Math.min(root.height - Theme.dp(40), card.contentImplicitHeight + card.contentMargins * 2)
        title: I18n.t("Tạo bình chọn", "Create poll")
        headerIcon: "poll"
        headerDivider: true
        headerDividerColor: ThemeManager.dividerColor
        contentSpacing: 10
        onCloseRequested: root.closeModal()

        ZScrollView {
            id: bodyScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: pollBody.implicitHeight
            clip: true
            contentWidth: availableWidth

            ColumnLayout {
                id: pollBody
                width: bodyScroll.availableWidth
                spacing: Theme.dp(8)

                ZTextField {
                    id: questionInput
                    objectName: "pollQuestionInput"
                    Layout.fillWidth: true
                    implicitHeight: Theme.dp(44)
                    maximumLength: 200
                    placeholderText: I18n.t("Đặt câu hỏi bình chọn", "Ask a question")
                    font.pixelSize: Theme.fontBodyLarge
                    font.weight: Font.DemiBold
                }

                ZText {
                    visible: questionInput.length >= 160
                    Layout.alignment: Qt.AlignRight
                    text: questionInput.length + "/200"
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                }

                SectionLabel {
                    text: I18n.t("Lựa chọn", "Options")
                }

                Repeater {
                    model: root.optionCount

                    RowLayout {
                        id: pollOptionRow
                        required property int index
                        Layout.fillWidth: true
                        spacing: Theme.dp(4)

                        ZTextField {
                            objectName: "pollOptionInput" + pollOptionRow.index
                            Layout.fillWidth: true
                            maximumLength: 120
                            placeholderText: I18n.t("Lựa chọn ", "Option ") + (pollOptionRow.index + 1)
                            text: draft.revision >= 0 ? draft.optionAt(pollOptionRow.index) : ""
                            onTextChanged: {
                                if (draft.optionAt(pollOptionRow.index) !== text) draft.setOption(pollOptionRow.index, text);
                            }
                        }

                        ZIconButton {
                            Layout.preferredWidth: Theme.dp(28)
                            Layout.preferredHeight: Theme.dp(28)
                            visible: root.optionCount > 2
                            iconName: "close"
                            iconSize: 14
                            iconColor: ThemeManager.secondaryTextColor
                            tooltip: I18n.t("Xóa lựa chọn", "Remove option")
                            onClicked: draft.removeOption(pollOptionRow.index)
                        }
                    }
                }

                ZButton {
                    objectName: "pollAddOption"
                    visible: root.optionCount < 30
                    variant: "tonal"
                    iconName: "plus"
                    text: I18n.t("Thêm lựa chọn", "Add option")
                    onClicked: draft.appendOption()
                }

                SectionLabel {
                    text: I18n.t("Cài đặt", "Settings")
                }

                Rectangle {
                    id: settingsCard
                    Layout.fillWidth: true
                    implicitHeight: settingsColumn.implicitHeight
                    radius: Theme.dp(8)
                    color: "transparent"
                    border.color: ThemeManager.borderColor
                    border.width: 1

                    ColumnLayout {
                        id: settingsColumn
                        width: settingsCard.width
                        spacing: 0

                        SettingRow {
                            divider: false
                            label: I18n.t("Ghim lên đầu trò chuyện", "Pin to the top of the chat")
                            checked: root.pinToTop
                            onToggled: root.pinToTop = !root.pinToTop
                        }
                        SettingRow {
                            label: I18n.t("Chọn nhiều phương án", "Allow multiple choices")
                            checked: root.multiChoice
                            onToggled: root.multiChoice = !root.multiChoice
                        }
                        SettingRow {
                            label: I18n.t("Có thể thêm phương án", "Members can add options")
                            available: !root.hideResults
                            checked: root.allowAddOption && !root.hideResults
                            onToggled: root.allowAddOption = !root.allowAddOption
                        }
                        SettingRow {
                            label: I18n.t("Ẩn kết quả khi chưa bình chọn", "Hide results until voted")
                            checked: root.hideResults
                            onToggled: root.hideResults = !root.hideResults
                        }
                        SettingRow {
                            label: I18n.t("Ẩn người bình chọn", "Hide voters")
                            checked: root.hideVoters
                            onToggled: root.hideVoters = !root.hideVoters
                        }
                        Item {
                            id: deadlineRow
                            Layout.fillWidth: true
                            implicitHeight: Theme.dp(44)
                            Rectangle {
                                antialiasing: true
                                anchors.top: deadlineRow.top
                                anchors.left: deadlineRow.left
                                anchors.right: deadlineRow.right
                                anchors.leftMargin: Theme.dp(14)
                                height: 1
                                color: ThemeManager.dividerColor
                            }
                            RowLayout {
                                anchors.fill: deadlineRow
                                anchors.leftMargin: Theme.dp(14)
                                anchors.rightMargin: Theme.dp(8)
                                spacing: Theme.dp(10)
                                ZText {
                                    Layout.fillWidth: true
                                    text: I18n.t("Thời hạn", "Deadline")
                                    elide: Text.ElideRight
                                }
                                ZComboBox {
                                    id: deadlineBox
                                    objectName: "pollDeadlineBox"
                                    readonly property list<var> labels: [I18n.t("Không thời hạn", "No deadline"), I18n.t("1 giờ", "1 hour"),
                                        I18n.t("1 ngày", "1 day"), I18n.t("3 ngày", "3 days"), I18n.t("7 ngày", "7 days")]
                                    chromeMinimumWidth: Theme.dp(150)
                                    model: deadlineBox.labels
                                    currentIndex: root.deadlineIndex
                                    onActivated: function(index: int): void { root.deadlineIndex = index; }
                                }
                            }
                        }
                    }
                }
            }
        }

        ZText {
            visible: root.touched && root.problem !== ""
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: root.problem
            font.pixelSize: Theme.fontSmall
            color: Theme.badgeRed
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            Item { Layout.fillWidth: true }

            ZButton {
                variant: "secondary"
                text: I18n.t("Hủy", "Cancel")
                onClicked: root.closeModal()
            }

            ZButton {
                objectName: "pollCreateButton"
                variant: "primary"
                text: I18n.t("Tạo bình chọn", "Create poll")
                enabled: root.problem === "" && !root.submitting
                onClicked: root.create()
            }
        }
    }
}
