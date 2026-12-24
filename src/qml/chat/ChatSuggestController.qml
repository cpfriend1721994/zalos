pragma ComponentBehavior: Bound
import QtQuick
import Zalos

QtObject {
    id: suggest
    property ChatComposerView source: null
    property bool isGroup: false
    property string mode: ""
    property int start: -1
    property list<var> items: []
    readonly property int count: suggest.items.length
    property int index: 0
    property string lastText: ""
    property int lastCursor: -1
    property string gifPendingQuery: ""
    property int pendingMentionAt: -1
    property string pendingMentionQuery: ""

    signal textReplaced(text: string, cursor: int)

    readonly property Timer gifQueryTimer: Timer {
        interval: 250
        onTriggered: ZaloClient.gifs.search(suggest.gifPendingQuery)
    }

    readonly property Connections gifResultsConnections: Connections {
        target: ZaloClient.gifs
        function onResultsChanged(): void {
            if (suggest.mode !== "gif") return;
            suggest.items = ZaloClient.gifs.results;
            suggest.index = 0;
        }
    }

    function close(): void {
        if (suggest.mode === "" && suggest.count === 0 && suggest.start < 0) return;
        suggest.mode = "";
        suggest.items = [];
        suggest.start = -1;
        suggest.index = 0;
        suggest.lastText = "";
        suggest.lastCursor = -1;
    }

    function update(composed: string, curPos: int): void {
        if (composed === suggest.lastText && curPos === suggest.lastCursor) return;
        suggest.lastText = composed;
        suggest.lastCursor = curPos;
        const gifBefore = TextUtils.substring(composed, 0, curPos);
        if (suggest.source.gifMatch(gifBefore)) {
            const gifQueryBefore = TextUtils.substring(composed, 0, curPos);
            suggest.gifPendingQuery = suggest.source.gifQuery(gifQueryBefore);
            suggest.mode = "gif";
            suggest.start = 0;
            suggest.index = 0;
            suggest.items = ZaloClient.gifs.results;
            gifQueryTimer.restart();
            return;
        }
        const mentionBefore = TextUtils.substring(composed, 0, curPos);
        const mentionAt = suggest.isGroup ? suggest.source.mentionStart(mentionBefore) : -1;
        if (mentionAt >= 0) {
            suggest.pendingMentionAt = mentionAt;
            const mentionQueryBefore = TextUtils.substring(composed, 0, curPos);
            suggest.pendingMentionQuery = suggest.source.mentionQuery(mentionQueryBefore);
            const allLabel = I18n.t("Báo cho cả nhóm", "Notify everyone");
            suggest.items = suggest.source.mentionCandidates(suggest.pendingMentionQuery, allLabel);
            suggest.mode = "mention";
            suggest.start = suggest.pendingMentionAt;
            suggest.index = 0;
            return;
        }
        const quickBefore = TextUtils.substring(composed, 0, curPos);
        if (suggest.source.quickMatch(quickBefore) && suggest.source.hasQuickMessages()) {
            const quickQueryBefore = TextUtils.substring(composed, 0, curPos);
            const query = suggest.source.quickQuery(quickQueryBefore);
            suggest.items = suggest.source.quickMatches(query, 8);
            suggest.mode = "quick";
            suggest.start = 0;
            suggest.index = 0;
            return;
        }
        suggest.close();
    }

    readonly property ChatItemView pickView: ChatItemView {}

    function accept(at: int, composed: string, cursor: int): void {
        if (at < 0 || at >= suggest.count) return;
        pickView.source = suggest.items[at];
        ZaloClient.composer.resetPreedit();
        if (suggest.mode === "mention") {
            const label = "@" + pickView.name;
            const head = TextUtils.substring(composed, 0, suggest.start);
            const tail = TextUtils.substring(composed, cursor, composed.length);
            suggest.textReplaced(head + label + " " + tail, suggest.start + label.length + 1);
            suggest.source.addMentionPick(pickView.uid, label);
        } else if (suggest.mode === "quick") {
            const quickText = pickView.text;
            suggest.textReplaced(quickText, quickText.length);
        } else if (suggest.mode === "gif") {
            suggest.textReplaced(TextUtils.substring(composed, cursor, composed.length), -1);
            ZaloClient.sendGifFromUrl(pickView.url);
        }
        suggest.close();
    }
}
