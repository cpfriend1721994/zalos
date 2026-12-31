pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZModal {
    id: root
    cardName: "pollVoteCard"
    title: root.votersPage
           ? I18n.t(root.poll.voterCount + " người bình chọn", root.poll.voterCount + " voters")
           : I18n.t("Bình chọn", "Poll")
    headerIcon: root.votersPage ? "" : "poll"
    leadingVisible: root.votersPage
    titleBadge: root.votersPage ? "" : root.statusBadge
    contentMargins: 18
    closeLayoutSize: Theme.dp(28)
    headerDivider: true
    headerDividerColor: ThemeManager.dividerColor
    headerTrailing: ZIconButton {
        objectName: "pollShareButton"
        visible: root.poll.loaded && !root.votersPage
        Layout.preferredWidth: Theme.dp(28)
        Layout.preferredHeight: Theme.dp(28)
        iconName: "share"
        iconSize: 16
        iconColor: ThemeManager.secondaryTextColor
        tooltip: I18n.t("Gửi vào nhóm", "Share to group")
        onClicked: ZaloClient.polls.share(root.pollId)
    }
    headerLeading: ZIconButton {
        Layout.preferredWidth: Theme.dp(28)
        Layout.preferredHeight: Theme.dp(28)
        iconName: "arrow_left"
        iconSize: 16
        iconColor: ThemeManager.secondaryTextColor
        onClicked: root.showVotersPage(false)
    }
    onCloseRequested: root.requestClose()
    focus: true

    readonly property real pollId: ZaloClient.polls.dialogId
    readonly property PollView poll: ZaloClient.polls.object(root.pollId)
    readonly property bool canViewVoters: root.poll.canViewVoters
    PollVoteDraft {
        id: draft
        poll: root.poll
    }
    Connections {
        target: root.poll
        function onChanged(): void { root.rebuildVoters(); }
    }
    onCanViewVotersChanged: root.rebuildVoters()
    function rebuildVoters(): void {
        draft.rebuildVoters(I18n.currentLanguage === "en");
    }
    readonly property bool hasChange: draft.hasChange
    property int votersPageMode: -1
    readonly property bool votersPage: votersPageMode < 0 ? ZaloClient.polls.dialogVoters : votersPageMode === 1
    function showVotersPage(on: bool): void { root.votersPageMode = on ? 1 : 0; }

    function addOption(text: string): void {
        if (draft.isDuplicateOption(text)) {
            ZaloClient.notice(I18n.t("Phương án được thêm đã tồn tại", "That option already exists"));
            return;
        }
        draft.addOption(text);
    }
    function submit(): void {
        ZaloClient.polls.submitDraft(root.pollId, draft);
    }
    function requestClose(): void {
        if (root.hasChange && root.poll.canVote) discardConfirmLazy.open();
        else ZaloClient.polls.closeDialog();
    }
    readonly property string statusBadge: root.poll.lockReason === "closed" ? I18n.t("Đã đóng", "Closed")
        : (root.poll.lockReason === "expired" ? I18n.t("Đã hết hạn", "Ended") : "")
    function reasonText(): string {
        if (root.poll.lockReason === "after_vote") return I18n.t("Không thể thay đổi bình chọn", "You can't change your vote");
        return "";
    }

    Component.onCompleted: {
        root.rebuildVoters();
        root.forceActiveFocus();
    }
    Keys.onEscapePressed: root.requestClose()

    ZEmptyState {
        visible: !root.poll.loaded
        Layout.fillWidth: true
        Layout.topMargin: Theme.dp(44)
        Layout.bottomMargin: Theme.dp(44)
        busy: true
        subtitle: I18n.t("Đang tải bình chọn…", "Loading poll…")
    }

    StackLayout {
        visible: root.poll.loaded
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: !root.votersPage ? voteColumn.implicitHeight
                                : (root.canViewVoters ? Math.max(Theme.dp(160), votersList.contentHeight) : votersHiddenText.implicitHeight)
        currentIndex: root.votersPage ? 1 : 0

        ZScrollView {
            id: voteScroll
            clip: true
            contentWidth: availableWidth

            ColumnLayout {
                id: voteColumn
                width: voteScroll.availableWidth
                spacing: 10

                ZRichText {
                    Layout.fillWidth: true
                    source: root.poll.question
                    elide: Text.ElideNone
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                }

                ZHint {
                    visible: root.poll.creatorName !== ""
                    Layout.fillWidth: true
                    text: I18n.t("Tạo bởi ", "Created by ")
                          + (root.poll.creatorIsMe ? I18n.t("Bạn", "you") : root.poll.creatorName)
                          + (root.poll.createdTime > 0
                             ? " · " + TextUtils.localDateText(root.poll.createdTime) : "")
                    elide: Text.ElideRight
                }

                ZHint {
                    Layout.fillWidth: true
                    text: I18n.t(root.poll.settingsFullVi, root.poll.settingsFullEn)
                    elide: Text.ElideRight
                    wrapMode: Text.Wrap
                }

                ZLinkText {
                    visible: root.poll.voterCount > 0
                    text: I18n.t(root.poll.voterCount + " người bình chọn", root.poll.voterCount + " voters")
                          + (root.canViewVoters ? "  ›" : "")
                    interactive: root.canViewVoters
                    color: root.canViewVoters ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                    onClicked: root.showVotersPage(true)
                }

                Rectangle {
                    id: reasonBox
                    readonly property string message: root.reasonText().length > 0 ? root.reasonText()
                        : (root.poll.isHideVotePreview && !root.poll.joined && root.statusBadge === ""
                           ? I18n.t("Bạn chỉ thấy kết quả sau khi bình chọn và không thể thay đổi lựa chọn.",
                                    "You'll see the results after voting, and you can't change your vote.")
                           : "")
                    visible: message.length > 0
                    Layout.fillWidth: true
                    implicitHeight: reasonLbl.implicitHeight + 16
                    radius: 8
                    color: ThemeManager.inputFillColor
                    ZText {
                        id: reasonLbl
                        anchors.left: reasonBox.left
                        anchors.right: reasonBox.right
                        anchors.verticalCenter: reasonBox.verticalCenter
                        anchors.margins: 10
                        text: reasonBox.message
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSmall
                    }
                }

                Repeater {
                    model: root.poll.options
                    delegate: ZPollOptionRow {
                        id: optRow
                        required property PollOptionView modelData
                        objectName: "pollDialogOption"
                        enabled: root.poll.canVote
                        text: optRow.modelData.content
                        mark: !root.poll.canVote ? PollOptionItem.Tick : (root.poll.allowMultiChoices ? PollOptionItem.CheckBox : PollOptionItem.Radio)
                        checked: root.poll.canVote ? draft.revision >= 0 && draft.isSelected(optRow.modelData.optionId) : optRow.modelData.voted
                        showResult: !root.poll.hideResults
                        anonymous: root.poll.isAnonymous
                        weight: optRow.modelData.weight
                        votes: optRow.modelData.votes
                        percent: optRow.modelData.percent
                        faces: optRow.modelData.preview
                        onClicked: draft.toggle(optRow.modelData.optionId)
                    }
                }

                Repeater {
                    model: draft.addedTexts
                    delegate: ZPollOptionRow {
                        id: addedRow
                        required property string modelData
                        required property int index
                        objectName: "pollDialogAdded"
                        added: true
                        text: addedRow.modelData + I18n.t("  (mới)", "  (new)")
                        mark: root.poll.allowMultiChoices ? PollOptionItem.CheckBox : PollOptionItem.Radio
                        checked: draft.revision >= 0 && draft.isAddedVoted(addedRow.index)
                        trailingWidth: Theme.dp(40)
                        onClicked: draft.toggleAdded(addedRow.index)

                        ZIconButton {
                            objectName: "pollDialogRemove"
                            anchors.right: addedRow.right
                            anchors.rightMargin: Theme.dp(6)
                            anchors.verticalCenter: addedRow.verticalCenter
                            width: Theme.dp(26)
                            height: Theme.dp(26)
                            iconName: "close"
                            iconSize: 14
                            iconColor: ThemeManager.secondaryTextColor
                            tooltip: I18n.t("Bỏ phương án này", "Remove this option")
                            onClicked: draft.removeAdded(addedRow.index)
                        }
                    }
                }

                RowLayout {
                    id: addOptRow
                    visible: root.poll.canAddOption
                    Layout.fillWidth: true
                    spacing: 8
                    function submitNew(): void {
                        InputMethodControl.commit();
                        root.addOption(newOptionInput.text);
                        newOptionInput.text = "";
                    }
                    ZTextField {
                        id: newOptionInput
                        Layout.fillWidth: true
                        maximumLength: 120
                        placeholderText: I18n.t("Thêm phương án", "Add an option")
                        onAccepted: addOptRow.submitNew()
                    }
                    ZButton {
                        variant: "secondary"
                        text: I18n.t("Thêm", "Add")
                        enabled: newOptionInput.length > 0
                        onClicked: addOptRow.submitNew()
                    }
                }
            }
        }

        Item {
            id: votersPagePane

            ZText {
                id: votersHiddenText
                visible: !root.canViewVoters
                anchors.top: votersPagePane.top
                anchors.left: votersPagePane.left
                anchors.right: votersPagePane.right
                wrapMode: Text.Wrap
                text: root.poll.isAnonymous
                      ? I18n.t("Người tham gia không thể thấy người khác bình chọn.", "Participants can't see who voted.")
                      : I18n.t("Bạn chỉ thấy người bình chọn sau khi đã bình chọn.", "You'll see the voters after you vote.")
                color: ThemeManager.secondaryTextColor
            }

            ListView {
                id: votersList
                visible: root.canViewVoters
                anchors.fill: parent
                clip: true
                reuseItems: true
                cacheBuffer: 160
                boundsBehavior: Flickable.StopAtBounds
                ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                model: draft.voters
                delegate: Loader {
                    id: voterEntry
                    required property string kind
                    required property string label
                    required property string avatar
                    required property bool isMe
                    required property int votes
                    required property int percent
                    required property real weight
                    width: votersList.width
                    height: voterEntry.kind === "header" ? Theme.dp(54) : (voterEntry.kind === "empty" ? Theme.dp(30) : Theme.dp(46))
                    sourceComponent: voterEntry.kind === "header" ? voterHeader : (voterEntry.kind === "empty" ? voterEmpty : voterPerson)

                    Component {
                        id: voterHeader
                        Item {
                            id: headerBox
                            RowLayout {
                                anchors.left: headerBox.left
                                anchors.right: headerBox.right
                                anchors.top: headerBox.top
                                anchors.topMargin: voterEntry.height - Theme.dp(6) - Theme.dp(44)
                                spacing: Theme.dp(8)
                                ZText {
                                    Layout.fillWidth: true
                                    text: voterEntry.label
                                    elide: Text.ElideRight
                                    font.weight: Font.DemiBold
                                }
                                ZPill {
                                    text: voterEntry.votes + " · " + voterEntry.percent + "%"
                                    textSize: Theme.fontSmall
                                }
                            }
                            Rectangle {
                                id: voterBar
                                anchors.left: headerBox.left
                                anchors.right: headerBox.right
                                anchors.bottom: headerBox.bottom
                                anchors.bottomMargin: Theme.dp(6)
                                height: Theme.dp(4)
                                radius: Theme.dp(2)
                                color: ThemeManager.inputFillColor
                                Rectangle {
                                    width: voterBar.width * voterEntry.weight
                                    height: voterBar.height
                                    radius: Theme.dp(2)
                                    color: Theme.zaloBlue
                                }
                            }
                        }
                    }

                    Component {
                        id: voterEmpty
                        ZHint {
                            leftPadding: Theme.dp(42)
                            verticalAlignment: Text.AlignVCenter
                            text: voterEntry.label
                            elide: Text.ElideRight
                        }
                    }

                    Component {
                        id: voterPerson
                        PersonRowItem {
                            id: personRow
                            passive: true
                            itemSpacing: Theme.dp(10)
                            avatarUrl: voterEntry.avatar
                            personName: voterEntry.label
                            title: voterEntry.label + (voterEntry.isMe ? I18n.t(" (Bạn)", " (You)") : "")

                            Accessible.role: Accessible.ListItem
                            Accessible.name: personRow.title
                        }
                    }
                }
            }
        }
    }

    Flow {
        id: pollActions
        objectName: "pollActions"
        readonly property bool showLock: root.poll.canManage && !root.poll.closed
        readonly property real naturalWidth: (pollActions.showLock ? pollLockButton.implicitWidth : 0)
            + (root.poll.canVote ? pollSubmitButton.implicitWidth : 0)
            + (pollActions.showLock && root.poll.canVote ? pollActions.spacing : 0)
        visible: root.poll.loaded && !root.votersPage && (pollActions.showLock || root.poll.canVote)
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: Math.min(root.contentWidth, Math.ceil(pollActions.naturalWidth))
        spacing: Theme.dp(8)

        ZButton {
            id: pollLockButton
            visible: pollActions.showLock
            variant: "secondary"
            iconName: "lock"
            text: I18n.t("Khóa bình chọn", "Close poll")
            onClicked: lockConfirmLazy.open()
        }
        ZButton {
            id: pollSubmitButton
            objectName: "pollSubmitButton"
            visible: root.poll.canVote
            variant: "primary"
            iconName: "check"
            text: I18n.t("Bình chọn", "Vote")
            enabled: root.hasChange
            onClicked: root.submit()
        }
    }

    ZLazyConfirm {
        id: lockConfirmLazy
        title: I18n.t("Khóa bình chọn?", "Close this poll?")
        message: I18n.t("Sau khi khóa, mọi người sẽ không thể bình chọn nữa.", "Once closed, nobody can vote anymore.")
        okText: I18n.t("Khóa bình chọn", "Close poll")
        danger: true
        onAccepted: ZaloClient.polls.lock(root.pollId)
    }
    ZLazyConfirm {
        id: discardConfirmLazy
        title: I18n.t("Thoát bình chọn?", "Leave the poll?")
        message: I18n.t("Bạn chưa lưu bình chọn của mình. Thoát bình chọn?", "Your vote isn't saved yet. Leave anyway?")
        okText: I18n.t("Thoát", "Leave")
        onAccepted: {
            draft.markClean();
            ZaloClient.polls.closeDialog();
        }
    }
}
