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
    readonly property string problem: ZaloClient.polls.draftError(questionInput.text, draft.options)
    readonly property bool touched: questionInput.length > 0

    component SettingRow: SettingsToggleRow {
        id: settingRow
        grouped: true
        singleLine: true
        opacity: settingRow.enabled ? 1.0 : 0.5

        MouseArea {
            anchors.fill: settingRow
            z: -1
            onClicked: settingRow.toggled(!settingRow.checked)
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
    }
    function closeModal(): void {
        draft.submitting = false;
        ZaloClient.ui.closeCreatePollModal();
        root.reset();
    }
    function create(): void {
        ZaloClient.polls.createFromDraft(ZaloClient.currentConversationId, questionInput.text, draft);
    }

    Connections {
        target: ZaloClient
        function onNotice(message: string): void {
            draft.submitting = false;
        }
    }

    Component.onCompleted: visibleChanged()
    onVisibleChanged: {
        if (visible) {
            root.reset();
            questionInput.forceActiveFocus();
        } else {
            draft.submitting = false;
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
                            objectName: "pollPinRow"
                            title: I18n.t("Ghim lên đầu trò chuyện", "Pin to the top of the chat")
                            checked: draft.pinToTop
                            onToggled: draft.pinToTop = !draft.pinToTop
                        }
                        SettingRow {
                            title: I18n.t("Chọn nhiều phương án", "Allow multiple choices")
                            checked: draft.multiChoice
                            onToggled: draft.multiChoice = !draft.multiChoice
                        }
                        SettingRow {
                            objectName: "pollAddOptionRow"
                            title: I18n.t("Có thể thêm phương án", "Members can add options")
                            enabled: !draft.hideResults
                            checked: draft.allowAddOption && !draft.hideResults
                            onToggled: draft.allowAddOption = !draft.allowAddOption
                        }
                        SettingRow {
                            objectName: "pollHideResultsRow"
                            title: I18n.t("Ẩn kết quả khi chưa bình chọn", "Hide results until voted")
                            checked: draft.hideResults
                            onToggled: draft.hideResults = !draft.hideResults
                        }
                        SettingRow {
                            title: I18n.t("Ẩn người bình chọn", "Hide voters")
                            checked: draft.hideVoters
                            onToggled: draft.hideVoters = !draft.hideVoters
                        }
                        SettingsRow {
                            id: deadlineRow
                            grouped: true
                            singleLine: true
                            Layout.preferredHeight: deadlineRow.trailingX > Theme.dp(16) ? Theme.dp(44) : -1
                            title: I18n.t("Thời hạn", "Deadline")

                            ZComboBox {
                                id: deadlineBox
                                objectName: "pollDeadlineBox"
                                readonly property list<var> labels: [I18n.t("Không thời hạn", "No deadline"), I18n.t("1 giờ", "1 hour"),
                                    I18n.t("1 ngày", "1 day"), I18n.t("3 ngày", "3 days"), I18n.t("7 ngày", "7 days")]
                                chromeMinimumWidth: Theme.dp(150)
                                model: deadlineBox.labels
                                currentIndex: draft.deadlineIndex
                                onActivated: function(index: int): void { draft.deadlineIndex = index; }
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
                enabled: root.problem === "" && !draft.submitting
                onClicked: root.create()
            }
        }
    }
}
