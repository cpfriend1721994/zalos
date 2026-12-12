// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include <QJsonObject>
#include <QString>

namespace zcall::signalling {

enum class PeerAct { Unknown, HoldRequest, UnholdRequest, VideoRequest, VideoAccepted };

inline PeerAct classifyPeerAct(const QString& act) {
    if (act == QLatin1String("holdreq")) return PeerAct::HoldRequest;
    if (act == QLatin1String("unholdreq")) return PeerAct::UnholdRequest;
    if (act == QLatin1String("requestaudio2video") || act == QLatin1String("req_audio2video")
        || act == QLatin1String("audio2video") || act == QLatin1String("switch_video")
        || act == QLatin1String("change_call_type")) {
        return PeerAct::VideoRequest;
    }
    if (act == QLatin1String("accept_audio2video") || act == QLatin1String("resp_audio2video")) return PeerAct::VideoAccepted;
    return PeerAct::Unknown;
}

inline QJsonObject holdPayload(const QString& peerId, double callId) {
    return QJsonObject{{"toId", peerId}, {"callId", callId}};
}

inline QJsonObject peerCallPayload(double callId, const QString& peerId, int status) {
    return QJsonObject{{"callId", callId}, {"calleeId", peerId}, {"toId", peerId}, {"uidTo", peerId}, {"status", status}};
}

inline QJsonObject groupJoinPayload(double userId, double callId, double hostCall, bool muted, bool cameraOn) {
    return QJsonObject{{"userId", userId},
                       {"callId", callId},
                       {"hostCall", hostCall},
                       {"status", 1},
                       {"srcJoinCall", 1},
                       {"audioState", muted ? 1 : 0},
                       {"videoState", cameraOn ? 0 : 1},
                       {"data", QString()}};
}

inline bool peerEndApplies(double activeCallId, double eventCallId) {
    return activeCallId != 0 && eventCallId == activeCallId;
}

}
