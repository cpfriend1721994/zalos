pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: root
    required property bool isMine
    required property string senderName
    required property var pollData
    required property MessageExtraView extra
    required property bool showCard
    required property string question
    required property real availableWidth

    PollRefView {
        id: pollRef
        source: root.pollData
    }
    readonly property real pollId: pollRef.pollId
    readonly property PollView poll: ZaloClient.pollObject(root.pollId)
    readonly property bool loaded: root.poll.loaded
    readonly property bool hideResults: root.poll.hideResults
    readonly property bool canViewVoters: root.poll.canViewVoters
    readonly property bool anonymous: root.poll.isAnonymous
    readonly property string settingsVi: root.loaded ? root.poll.settingsCardVi : ""
    readonly property string settingsEn: root.loaded ? root.poll.settingsCardEn : ""
    readonly property int voterCount: root.loaded ? root.poll.voterCount : 0
    readonly property string lockReason: root.loaded ? root.poll.lockReason : ""
    readonly property string action: root.loaded && root.poll.action !== "" ? root.poll.action : "vote"
    readonly property int optionCount: root.poll.options.length
    readonly property string pollTextVi: root.extra.pollTextVi
    readonly property string pollTextEn: root.extra.pollTextEn
    readonly property bool anonActor: root.extra.pollAnonActor
    readonly property string actor: root.isMine ? I18n.t("Bạn", "You")
                                                : (root.anonActor ? I18n.t("Có thành viên", "A member")
                                                                                     : root.senderName)
    readonly property string actionText: I18n.t(root.pollTextVi, root.pollTextEn)
    readonly property string shortQuestion: root.question.length > 50 ? TextUtils.substring(root.question, 0, 50) + "…" : root.question
    readonly property real cardWidth: Math.min(Theme.dp(360), root.availableWidth - Theme.dp(48))
    readonly property bool canPick: root.loaded && ZaloClient.pollRevision >= 0 && ZaloClient.pollCanPick(root.pollId)
    readonly property bool multiChoice: ZaloClient.pollRevision >= 0 && ZaloClient.pollMultiChoice(root.pollId)
    readonly property bool joined: ZaloClient.pollRevision >= 0 && ZaloClient.pollJoined(root.pollId)
    property list<var> pickedIds
    readonly property list<string> noOptions: []
    readonly property list<var> noVoted: []
    property bool pickDirty: false
    readonly property bool hasChange: !root.sameAsSaved()

    spacing: 8

    function openDialog(voters: bool): void {
        if (root.pollId > 0) ZaloClient.openPollDialog(root.pollId, ZaloClient.currentConversationId, voters);
    }
    function refresh(): void {
        if (root.showCard && root.pollId > 0 && !root.loaded) ZaloClient.refreshPoll(root.pollId, false);
    }
    function actionLabel(): string {
        if (root.action === "change") return I18n.t("Đổi lựa chọn", "Change vote");
        if (root.action === "view") return I18n.t("Xem lựa chọn", "View options");
        return I18n.t("Bình chọn", "Vote");
    }
    function syncPicked(): void {
        if (root.pickDirty || !root.loaded) return;
        root.pickedIds = TextUtils.votedOptionIds(root.poll.options);
    }
    function sameAsSaved(): bool {
        const opts = root.poll.options;
        let savedCount = 0;
        for (let i = 0; i < opts.length; ++i) {
            if (!opts[i].voted) continue;
            savedCount++;
            if (!root.isPicked(opts[i].optionId)) return false;
        }
        return savedCount === root.pickedIds.length;
    }
    function isPicked(id: int): bool {
        for (let i = 0; i < root.pickedIds.length; ++i) {
            if (root.pickedIds[i] === id) return true;
        }
        return false;
    }
    function pick(id: int): void {
        if (!root.canPick || id <= 0) return;
        if (root.multiChoice) root.pickedIds = TextUtils.toggledInt(root.pickedIds, id);
        else root.pickedIds = TextUtils.exclusiveInt(root.pickedIds, id);
        root.pickDirty = true;
    }
    function submitPicked(): void {
        if (!root.canPick) {
            root.openDialog(false);
            return;
        }
        if (root.pickedIds.length === 0 && !root.joined) return;
        ZaloClient.submitPollChoices(root.pollId, root.pickedIds, root.noOptions, root.noVoted);
        root.pickDirty = false;
    }

    Component.onCompleted: root.refresh()
    onPollIdChanged: {
        root.pickDirty = false;
        root.pickedIds = [];
        root.syncPicked();
        root.refresh();
    }
    onShowCardChanged: root.refresh()
    Connections {
        target: root.poll
        function onChanged(): void { root.syncPicked(); }
    }

    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        Layout.fillWidth: false
        Layout.maximumWidth: root.availableWidth - 48
        spacing: 6

        ZIcon {
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 1
            name: "poll"
            size: 14
            color: ThemeManager.secondaryTextColor
        }

        ZText {
            visible: root.actor !== ""
            Layout.alignment: Qt.AlignTop
            Layout.maximumWidth: 160
            text: root.actor
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
        }

        ZText {
            Layout.maximumWidth: Math.max(Theme.dp(80), root.availableWidth - Theme.dp(280))
            wrapMode: Text.Wrap
            text: root.actionText + (root.shortQuestion !== "" ? " “" + root.shortQuestion + "”" : "")
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }

        ZText {
            Layout.alignment: Qt.AlignTop
            visible: root.pollId > 0
            text: I18n.t("Xem", "View")
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
            font.underline: viewInfoMouse.containsMouse
            color: Theme.zaloBlue

            MouseArea {
                id: viewInfoMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.openDialog(false)
            }
        }
    }

    Rectangle {
        id: card
        visible: root.showCard
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: root.cardWidth
        implicitWidth: root.cardWidth
        implicitHeight: cardCol.implicitHeight + 28
        radius: 12
        color: ThemeManager.surfaceColor
        border.color: cardMouse.containsMouse ? Theme.zaloBlue : ThemeManager.borderColor
        border.width: 1

        MouseArea {
            id: cardMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.openDialog(false)
        }

        ColumnLayout {
            id: cardCol
            anchors.left: card.left
            anchors.right: card.right
            anchors.top: card.top
            anchors.margins: 14
            spacing: 8

            ZText {
                Layout.fillWidth: true
                text: root.question
                wrapMode: Text.Wrap
                maximumLineCount: 4
                elide: Text.ElideRight
                font.pixelSize: Theme.fontSubtitle
                font.weight: Font.DemiBold
            }

            ZText {
                readonly property string value: I18n.t(root.settingsVi, root.settingsEn)
                visible: value !== ""
                Layout.fillWidth: true
                text: value
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }

            ZText {
                visible: root.loaded && root.voterCount > 0
                text: I18n.t(root.voterCount + " người bình chọn", root.voterCount + " voters")
                      + (root.canViewVoters ? "  ›" : "")
                font.pixelSize: Theme.fontSmall
                font.underline: votersMouse.containsMouse && root.canViewVoters
                color: root.canViewVoters ? Theme.zaloBlue : ThemeManager.secondaryTextColor

                MouseArea {
                    id: votersMouse
                    anchors.fill: parent
                    enabled: root.canViewVoters
                    hoverEnabled: true
                    cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: root.openDialog(true)
                }
            }

            ZText {
                visible: !root.loaded
                text: I18n.t("Đang tải bình chọn…", "Loading poll…")
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }

            Repeater {
                model: root.loaded ? 0 : 3
                delegate: Rectangle {
                    required property int index
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.dp(36)
                    radius: Theme.dp(8)
                    color: ThemeManager.inputFillColor
                }
            }

            Repeater {
                model: root.loaded ? root.poll.options : null
                delegate: Rectangle {
                    id: optRow
                    required property int index
                    required property PollOptionView modelData
                    visible: optRow.index < 3
                    readonly property bool picked: root.isPicked(optRow.modelData.optionId)
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.dp(36)
                    radius: Theme.dp(8)
                    color: ThemeManager.inputFillColor
                    border.color: optRow.picked ? Theme.zaloBlue : ThemeManager.inputFillColor
                    border.width: 1
                    clip: true

                    Rectangle {
                        visible: !root.hideResults
                        width: optRow.width * optRow.modelData.weight
                        height: optRow.height
                        radius: Theme.dp(8)
                        color: Theme.zaloBlueLight
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(10)
                        anchors.rightMargin: Theme.dp(10)
                        spacing: Theme.dp(6)

                        ZText {
                            Layout.fillWidth: true
                            text: optRow.modelData.content
                            elide: Text.ElideRight
                        }
                        ZIcon {
                            visible: optRow.picked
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
                        ZText {
                            visible: !root.hideResults
                            text: optRow.modelData.votes
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        enabled: root.canPick
                        hoverEnabled: true
                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: root.pick(optRow.modelData.optionId)
                    }
                }
            }

            ZText {
                visible: root.loaded && root.optionCount > 3
                text: I18n.t("+" + (root.optionCount - 3) + " phương án khác", "+" + (root.optionCount - 3) + " more options")
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }

            ZText {
                visible: root.lockReason === "closed" || root.lockReason === "expired"
                text: root.lockReason === "closed" ? I18n.t("Bình chọn đã khóa", "Poll closed")
                                                         : I18n.t("Bình chọn đã hết hạn", "Poll ended")
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                color: ThemeManager.secondaryTextColor
            }

            ZButton {
                visible: root.loaded
                Layout.fillWidth: true
                variant: root.hasChange ? "primary" : "tonal"
                text: root.actionLabel()
                enabled: !root.canPick || root.hasChange
                onClicked: root.submitPicked()
            }
        }
    }
}
