// SPDX-License-Identifier: BSD-3-Clause
#include "zrtc_media.h"
#include "zrtc_media_internal.h"

#include "js.h"
#include "log.h"
#include "wire/bytes.h"
#include "wire/rtp.h"
#include "wire/video.h"

#include <QRandomGenerator>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace zcall {

using namespace media_internal;

void ZrtcMedia::setGroupCamera(bool on) { m_groupCameraOn = on; }

void ZrtcMedia::startShare(uint32_t uid) {
    if (!m_group || !m_sendUdpEnabled || !m_active || !m_activeServer || uid == 0) return;
    if (m_share && m_share->uid == uid) return;
    stopShare();
    m_share = std::make_unique<SharePeer>();
    m_share->uid = uid;
    m_share->seq = uint16_t(QRandomGenerator::global()->bounded(0x8000u));
    m_share->tsBase = QRandomGenerator::global()->bounded(0x7fffffffu);
    m_share->init = buildShareInitZrtpPacket(uid, m_params.sessId.toUtf8());
    m_shareSocket = new QUdpSocket(this);
    m_shareSocket->bind(QHostAddress::AnyIPv4, 0);
    connect(m_shareSocket, &QUdpSocket::readyRead, this, &ZrtcMedia::onShareDatagram);
    zlog(QStringLiteral("media: share peer %1: InitZRTP to the call's server").arg(uid));
    m_share->tries = 1;
    sendShare(m_share->init);
    m_shareInitTimer = timer(kInitRetryMs, true, [this] {
        if (!m_share || m_share->token) {
            stopTimer(m_shareInitTimer);
            return;
        }
        if (m_share->tries >= kInitTries) {
            zlog(QStringLiteral("media: share peer: no answer to InitZRTP"));
            stopTimer(m_shareInitTimer);
            return;
        }
        ++m_share->tries;
        sendShare(m_share->init);
    });
}

void ZrtcMedia::stopShare() {
    if (!m_share) return;
    stopTimer(m_shareInitTimer);
    stopTimer(m_shareTickTimer);
    if (m_shareDrainTimer) m_shareDrainTimer->stop();
    zlog(QStringLiteral("media: share peer %1 stopped, %2 frame(s) sent").arg(m_share->uid).arg(m_share->frames));
    m_share.reset();
    if (m_shareSocket) {
        QUdpSocket* sock = m_shareSocket;
        m_shareSocket = nullptr;
        QTimer::singleShot(100, sock, [sock] { sock->deleteLater(); });
    }
}

void ZrtcMedia::sendShare(const QByteArray& pkt) {
    if (!m_shareSocket || !m_activeServer || m_activeServer->host.isEmpty()) return;
    m_shareSocket->writeDatagram(pkt, QHostAddress(m_activeServer->host), m_activeServer->port);
}

void ZrtcMedia::onShareDatagram() {
    while (m_shareSocket && m_shareSocket->hasPendingDatagrams()) {
        const qint64 pending = m_shareSocket->pendingDatagramSize();
        if (pending < 0) break;
        if (m_shareRxScratch.size() < pending) m_shareRxScratch.resize(int(pending));
        const qint64 n = m_shareSocket->readDatagram(m_shareRxScratch.data(), pending);
        if (n <= 0 || !m_share) continue;
        m_shareRxScratch.resize(int(n));
        if (u8at(m_shareRxScratch, 0) == MsgType::VideoFec && m_shareRxScratch.size() > 5) {
            onShareRtcp(m_shareRxScratch.mid(5));
            continue;
        }
        const auto p = unwrapPacket(m_shareRxScratch);
        if (!p || p->msgType != MsgType::ServerReply) continue;
        if (p->cmd != Cmd::InitCallCaller && p->cmd != Cmd::InitCallCallee) continue;
        if (m_share->token) continue;
        if (p->res.value_or(1) != 0 || !p->serverToken || *p->serverToken == 0) {
            zlog(QStringLiteral("media: share peer InitZRTP refused, res %1").arg(p->res.value_or(0)));
            continue;
        }
        m_share->token = *p->serverToken;
        m_share->start = mono();
        stopTimer(m_shareInitTimer);
        zlog(QStringLiteral("media: share peer %1 accepted").arg(m_share->uid));
        auto tick = [this] {
            if (!m_share || !m_share->token) return;
            sendShare(buildShareZaviPingPacket(m_share->uid, m_share->token, m_params.sessId.toUtf8()));
            sendShareVidQualConfig();
        };
        tick();
        m_shareTickTimer = timer(groupPingMs(), true, tick);
        if (m_listener) m_listener->mediaKeyframe(QStringLiteral("share"));
    }
}

void ZrtcMedia::onShareRtcp(const QByteArray& buf) {
    for (int o = 0; m_share && o + 12 <= buf.size();) {
        if ((u8at(buf, o) >> 6) != 2) return;
        const int len = (int(rd16be(buf, o + 2)) + 1) * 4;
        const int fmt = u8at(buf, o) & 0x1f;
        if (u8at(buf, o + 1) == 206 && (fmt == 1 || (fmt == 4 && o + 16 <= buf.size()))) {
            const uint32_t target = fmt == 1 ? rd32be(buf, o + 8) : rd32be(buf, o + 12);
            if (target == m_share->uid && m_listener) m_listener->mediaKeyframe(QStringLiteral("share-pli"));
        }
        o += len;
    }
}

void ZrtcMedia::sendShareVidQualConfig() {
    if (!m_share || !m_share->token || m_share->width <= 0 || m_share->height <= 0) return;
    const double cfg = js::number(m_params.config.value(QStringLiteral("maxShrScreenBr")));
    const uint32_t kbps = std::isfinite(cfg) && cfg > 0 ? uint32_t(std::trunc(cfg)) : 1500;
    sendShare(buildGroupVidQualConfig(m_share->uid, m_share->token, m_share->ctlSeq++,
                                      {VidLayer{0, kbps, uint32_t(m_share->width), uint32_t(m_share->height)}}));
}

QByteArray ZrtcMedia::protectOutRtp(const QByteArray& hdr, const QByteArray& chunk, uint16_t seq, uint32_t ssrc, uint32_t roc) {
    if (m_plainMedia || !m_srtp) return hdr + chunk;
    if (m_noSeqVideo) return m_indexZero->protect(hdr, chunk, ssrc);
    return protectRtp(hdr, chunk, *m_srtp, seq, ssrc, roc);
}

void ZrtcMedia::sendVideoNow(const QByteArray& relay, const QByteArray& rtp) {
    sendTo(relay, *m_activeServer);
    if (m_p2pPath) sendTo(wrapP2pVideo(m_params.role == QLatin1String("callee"), u32mod(m_params.callId), rtp), *m_p2pPath);
}

void ZrtcMedia::sendShareFrame(const OutVideoFrame& f) {
    if (!m_share || !m_share->token) return;
    if (f.w > 0 && f.h > 0 && (f.w != m_share->width || f.h != m_share->height)) {
        m_share->width = f.w;
        m_share->height = f.h;
        sendShareVidQualConfig();
    }
    if (!f.key && !m_share->keySent) {
        if (m_listener) m_listener->mediaKeyframe(QStringLiteral("share-start"));
        return;
    }
    if (f.key) m_share->keySent = true;
    const uint32_t ts = m_share->tsBase + u32mod(std::floor(mono() - m_share->start) * 90.0);
    const SfuExt sfu = m_plan && m_plan->hasSfu ? SfuExt{m_plan->sfuId, m_plan->sfuLong} : SfuExt{12, false};
    const QVector<QByteArray> chunks = packetizeFrame(f.data);
    if (!m_share->queue.empty() && m_share->queue.size() + std::size_t(chunks.size()) > kMaxShareQueue) {
        m_share->keySent = false;
        if (m_listener) m_listener->mediaKeyframe(QStringLiteral("share-backlog"));
        return;
    }
    const double captureMs = wall();
    for (int i = 0; i < chunks.size(); ++i) {
        RtpHeaderArgs a;
        a.seq = m_share->seq;
        a.ts = ts;
        a.ssrc = m_share->uid;
        a.twSeq = m_share->twSeq;
        a.marker = i == chunks.size() - 1;
        a.pt = f.key ? kKeyPt : kDeltaPt;
        m_share->layerSeq = uint16_t(m_share->layerSeq + 1);
        a.layerSeq = m_share->layerSeq;
        a.captureMs = captureMs;
        a.sendMs = wall();
        const QByteArray hdr = buildGroupVideoRtpHeader(a, sfu);
        const QByteArray rtp = protectOutRtp(hdr, chunks[i], m_share->seq, m_share->uid, 0);
        m_share->queue.push_back(wrapMediaPacket(MsgType::VideoRtp, m_share->token, rtp));
        m_share->seq = uint16_t(m_share->seq + 1);
        m_share->twSeq = uint16_t(m_share->twSeq + 1);
    }
    drainShare();
    if (++m_share->frames == 1) {
        zlog(QStringLiteral("media: share peer first frame (%1, %2x%3, %4 packet(s))")
                 .arg(f.key ? QStringLiteral("key") : QStringLiteral("delta")).arg(f.w).arg(f.h).arg(chunks.size()));
    }
}

void ZrtcMedia::drainShare() {
    if (!m_share || m_share->draining) return;
    m_share->draining = true;
    shareDrainStep();
}

void ZrtcMedia::shareDrainStep() {
    if (!m_share) return;
    for (int i = 0; i < kShareBurst && !m_share->queue.empty(); ++i) {
        const QByteArray pkt = std::move(m_share->queue.front());
        m_share->queue.pop_front();
        sendShare(pkt);
        if (!m_share) return;
    }
    if (m_share->queue.empty()) {
        m_share->draining = false;
        return;
    }
    if (!m_shareDrainTimer) {
        m_shareDrainTimer = new QTimer(this);
        m_shareDrainTimer->setSingleShot(true);
        m_shareDrainTimer->setInterval(1);
        connect(m_shareDrainTimer, &QTimer::timeout, this, &ZrtcMedia::shareDrainStep);
    }
    m_shareDrainTimer->start();
}

bool ZrtcMedia::groupCameraSend() const {
    return m_group && (m_plainMedia || m_srtp) && !envIs("ZCALL_GROUP_CAMERA", "0");
}

void ZrtcMedia::applySendProfile(const SendProfile& p) {
    if (m_group && m_plan) {
        const int kbps = int(std::lround(p.bitrate / 1000.0));
        m_plan->encode = EncodeProfile{p.width, p.height, int(p.fps), int64_t(p.bitrate), int64_t(m_plan->encode.keyMs)};
        m_plan->send = {VidLayer{0, uint32_t(kbps), uint32_t(p.width), uint32_t(p.height)}};
        m_vidCfgLogged = false;
        if (m_active && m_activeServer) sendVidQualConfig();
    }
    if (m_listener) m_listener->mediaSendProfile(p);
}

void ZrtcMedia::sendVideoFrame(const OutVideoFrame& f) {
    const bool groupCam = groupCameraSend();
    if (m_group && f.screen) {
        sendShareFrame(f);
        return;
    }
    if (!m_active || !m_activeServer || !m_startedAt) return;
    if (!m_srtp && !groupCam) return;
    if (!f.key && !m_vKeySent) {
        if (m_listener) m_listener->mediaKeyframe(QStringLiteral("start"));
        return;
    }
    if (f.key) m_vKeySent = true;
    const uint32_t ssrc = u32mod(m_params.localUid);
    const double now = mono();
    if (!m_vStart) m_vStart = now;
    const uint32_t ts = m_vTsBase + u32mod(std::floor(now - m_vStart) * 90.0);
    const QVector<QByteArray> chunks = packetizeFrame(f.data);
    const bool sfuOn = groupCam && m_plan && m_plan->hasSfu;
    const SfuExt sfu{m_plan ? m_plan->sfuId : 14, m_plan ? m_plan->sfuLong : true};
    const double captureMs = wall();
    const bool callee = m_params.role == QLatin1String("callee");
    const uint32_t callId = u32mod(m_params.callId);
    for (int i = 0; i < chunks.size(); ++i) {
        RtpHeaderArgs a;
        a.seq = uint16_t(m_vSeq);
        a.ts = ts;
        a.ssrc = ssrc;
        a.twSeq = m_twSeq;
        a.marker = i == chunks.size() - 1;
        a.pt = f.key ? kKeyPt : kDeltaPt;
        if (sfuOn) {
            m_vLayerSeq = (m_vLayerSeq + 1) & 0xffff;
            a.layerSeq = uint16_t(m_vLayerSeq);
        }
        a.captureMs = captureMs;
        a.sendMs = wall();
        const QByteArray hdr = sfuOn ? buildGroupVideoRtpHeader(a, sfu) : buildAudioRtpHeader(a);
        const QByteArray rtp = protectOutRtp(hdr, chunks[i], uint16_t(m_vSeq), ssrc, m_vRoc);
        m_vRtx.push(uint16_t(m_vSeq), now, rtp);
        const QByteArray relay = wrapMediaPacket(MsgType::VideoRtp, m_serverToken, rtp);
        if (chunks.size() > kVideoBurst || !m_vOut.empty()) {
            if (m_vOut.size() < kMaxVOutQueue) {
                m_vOut.push_back(Queued{relay, *m_activeServer});
                if (m_p2pPath && m_vOut.size() < kMaxVOutQueue) {
                    m_vOut.push_back(Queued{wrapP2pVideo(callee, callId, rtp), *m_p2pPath});
                }
            }
        } else {
            sendVideoNow(relay, rtp);
        }
        m_vTxBytes += uint64_t(rtp.size());
        m_vTxPkts++;
        if (groupCam) m_vTxLastTx = mono();
        if (m_sendRate) m_sendRate->onSent(m_twSeq);
        m_vSeq = (m_vSeq + 1) & 0xffff;
        if (m_vSeq == 0) m_vRoc++;
        m_twSeq = uint16_t(m_twSeq + 1);
    }
    if (!m_vOut.empty()) drainVideo();
    noteVideoTx(f.key);
}

void ZrtcMedia::drainVideo() {
    if (m_vDraining) return;
    m_vDraining = true;
    drainStep();
}

void ZrtcMedia::drainStep() {
    if (!m_active) {
        m_vOut.clear();
        m_vDraining = false;
        return;
    }
    for (int n = 0; n < kVideoBurst * 2 && !m_vOut.empty(); ++n) {
        const Queued q = std::move(m_vOut.front());
        m_vOut.pop_front();
        sendTo(q.pkt, q.dst);
    }
    if (!m_vOut.empty()) {
        if (!m_vDrainTimer) {
            m_vDrainTimer = new QTimer(this);
            m_vDrainTimer->setSingleShot(true);
            m_vDrainTimer->setInterval(1);
            connect(m_vDrainTimer, &QTimer::timeout, this, &ZrtcMedia::drainStep);
        }
        m_vDrainTimer->start();
    } else {
        m_vDraining = false;
    }
}

void ZrtcMedia::noteVideoTx(bool key) {
    const double now = mono();
    m_vTxFrames++;
    if (key) m_vTxKeys++;
    m_vTxLastTx = now;
    if (!m_vTxSince) m_vTxSince = now;
    if (now - m_vTxSince < kVideoTxLogMs) return;
    const double sec = (now - m_vTxSince) / 1000.0;
    zlog(QStringLiteral("video tx: %1 fps, %2 kbps, %3 key, %4 pkts%5")
             .arg(js::toFixed1(m_vTxFrames / sec))
             .arg(std::round(m_vTxBytes * 8 / sec / 1000))
             .arg(m_vTxKeys)
             .arg(m_vTxPkts)
             .arg(m_sendRate ? QStringLiteral(", rung %1").arg(js::string(m_sendRate->profile().rung)) : QString()));
    m_vTxFrames = 0;
    m_vTxKeys = 0;
    m_vTxBytes = 0;
    m_vTxPkts = 0;
    m_vTxSince = now;
}

}
