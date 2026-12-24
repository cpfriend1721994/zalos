// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "media.h"
#include "send_rate.h"
#include "wire/rtcp.h"
#include "wire/srtp.h"

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSet>
#include <QTimer>
#include <QUdpSocket>

#include <bitset>
#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <optional>

namespace zcall {

struct RocTracker {
    std::optional<int64_t> last;
    uint32_t roc{0};
    uint32_t guess(uint16_t seq) const;
    void update(uint16_t seq, uint32_t r);
};

inline constexpr int kMaxTrackedSsrcs = 64;

template <std::size_t N>
class ReplayWindow {
public:
    bool accept(uint64_t index) {
        if (!m_top) {
            m_top = index;
            m_seen.set(0);
            return true;
        }
        if (index > *m_top) {
            const uint64_t shift = index - *m_top;
            m_seen = shift >= N ? std::bitset<N>() : std::bitset<N>(m_seen << static_cast<std::size_t>(shift));
            m_seen.set(0);
            m_top = index;
            return true;
        }
        const uint64_t back = *m_top - index;
        if (back >= N || m_seen.test(static_cast<std::size_t>(back))) return false;
        m_seen.set(static_cast<std::size_t>(back));
        return true;
    }

private:
    std::bitset<N> m_seen;
    std::optional<uint64_t> m_top;
};

template <std::size_t N>
struct RxStream {
    RocTracker roc;
    ReplayWindow<N> replay;
};

template <typename V>
class SsrcTable {
public:
    V* find(uint32_t ssrc) {
        const auto it = m_items.find(ssrc);
        return it == m_items.end() ? nullptr : &it.value();
    }

    V& ensure(uint32_t ssrc) {
        const auto it = m_items.find(ssrc);
        if (it != m_items.end()) return it.value();
        if (m_items.size() >= kMaxTrackedSsrcs && !m_order.empty()) {
            m_items.remove(m_order.front());
            m_order.pop_front();
        }
        m_order.push_back(ssrc);
        return m_items[ssrc];
    }

    void clear() {
        m_items.clear();
        m_order.clear();
    }

    qsizetype size() const { return m_items.size(); }

private:
    QHash<uint32_t, V> m_items;
    std::deque<uint32_t> m_order;
};

QProcessEnvironment audioProcessEnvironment(QProcessEnvironment base, std::optional<bool> noiseSuppression);

class ZrtcMedia : public QObject, public MediaBackend {
    Q_OBJECT

public:
    ZrtcMedia(bool sendUdp, QObject* parent = nullptr);
    ~ZrtcMedia() override;

    void onNegotiated(const NegotiatedParams& params) override;
    void prepare(const QString& role, std::function<void(std::optional<InitReply>)> done) override;
    void start(const QString& role, const QString& rtpSerIp) override;
    void stop() override;
    void setMute(bool on) override;
    void setRecording(bool on) override;
    std::optional<MediaStats> stats() const override;
    bool sendUdp() const override { return m_sendUdpEnabled; }
    double lastRxAt() const override { return m_lastRxAt; }
    bool hasLocalCandidates() const override { return true; }
    QJsonArray localCandidates(const std::optional<QByteArray>& publicAddr) const override;
    void setDevice(const QString& kind, const QString& name) override;
    void setMicVolume(double pct) override;
    void setMicAutoGain(bool on) override;
    void setNoiseSuppression(bool on) override;
    void setSpeaker(bool off) override;
    void sendVideoFrame(const OutVideoFrame& f) override;
    void setGroupCamera(bool on) override;
    void startShare(uint32_t uid) override;
    void stopShare() override;
    void setMemberRenderWidth(uint32_t uid, double width) override;
    void requestPeerKeyFrame(const QString& why, const QJsonValue& src) override;
    const GroupVideoPlan* videoPlan() const override { return m_plan ? &*m_plan : nullptr; }
    std::optional<int> vidAsked(uint32_t uid) const override;
    bool hasVidAsked() const override { return true; }
    QJsonObject paramsConfig() const override { return m_params.config; }
    bool hasParams() const override { return m_hasParams; }
    void setClock(const EngineClock& clock) override { m_clock = clock; }

private:
    using Server = ServerAddr;

    enum class MediaRx { Dropped, Replayed, Accepted };

    struct Inbound {
        uint16_t seq{0};
        uint32_t roc{0};
        uint32_t ssrc{0};
        QByteArray payload;
    };

    double mono() const { return m_clock.monotonic(); }
    double wall() const { return m_clock.wall(); }
    bool fromTrusted(const Server& from) const;
    bool isP2pCandidate(const Server& from) const;
    template <std::size_t N>
    MediaRx acceptRtp(const QByteArray& rtp, const Server& from, SsrcTable<RxStream<N>>& table, Inbound& out, bool indexZero);

    struct Reply {
        Server server;
        uint32_t token{0};
        double rttMs{0};
        std::optional<QByteArray> publicAddr;
        QString hex;
    };
    struct Speak {
        QVector<bool> hist;
        bool on{false};
        double lastLoud{0};
    };
    struct Queued {
        QByteArray pkt;
        Server dst;
    };
    struct Counters {
        uint64_t tx{0};
        uint64_t rx{0};
        uint64_t rxBad{0};
        uint64_t rxSecond{0};
        uint64_t rxP2p{0};
    };

    void resetCounters();
    void initSocket();
    void sendTo(const QByteArray& pkt, const Server& s);
    void onDatagram();
    void onUdp(const QByteArray& msg, const QHostAddress& addr, quint16 port);
    Server peerOf(const QHostAddress& addr, quint16 port);
    void onShareDatagram();
    void sendShare(const QByteArray& pkt);
    void sendShareFrame(const OutVideoFrame& f);
    void drainShare();
    void shareDrainStep();
    void sendShareVidQualConfig();
    void onShareRtcp(const QByteArray& buf);
    QTimer* timer(int ms, bool repeat, std::function<void()> fn);
    void stopTimer(QPointer<QTimer>& slot);
    void clearTimers();

    void initZrtp(const QByteArray& packet, std::function<void(std::optional<InitReply>)> done);
    void initSendAll();
    void initRetry();
    void checkInitProgress();
    void finishInit();
    void prepareGroup(int layoutIndex, std::function<void(std::optional<InitReply>)> done);
    void sendEndCall(const Server& s, uint32_t token);

    void sendRtcp(bool video, const QByteArray& rtcp);
    void sendTwcc();
    void sendRtcpReports();
    void peerRtcp(bool video, const QByteArray& buf);
    void noteAudioLoss(const QByteArray& buf);
    void resendVideo(const QVector<uint16_t>& seqs);
    std::optional<double> downlinkLoss();

    void sendPing();
    void startRingPing();
    void sendRingPing();
    void stopRingPing(bool logSummary);
    void sendStatus();
    void checkNetworkAndAudio();
    void stopP2p(bool notifyPeer = true, const QString& why = QStringLiteral("fallback"));
    void sendChangeAddress(const QString& why = QStringLiteral("network-change"));
    QString localIpSig() const;
    void startAudio();
    void stopAudio(bool wait = false);
    void onAudioStdout();
    void onAudioStderr();
    void sendAudioFrame(const QByteArray& opus, int level);
    void noteAudioTx();
    void noteVideoTx(bool key);
    MediaRx onAudio(const QByteArray& rtp, const Server& from, bool isP2p);
    MediaRx onVideo(const QByteArray& rtp, const Server& from);
    void onVideoRtcp(const QByteArray& buf);
    void onP2p(const QByteArray& msg, const QHostAddress& addr, quint16 port);
    void p2pUp(const Server& from);
    void p2pStart();
    void p2pBindTick();
    void drainVideo();
    QByteArray protectOutRtp(const QByteArray& hdr, const QByteArray& chunk, uint16_t seq, uint32_t ssrc, uint32_t roc);
    void sendVideoNow(const QByteArray& relay, const QByteArray& rtp);
    void drainStep();
    void mediaFailed(const QString& why);
    void sendVidQual();
    void sendVidQualConfig();
    void noteVideoMember(uint32_t ssrc);
    int qualityIdFor(uint32_t uid) const;
    void onGroupControl(const Unwrapped& p);
    void applySendProfile(const SendProfile& p);
    bool groupCameraSend() const;
    void noteSpeaking(uint32_t ssrc, const QByteArray& rtp);

    bool m_sendUdpEnabled{false};
    bool m_hasParams{false};
    bool m_active{false};
    bool m_group{false};
    bool m_muted{false};
    bool m_speakerOff{false};
    bool m_micAutoGain{true};
    std::optional<bool> m_noiseSuppression;
    bool m_plainMedia{false};
    NegotiatedParams m_params;
    std::optional<GroupVideoPlan> m_plan;
    QVector<Server> m_servers;
    std::optional<Server> m_activeServer;
    uint32_t m_serverToken{0};
    std::optional<SrtpKeys> m_srtp;
    std::optional<IndexZeroStreams> m_indexZero;
    bool m_noSeqAudio{false};
    bool m_noSeqVideo{false};
    std::unique_ptr<RtcpFeedback> m_rtcp;
    std::unique_ptr<NackTracker> m_nack;
    RtxBuffer m_vRtx{512, 1000, 64, 40};
    LossEstimate m_audioLoss;
    std::unique_ptr<SendRate> m_sendRate;

    QUdpSocket* m_socket{nullptr};
    QList<QPointer<QTimer>> m_timers;

    struct SharePeer {
        uint32_t uid{0};
        uint32_t token{0};
        int tries{0};
        uint16_t seq{0};
        uint16_t twSeq{1};
        uint16_t layerSeq{0};
        uint32_t ctlSeq{0};
        bool keySent{false};
        uint32_t tsBase{0};
        double start{0};
        int width{0};
        int height{0};
        int frames{0};
        bool draining{false};
        QByteArray init;
        std::deque<QByteArray> queue;
    };
    std::unique_ptr<SharePeer> m_share;
    QUdpSocket* m_shareSocket{nullptr};
    QPointer<QTimer> m_shareInitTimer;
    QPointer<QTimer> m_shareTickTimer;

    QVector<Reply> m_replies;
    QVector<Server> m_refused;
    QSet<QString> m_ended;
    double m_initSentAt{0};
    bool m_initActive{false};
    int m_initTries{0};
    QByteArray m_initPacket;
    QPointer<QTimer> m_initWait;
    std::function<void(std::optional<InitReply>)> m_initDone;

    uint32_t m_seq{0};
    uint32_t m_ts{0};
    uint16_t m_twSeq{1};
    uint32_t m_vSeq{0};
    uint32_t m_vRoc{0};
    uint32_t m_vTsBase{0};
    double m_vStart{0};
    uint32_t m_vLayerSeq{0};
    uint32_t m_ctlSeq{0};
    uint32_t m_roc{0};
    uint32_t m_fwdSeq{1};
    uint64_t m_audioOctets{0};
    bool m_vKeySent{false};
    bool m_groupCameraOn{false};
    bool m_vidCfgLogged{false};
    QSet<uint32_t> m_vidWanted;
    QHash<uint32_t, uint32_t> m_renderWidth;
    QHash<uint32_t, int> m_vidAsked;
    SsrcTable<RxStream<64>> m_audioRx;
    SsrcTable<RxStream<1024>> m_videoRx;
    SsrcTable<int> m_members;
    SsrcTable<Speak> m_speak;
    EngineClock m_clock{systemClock()};
    QHash<uint32_t, double> m_pliAt;
    double m_lastPliAt{0};
    std::deque<Queued> m_vOut;
    bool m_vDraining{false};

    QPointer<QTimer> m_ringPingTimer;
    double m_ringPingSince{0};
    int m_ringPingSent{0};
    int m_ringPingReplies{0};

    Counters m_counters;
    double m_lastRxAt{0};
    double m_lastAudioRxAt{0};
    double m_lastP2pRxAt{0};
    double m_lastRecoveryAt{0};
    int m_relayAudioStreak{0};
    uint32_t m_changeAddrSeq{0};
    QString m_localIpSig;
    double m_lastIpCheckAt{0};
    double m_startedAt{0};
    std::optional<Server> m_p2pPath;
    QHostAddress m_peerAddr;
    quint16 m_peerPort{0};
    Server m_peer;
    bool m_p2pSeen{false};
    uint32_t m_p2pSeq{0};
    double m_p2pBindStart{0};
    QVector<std::pair<Server, uint32_t>> m_p2pCands;

    QProcess* m_audio{nullptr};
    QByteArray m_audioOut;
    QByteArray m_audioErr;
    QString m_mic;
    QString m_speaker;
    int m_micPeak{127};
    double m_micLevelAt{0};
    std::optional<std::pair<double, double>> m_downPrev;
    double m_lastRtcpLogAt{0};
    double m_aTxLast{0};
    uint32_t m_aTxN{0};
    double m_aTxMaxGap{0};
    double m_aTxSince{0};
    double m_vTxLastTx{0};
    double m_vTxSince{0};
    uint32_t m_vTxFrames{0};
    uint32_t m_vTxKeys{0};
    uint64_t m_vTxBytes{0};
    uint32_t m_vTxPkts{0};
    QPointer<QTimer> m_initRetry;
};

}
