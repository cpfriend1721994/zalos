pragma ComponentBehavior: Bound
import Zalos

VoiceCardItem {
    id: card
    required property MessageExtraView extra
    required property string href
    required property string msgId

    playing: ZaloClient.voicePlayback.playingVoiceId === card.msgId
    paused: card.playing && ZaloClient.voicePlayback.voicePaused
    progress: card.playing ? ZaloClient.voicePlayback.voiceProgress : 0
    playedMs: card.playing ? ZaloClient.voicePlayback.voiceDuration : 0
    rate: ZaloClient.voicePlayback.voicePlaybackRate
    lengthMs: card.extra.voiceDurationMs
    transcribable: ZaloClient.voiceTranscriber.available && ZaloClient.voiceTranscriber.acceptsUrl(card.href)
    onToggleRequested: ZaloClient.voicePlayback.toggleVoice(card.msgId, card.href)
    onSeekRequested: function(position: real): void { ZaloClient.voicePlayback.seekVoiceTo(position); }
    onRateRequested: function(rate: real): void { ZaloClient.voicePlayback.setVoicePlaybackRate(rate); }
    onTranscribeRequested: {
        if (card.transcribed) ZaloClient.voiceTranscriber.hide(card.msgId);
        else ZaloClient.voiceTranscriber.transcribe(card.msgId, card.href);
    }
}
