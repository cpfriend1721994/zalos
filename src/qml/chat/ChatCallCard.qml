pragma ComponentBehavior: Bound
import Zalos

CallCardItem {
    id: card
    required property MessageExtraView extra

    duration: card.extra.callDuration
    missed: card.extra.callMissed
    video: card.extra.callVideo || ZaloClient.currentConversationIsGroup
    joinable: card.extra.callJoinable
    onCallBackRequested: {
        if (ZaloClient.currentConversationIsGroup || card.extra.callGroup) ZaloClient.ui.openGroupCallPicker(ZaloClient.currentConversationId);
        else if (card.extra.callVideo) ZaloClient.startVideoCall();
        else ZaloClient.startVoiceCall();
    }
    onJoinRequested: ZaloClient.calls.joinGroupCall(card.extra.callId, ZaloClient.currentConversationId, card.extra.callHostId, ZaloClient.currentConversationName, ZaloClient.currentConversationAvatar, card.extra.callJoinVideo)
}
