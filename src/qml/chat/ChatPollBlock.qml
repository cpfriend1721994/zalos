pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: root
    required property bool isMine
    required property string senderName
    required property var pollData
    required property var extra
    required property bool showCard
    required property string question
    required property real availableWidth

    readonly property real pollId: JsonField.num(root.pollData, "poll_id")
    readonly property PollView poll: ZaloClient.pollObject(root.pollId)
    readonly property bool loaded: root.poll.loaded
    readonly property bool hideResults: root.poll.hideResults
    readonly property bool canViewVoters: root.poll.canViewVoters
    readonly property bool anonymous: root.poll.isAnonymous
    readonly property string settingsVi: root.loaded ? root.poll.settingsCardVi : ""
    readonly property string settingsEn: root.loaded ? root.poll.settingsCardEn : ""
    readonly property int voterCount: root.loaded ? root.poll.voterCount : 0
    readonly property string lockReason: root.loaded ? root.poll.lockReason : ""
    readonly property string action: root.loaded && root.poll.action.length > 0 ? root.poll.action : "vote"
    readonly property int optionCount: root.poll.options.length
    readonly property string pollTextVi: JsonField.str(root.extra, "pollTextVi")
    readonly property string pollTextEn: JsonField.str(root.extra, "pollTextEn")
    readonly property bool anonActor: JsonField.flag(root.extra, "pollAnonActor")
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
        const opts = root.poll.options;
        const ids = [];
        const count = opts.length;
        for (let i = 0; i < count; ++i) {
            if (opts[i].voted) ids[ids.length] = opts[i].optionId;
        }
        root.pickedIds = ids;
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
        if (root.multiChoice) {
            const next = [];
            const count = root.pickedIds.length;
            let found = false;
            for (let i = 0; i < count; ++i) {
                if (root.pickedIds[i] === id) found = true;
                else next[next.length] = root.pickedIds[i];
            }
            if (!found) next[next.length] = id;
            root.pickedIds = next;
        } else {
            const single = [];
            if (!root.isPicked(id)) single[0] = id;
            root.pickedIds = single;
        }
        root.pickDirty = true;
    }
    function submitPicked(): void {
        if (!root.canPick) {
            root.openDialog(false);
            return;
        }
        if (root.pickedIds.length === 0 && !root.joined) return;
        const ids = root.pickedIds;
        ZaloClient.submitPollChoices(root.pollId, ids, [], []);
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

        Text {
            visible: root.actor.length > 0
            Layout.alignment: Qt.AlignTop
            Layout.maximumWidth: 160
            text: root.actor
            elide: Text.ElideRight
            textFormat: Text.PlainText
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
            color: ThemeManager.textColor
        }

        Text {
            Layout.maximumWidth: root.availableWidth - 280
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: root.actionText + (root.shortQuestion.length > 0 ? " “" + root.shortQuestion + "”" : "")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }

        Text {
            Layout.alignment: Qt.AlignTop
            visible: root.pollId > 0
            text: I18n.t("Xem", "View")
            font.family: Theme.fontFamily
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
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 14
            spacing: 8

            Text {
                Layout.fillWidth: true
                text: root.question
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 4
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSubtitle
                font.weight: Font.DemiBold
                color: ThemeManager.textColor
            }

            Text {
                textFormat: Text.PlainText
                readonly property string value: I18n.t(root.settingsVi, root.settingsEn)
                visible: value.length > 0
                Layout.fillWidth: true
                text: value
                wrapMode: Text.Wrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }

            Text {
                visible: root.loaded && root.voterCount > 0
                text: I18n.t(root.voterCount + " người bình chọn", root.voterCount + " voters")
                      + (root.canViewVoters ? "  ›" : "")
                font.family: Theme.fontFamily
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

            Text {
                visible: !root.loaded
                text: I18n.t("Đang tải bình chọn…", "Loading poll…")
                font.family: Theme.fontFamily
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
                        width: parent.width * optRow.modelData.weight
                        height: parent.height
                        radius: Theme.dp(8)
                        color: Theme.zaloBlueLight
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(10)
                        anchors.rightMargin: Theme.dp(10)
                        spacing: Theme.dp(6)

                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            text: optRow.modelData.content
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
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
                        Text {
                            textFormat: Text.PlainText
                            visible: !root.hideResults
                            text: optRow.modelData.votes
                            font.family: Theme.fontFamily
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

            Text {
                visible: root.loaded && root.optionCount > 3
                text: I18n.t("+" + (root.optionCount - 3) + " phương án khác", "+" + (root.optionCount - 3) + " more options")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }

            Text {
                textFormat: Text.PlainText
                visible: root.lockReason === "closed" || root.lockReason === "expired"
                text: root.lockReason === "closed" ? I18n.t("Bình chọn đã khóa", "Poll closed")
                                                         : I18n.t("Bình chọn đã hết hạn", "Poll ended")
                font.family: Theme.fontFamily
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
