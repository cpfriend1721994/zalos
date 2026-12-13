pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    id: root
    anchors.fill: parent
    z: 230
    focus: true

    readonly property real pollId: ZaloClient.pollDialogId
    readonly property PollView poll: ZaloClient.pollObject(root.pollId)
    readonly property bool loaded: root.poll.loaded
    readonly property bool multi: root.poll.allowMultiChoices
    readonly property bool canVote: root.poll.canVote
    readonly property bool hideResults: root.poll.hideResults
    readonly property bool canViewVoters: root.poll.canViewVoters
    readonly property bool canAddOption: root.poll.canAddOption
    readonly property bool canManage: root.poll.canManage
    readonly property bool closed: root.poll.closed
    readonly property bool joined: root.poll.joined
    readonly property bool anonymous: root.poll.isAnonymous
    readonly property bool hidePreview: root.poll.isHideVotePreview
    readonly property string settingsVi: root.loaded ? root.poll.settingsFullVi : ""
    readonly property string settingsEn: root.loaded ? root.poll.settingsFullEn : ""
    readonly property bool creatorIsMe: root.poll.creatorIsMe
    readonly property int voterCount: root.poll.voterCount
    readonly property real createdTime: root.poll.createdTime
    readonly property string question: root.poll.question
    readonly property string creatorName: root.poll.creatorName
    readonly property string lockReason: root.poll.lockReason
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
    readonly property bool votersPage: votersPageMode < 0 ? ZaloClient.pollDialogVoters : votersPageMode === 1
    function showVotersPage(on: bool): void { root.votersPageMode = on ? 1 : 0; }

    function addOption(text: string): void {
        if (draft.isDuplicateOption(text)) {
            ZaloClient.notice(I18n.t("Phương án được thêm đã tồn tại", "That option already exists"));
            return;
        }
        draft.addOption(text);
    }
    function submit(): void {
        if (!draft.canSubmit()) return;
        ZaloClient.submitPollChoices(root.pollId, draft.selectedIds(), draft.addedTexts, draft.addedVotes());
        draft.markClean();
        draft.clearAdded();
        ZaloClient.closePollDialog();
    }
    function requestClose(): void {
        if (root.hasChange && root.canVote) discardConfirm.open();
        else ZaloClient.closePollDialog();
    }
    function reasonText(): string {
        if (root.lockReason === "closed") return I18n.t("Bình chọn đã đóng", "This poll is closed");
        if (root.lockReason === "expired") return I18n.t("Bình chọn đã hết hạn", "This poll has ended");
        if (root.lockReason === "after_vote") return I18n.t("Không thể thay đổi bình chọn", "You can't change your vote");
        return "";
    }

    Component.onCompleted: {
        root.rebuildVoters();
        root.forceActiveFocus();
    }
    Keys.onEscapePressed: root.requestClose()

    ZModalScrim {
        onDismissed: root.requestClose()
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.dp(32), Theme.dp(480))
        height: Math.min(root.height - Theme.dp(40), Theme.dp(640))
        radius: Theme.dp(12)
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1

        MouseArea { anchors.fill: parent }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Rectangle {
                    visible: root.votersPage
                    Layout.preferredWidth: Theme.dp(28)
                    Layout.preferredHeight: Theme.dp(28)
                    radius: Theme.dp(14)
                    color: backMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    ZIcon {
                        anchors.centerIn: parent
                        name: "arrow_left"
                        size: 16
                        color: ThemeManager.secondaryTextColor
                    }
                    MouseArea {
                        id: backMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.showVotersPage(false)
                    }
                }

                ZIcon {
                    visible: !root.votersPage
                    name: "poll"
                    size: 20
                    color: Theme.zaloBlue
                }

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: root.votersPage
                          ? I18n.t(root.voterCount + " người bình chọn", root.voterCount + " voters")
                          : I18n.t("Bình chọn", "Poll")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                    elide: Text.ElideRight
                }

                ZIconButton {
                    Layout.preferredWidth: Theme.dp(28)
                    Layout.preferredHeight: Theme.dp(28)
                    iconName: "close"
                    iconSize: 16
                    iconColor: ThemeManager.secondaryTextColor
                    tooltip: I18n.t("Đóng", "Close")
                    onClicked: root.requestClose()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: ThemeManager.dividerColor
            }

            Item {
                id: pollLoadingBox
                visible: !root.loaded
                Layout.fillWidth: true
                Layout.fillHeight: true
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: Theme.dp(10)
                    ZBusyIndicator {
                        Layout.alignment: Qt.AlignHCenter
                        running: pollLoadingBox.visible
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        textFormat: Text.PlainText
                        text: I18n.t("Đang tải bình chọn…", "Loading poll…")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        color: ThemeManager.secondaryTextColor
                    }
                }
            }

            StackLayout {
                visible: root.loaded
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: root.votersPage ? 1 : 0

                ZScrollView {
                    id: voteScroll
                    clip: true
                    contentWidth: availableWidth

                    ColumnLayout {
                        width: voteScroll.availableWidth
                        spacing: 10

                        Text {
                            id: pollQuestionText
                            Layout.fillWidth: true
                            text: ZaloClient.linkifyText(root.question)
                            textFormat: Text.StyledText
                            linkColor: Theme.linkColor
                            onLinkActivated: function(link) { ZaloClient.openLink(link); }
                            HoverHandler { cursorShape: pollQuestionText.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
                            wrapMode: Text.Wrap
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontTitle
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
                        }

                        Text {
                            visible: root.creatorName !== ""
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: I18n.t("Tạo bởi ", "Created by ")
                                  + (root.creatorIsMe ? I18n.t("Bạn", "you") : root.creatorName)
                                  + (root.createdTime > 0
                                     ? " · " + Qt.formatDateTime(new Date(root.createdTime), "dd/MM/yyyy") : "")
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor
                        }

                        Text {
                            Layout.fillWidth: true
                            text: I18n.t(root.settingsVi, root.settingsEn)
                            elide: Text.ElideRight
                            wrapMode: Text.Wrap
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor
                        }

                        Text {
                            visible: root.voterCount > 0
                            text: I18n.t(root.voterCount + " người bình chọn", root.voterCount + " voters")
                                  + (root.canViewVoters ? "  ›" : "")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            font.underline: dlgVotersMouse.containsMouse && root.canViewVoters
                            color: root.canViewVoters ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                            MouseArea {
                                id: dlgVotersMouse
                                anchors.fill: parent
                                enabled: root.canViewVoters
                                hoverEnabled: true
                                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                onClicked: root.showVotersPage(true)
                            }
                        }

                        Rectangle {
                            id: reasonBox
                            readonly property string message: root.reasonText().length > 0 ? root.reasonText()
                                : (root.hidePreview && !root.joined
                                   ? I18n.t("Bạn chỉ thấy kết quả sau khi bình chọn và không thể thay đổi lựa chọn.",
                                            "You'll see the results after voting, and you can't change your vote.")
                                   : "")
                            visible: message.length > 0
                            Layout.fillWidth: true
                            implicitHeight: reasonLbl.implicitHeight + 16
                            radius: 8
                            color: ThemeManager.inputFillColor
                            Text {
                                textFormat: Text.PlainText
                                id: reasonLbl
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.margins: 10
                                text: reasonBox.message
                                wrapMode: Text.Wrap
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSmall
                                color: ThemeManager.textColor
                            }
                        }

                        Repeater {
                            model: root.poll.options
                            delegate: Rectangle {
                                id: optRow
                                required property PollOptionView modelData
                                readonly property int optionId: optRow.modelData.optionId
                                readonly property bool voted: optRow.modelData.voted
                                readonly property real weight: optRow.modelData.weight
                                readonly property bool chosen: draft.revision >= 0 && draft.isSelected(optRow.optionId)
                                Layout.fillWidth: true
                                Layout.preferredHeight: Theme.dp(42)
                                radius: Theme.dp(8)
                                color: ThemeManager.inputFillColor
                                border.color: optRow.chosen ? Theme.zaloBlue : ThemeManager.inputFillColor
                                border.width: 1
                                clip: true

                                Rectangle {
                                    visible: !root.hideResults
                                    width: parent.width * optRow.weight
                                    height: parent.height
                                    radius: Theme.dp(8)
                                    color: Theme.zaloBlueLight
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    spacing: 8

                                    ZCheckBox {
                                        visible: root.canVote && root.multi
                                        checked: optRow.chosen
                                        onToggled: draft.toggle(optRow.optionId)
                                    }
                                    ZRadio {
                                        visible: root.canVote && !root.multi
                                        checked: optRow.chosen
                                        onClicked: draft.toggle(optRow.optionId)
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: optRow.modelData.content
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontBody
                                        color: ThemeManager.textColor
                                    }
                                    ZIcon {
                                        visible: !root.canVote && optRow.voted
                                        name: "check"
                                        size: 14
                                        color: Theme.zaloBlue
                                    }
                                    Row {
                                        visible: !root.hideResults && !root.anonymous
                                        spacing: -6
                                        Repeater {
                                            model: optRow.modelData.preview
                                            delegate: ZAvatar {
                                                required property PollVoterView modelData
                                                size: 20
                                                avatarUrl: modelData.avatar
                                                name: modelData.name
                                            }
                                        }
                                    }
                                    Text {
                                        textFormat: Text.PlainText
                                        visible: !root.hideResults
                                        text: optRow.modelData.votes + " · " + optRow.modelData.percent + "%"
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSmall
                                        color: ThemeManager.secondaryTextColor
                                    }
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    z: -1
                                    enabled: root.canVote
                                    cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                    onClicked: draft.toggle(optRow.optionId)
                                }
                            }
                        }

                        Repeater {
                            model: draft.addedTexts
                            delegate: Rectangle {
                                id: addedRow
                                required property string modelData
                                required property int index
                                readonly property bool voted: draft.revision >= 0 && draft.isAddedVoted(addedRow.index)
                                Layout.fillWidth: true
                                Layout.preferredHeight: Theme.dp(42)
                                radius: Theme.dp(8)
                                color: ThemeManager.inputFillColor
                                border.color: addedRow.voted ? Theme.zaloBlue : ThemeManager.borderColor
                                border.width: 1

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: Theme.dp(10)
                                    anchors.rightMargin: Theme.dp(6)
                                    spacing: Theme.dp(8)
                                    ZCheckBox {
                                        visible: root.multi
                                        checked: addedRow.voted
                                        onToggled: draft.toggleAdded(addedRow.index)
                                    }
                                    ZRadio {
                                        visible: !root.multi
                                        checked: addedRow.voted
                                        onClicked: draft.toggleAdded(addedRow.index)
                                    }
                                    Text {
                                        textFormat: Text.PlainText
                                        Layout.fillWidth: true
                                        text: addedRow.modelData + I18n.t("  (mới)", "  (new)")
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontBody
                                        color: ThemeManager.textColor
                                    }
                                    ZIconButton {
                                        Layout.preferredWidth: Theme.dp(26)
                                        Layout.preferredHeight: Theme.dp(26)
                                        iconName: "close"
                                        iconSize: 14
                                        iconColor: ThemeManager.secondaryTextColor
                                        tooltip: I18n.t("Bỏ phương án này", "Remove this option")
                                        onClicked: draft.removeAdded(addedRow.index)
                                    }
                                }
                            }
                        }

                        RowLayout {
                            id: addOptRow
                            visible: root.canAddOption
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

                    Text {
                        textFormat: Text.PlainText
                        visible: !root.canViewVoters
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        wrapMode: Text.Wrap
                        text: root.anonymous
                              ? I18n.t("Người tham gia không thể thấy người khác bình chọn.", "Participants can't see who voted.")
                              : I18n.t("Bạn chỉ thấy người bình chọn sau khi đã bình chọn.", "You'll see the voters after you vote.")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        color: ThemeManager.secondaryTextColor
                    }

                    ListView {
                        id: votersList
                        visible: root.canViewVoters
                        anchors.fill: parent
                        clip: true
                        cacheBuffer: 160
                        boundsBehavior: Flickable.StopAtBounds
                        T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                        model: draft.voters
                        delegate: Item {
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

                            Item {
                                visible: voterEntry.kind === "header"
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: Theme.dp(6)
                                height: Theme.dp(44)

                                RowLayout {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    spacing: Theme.dp(8)
                                    Text {
                                        Layout.fillWidth: true
                                        text: voterEntry.label
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontBody
                                        font.weight: Font.DemiBold
                                        color: ThemeManager.textColor
                                    }
                                    Rectangle {
                                        Layout.preferredHeight: Theme.dp(20)
                                        Layout.preferredWidth: pillText.implicitWidth + Theme.dp(16)
                                        radius: Theme.dp(10)
                                        color: Theme.zaloBlueLight
                                        Text {
                                            id: pillText
                                            anchors.centerIn: parent
                                            text: voterEntry.votes + " · " + voterEntry.percent + "%"
                                            textFormat: Text.PlainText
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontSmall
                                            font.weight: Font.DemiBold
                                            color: Theme.zaloBlueTonalText
                                        }
                                    }
                                }
                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: Theme.dp(4)
                                    radius: Theme.dp(2)
                                    color: ThemeManager.inputFillColor
                                    Rectangle {
                                        width: parent.width * voterEntry.weight
                                        height: parent.height
                                        radius: Theme.dp(2)
                                        color: Theme.zaloBlue
                                    }
                                }
                            }

                            Text {
                                visible: voterEntry.kind === "empty"
                                anchors.left: parent.left
                                anchors.leftMargin: Theme.dp(42)
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                text: voterEntry.label
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSmall
                                color: ThemeManager.secondaryTextColor
                            }

                            RowLayout {
                                visible: voterEntry.kind === "voter"
                                anchors.fill: parent
                                spacing: Theme.dp(10)
                                ZAvatar {
                                    Layout.preferredWidth: Theme.dp(32)
                                    Layout.preferredHeight: Theme.dp(32)
                                    size: 32
                                    avatarUrl: voterEntry.avatar
                                    name: voterEntry.label
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: voterEntry.label
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontBody
                                    color: ThemeManager.textColor
                                }
                                Rectangle {
                                    visible: voterEntry.isMe
                                    Layout.preferredHeight: Theme.dp(18)
                                    Layout.preferredWidth: meTag.implicitWidth + Theme.dp(12)
                                    radius: Theme.dp(9)
                                    color: Theme.zaloBlueLight
                                    Text {
                                        id: meTag
                                        anchors.centerIn: parent
                                        text: I18n.t("Bạn", "You")
                                        textFormat: Text.PlainText
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontCaption
                                        font.weight: Font.DemiBold
                                        color: Theme.zaloBlueTonalText
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Flow {
                visible: root.loaded && !root.votersPage
                Layout.fillWidth: true
                spacing: 8

                ZButton {
                    visible: root.canManage && !root.closed
                    variant: "secondary"
                    text: I18n.t("Khóa bình chọn", "Close poll")
                    onClicked: lockConfirm.open()
                }
                ZButton {
                    variant: "secondary"
                    text: I18n.t("Gửi vào nhóm", "Share to group")
                    onClicked: ZaloClient.sharePoll(root.pollId)
                }
                ZButton {
                    variant: "secondary"
                    text: root.canVote ? I18n.t("Hủy", "Cancel") : I18n.t("Đóng", "Close")
                    onClicked: root.requestClose()
                }
                ZButton {
                    visible: root.canVote
                    variant: "primary"
                    text: I18n.t("Bình chọn", "Vote")
                    enabled: root.hasChange
                    onClicked: root.submit()
                }
            }
        }
    }

    ZConfirmDialog {
        id: lockConfirm
        title: I18n.t("Khóa bình chọn?", "Close this poll?")
        okText: I18n.t("Khóa bình chọn", "Close poll")
        danger: true
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Sau khi khóa, mọi người sẽ không thể bình chọn nữa.", "Once closed, nobody can vote anymore.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
        onAccepted: ZaloClient.lockPoll(root.pollId)
    }

    ZConfirmDialog {
        id: discardConfirm
        title: I18n.t("Thoát bình chọn?", "Leave the poll?")
        okText: I18n.t("Thoát", "Leave")
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Bạn chưa lưu bình chọn của mình. Thoát bình chọn?", "Your vote isn't saved yet. Leave anyway?")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
        onAccepted: {
            draft.markClean();
            ZaloClient.closePollDialog();
        }
    }
}
