#include "zalo_client_internal.h"
#include "network/quick_messages.h"
#include "app_preferences.h"
#include "call/call_bridge.h"
#include "network/zalo_api_client.h"
#include "platform/app_lock.h"
#include "platform/desktop_notifications.h"
#include "platform/sound_engine.h"
#include "platform/sound_preview.h"
#include "platform/ui_state.h"

#include <QDateTime>
#include <QPointer>
#include <QSet>
#include <QTimer>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {
Models::MessageItem callRowAt(qint64 ts) {
    Models::MessageItem row;
    row.setMessageType(Models::MessageType::Call);
    row.ts = ts;
    row.timeStr = QDateTime::fromMSecsSinceEpoch(ts).toString("HH:mm");
    return row;
}

struct CallFacts {
    bool video{false};
    bool missed{false};
    bool outgoing{false};
    int seconds{0};
    QString duration{};
    bool group{false};
};

QVariantMap extraOf(const CallFacts& call) {
    return {{"video", call.video}, {"missed", call.missed}, {"outgoing", call.outgoing}, {"seconds", call.seconds},
            {"duration", call.duration}, {"group", call.group}};
}
}

void ZaloClient::wireCalls(ZaloSession* session) {
    m_calls = new Call::CallBridge(session, this);
    m_calls->setProfileResolver([this](const QString& uid) {
        const Profile p = m_users.value(uid);
        return qMakePair(p.name, p.avatar);
    });
    m_calls->setGroupInfoResolver([this](const QString& convId) {
        const Models::ConversationItem conv = m_conversationModel->conversation(convId);
        return QVariantMap{{QStringLiteral("name"), conv.name},
                           {QStringLiteral("memberAvatars"), m_conversationModel->memberAvatars(convId)},
                           {QStringLiteral("memberCount"), conv.memberCount}};
    });
    m_calls->setQuickReplyPort([this]() { return m_quickMessages ? m_quickMessages->items() : QVariantList{}; },
                               [this](const QString& convId, const QString& text) {
                                   if (!m_conversationModel->contains(convId)) {
                                       emit notice(L("Không tìm thấy cuộc trò chuyện để gửi tin nhắn nhanh.",
                                                     "Couldn't find the conversation to send the quick message to."));
                                       return false;
                                   }
                                   return sendTextTo(convId, isGroupThread(convId), text.trimmed(), {}, {}, {}, {}, 0);
                               });
    connect(m_calls, &Call::CallBridge::quickReplyFailed, this, [this]() {
        emit notice(L("Chưa gửi được tin nhắn nhanh. Cuộc gọi vẫn đang đổ chuông.",
                      "The quick message wasn't sent. The call is still ringing."));
    });
    connect(session, &ZaloSession::voipControlReceived, m_calls, &Call::CallBridge::handleVoipControl);
    connect(m_calls, &Call::CallBridge::stateChanged, this, &ZaloClient::onCallStateChanged);
    connect(m_calls->capture(), &Call::CallCapture::stateChanged, this, &ZaloClient::syncCallTrayState);
    connect(m_calls, &Call::CallBridge::incomingCall, this, [this](const QString& name) {
        notifyIncomingCallDbus(name);
    });
    connect(m_calls, &Call::CallBridge::groupCallStarted, this, &ZaloClient::onGroupCallStarted);
    connect(m_calls, &Call::CallBridge::groupCallIncoming, this, &ZaloClient::onGroupCallIncoming);
    connect(m_calls, &Call::CallBridge::callFinished, this, &ZaloClient::onCallFinished);
    connect(m_calls, &Call::CallBridge::inviteChanged, this, [this]() {
        if (m_ui->groupCallInviting() && m_calls->inviteRoom() < 0) m_ui->closeGroupCallPicker();
    });
}

void ZaloClient::openGroupCallInvite() {
    if (m_calls->inviteRoom() > 0) m_ui->openGroupCallPicker(m_calls->groupConversationId(), true);
}

bool ZaloClient::groupRosterLoaded(const QString& groupId) const {
    const auto it = m_groupRosters.constFind(groupId);
    return it != m_groupRosters.cend() && !it->members.isEmpty();
}

QVariantList ZaloClient::groupCallCandidates(const QString& groupId) {
    const QVariantList members = groupMembers(groupId);
    if (!m_ui->groupCallInviting()) return members;
    const QStringList busy = m_calls->busyInvitees();
    QVariantList free;
    for (const QVariant& item : members) {
        const QVariantMap m = item.toMap();
        if (!m.value(QStringLiteral("isMe")).toBool() && !busy.contains(m.value(QStringLiteral("id")).toString())) free.append(item);
    }
    return free;
}

void ZaloClient::submitGroupCallPicker(const QStringList& memberIds) {
    const QString groupId = m_ui->groupCallPickerId();
    if (groupId.isEmpty()) return;
    if (m_ui->groupCallInviting()) {
        const QSet<QString> wanted(memberIds.cbegin(), memberIds.cend());
        QVariantList chosen;
        const QVariantList candidates = groupCallCandidates(groupId);
        for (const QVariant& item : candidates)
            if (wanted.contains(item.toMap().value(QStringLiteral("id")).toString())) chosen.append(item);
        if (chosen.isEmpty()) {
            emit notice(L("Những người này đã có trong cuộc gọi.", "These people are already in the call."));
            return;
        }
        m_calls->inviteToGroupCall(chosen);
    } else {
        startGroupCallWith(groupId, memberIds);
    }
    m_ui->closeGroupCallPicker();
}

void ZaloClient::onCallStateChanged() {
    if (m_settings->chatBackgroundMode() == QLatin1String("avatar") && !m_calls->peerAvatar().isEmpty()) requestFullAvatar(m_calls->peerUid());
    emit callBackgroundAvatarChanged();
    const QString phase = m_calls->phase();
    m_appLock->setCallActive(!phase.isEmpty() && phase != QLatin1String("ended"));
    const QString prevPhase = m_lastCallPhase;
    m_lastCallPhase = phase;
    const bool startRinging = phase != prevPhase || !m_sound->isPlaying();
    const QString ring = m_calls->ringKind();
    if (ring == QLatin1String("ringtone")) {
        if (startRinging) m_sound->play("ringtone", m_settings->selectedRingtone(), true);
        if (prevPhase != "incoming" && !m_windowVisible) emit windowActivationRequested(QString());
    } else if (ring == QLatin1String("ringback")) {
        if (startRinging) m_sound->play("ringback", m_settings->selectedRingback(), true);
    } else {
        if (m_sound->isPlaying() && !m_soundPreview->playing()) m_sound->stop();
        if (phase == "ended" && !prevPhase.isEmpty() && prevPhase != "ended" && prevPhase != "incoming"
            && m_settings->notifySound()) {
            m_sound->play("notification", "call_end", false);
        }
    }
    if (phase != "incoming") m_notifications->close(QStringLiteral("call"));
    syncCallTrayState();
}

void ZaloClient::postCallRow(const QString& convId, const Models::MessageItem& row, const QString& prefix, bool save) {
    mergeCachedThreadAsync(convId);
    touchResidentThread(convId);
    m_messageModel->mergeMessages(convId, {row});
    if (save && m_offlineStore) m_offlineStore->saveMessage(convId, row, {}, true);
    m_conversationModel->recordMessage(convId, "[" + row.text + "]", prefix, row.ts, false);
}

void ZaloClient::onGroupCallStarted(const QString& groupId, bool isVideo) {
    if (groupId.isEmpty()) return;
    Models::MessageItem row = callRowAt(QDateTime::currentMSecsSinceEpoch());
    row.id = QStringLiteral("gcall-start-%1-%2").arg(row.ts).arg(qHash(groupId), 0, 16);
    row.isMine = true;
    row.senderId = m_myUid.isEmpty() ? QStringLiteral("0") : m_myUid;
    row.senderName = L("Tôi", "Me");
    row.text = L("Cuộc gọi nhóm đi", "Outgoing group call");
    row.setExtra(extraOf({.video = isVideo, .outgoing = true, .group = true}));
    postCallRow(groupId, row, L("Bạn: ", "You: "), true);
}

void ZaloClient::postIncomingGroupCall(const QString& convId, const QString& callId, const QString& callerId, qint64 ts) {
    const QString callerName = callerId.isEmpty() ? QString() : displayNameOf(callerId);
    Models::MessageItem row = callRowAt(ts);
    row.id = QStringLiteral("gcall-in-%1").arg(callId);
    row.isMine = false;
    row.senderId = callerId;
    row.senderName = callerName;
    row.senderAvatar = callerId.isEmpty() ? QString() : avatarOf(callerId);
    row.text = L("Cuộc gọi nhóm đến", "Incoming group call");
    row.setExtra(extraOf({.group = true}));
    if (!callerId.isEmpty() && callerId != m_myUid && callerName.isEmpty()) {
        m_pendingUserLookups.insert(callerId);
        if (m_isLoggedIn) m_userLookupTimer->start();
    }
    postCallRow(convId, row, callerName.isEmpty() ? QString() : callerName + ": ", true);
}

void ZaloClient::onGroupCallIncoming(const QString& convId, const QString& callId, const QString& rawCallerId) {
    if (convId.isEmpty() || callId.isEmpty()) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (rawCallerId.isEmpty() || !m_apiClient || !m_apiClient->session()) {
        postIncomingGroupCall(convId, callId, rawCallerId, now);
        return;
    }
    const quint64 gen = m_accountLoadGen;
    m_apiClient->session()->fetchNoisedIds({rawCallerId}, {}, [this, convId, callId, now, rawCallerId, gen](bool ok, const QJsonValue& data, const QString&, int) {
        if (gen != m_accountLoadGen) return;
        QString uid;
        if (ok) {
            const QJsonValue fids = data.toObject().value(QStringLiteral("fids"));
            if (fids.isArray() && !fids.toArray().isEmpty()) uid = fids.toArray().at(0).toVariant().toString();
            else if (fids.isObject()) uid = fids.toObject().value(rawCallerId).toVariant().toString();
        }
        if (uid == QLatin1String("0")) uid.clear();
        postIncomingGroupCall(convId, callId, uid.isEmpty() ? rawCallerId : uid, now);
    });
}

QString ZaloClient::finishedCallText(bool isVideo, bool outgoing, bool missed) const {
    if (missed && outgoing) {
        return isVideo ? L("Cuộc gọi video đi đã hủy", "Canceled outgoing video call")
                       : L("Cuộc gọi thoại đi đã hủy", "Canceled outgoing voice call");
    }
    if (missed) return isVideo ? L("Cuộc gọi video nhỡ", "Missed video call") : L("Cuộc gọi thoại nhỡ", "Missed voice call");
    if (outgoing) return isVideo ? L("Cuộc gọi video đi", "Outgoing video call") : L("Cuộc gọi thoại đi", "Outgoing voice call");
    return isVideo ? L("Cuộc gọi video đến", "Incoming video call") : L("Cuộc gọi thoại đến", "Incoming voice call");
}

void ZaloClient::postFinishedCall(const QString& convId, bool outgoing, int seconds, bool isVideo, bool groupCall) {
    Models::MessageItem row = callRowAt(QDateTime::currentMSecsSinceEpoch());
    row.id = groupCall ? QStringLiteral("gcall-%1-%2").arg(row.ts).arg(qHash(convId), 0, 16)
                       : QStringLiteral("local-call-%1").arg(row.ts);
    row.isMine = outgoing;
    row.senderName = outgoing ? L("Tôi", "Me") : displayNameOf(convId);
    if (groupCall) {
        row.setMessageType(Models::MessageType::System);
        row.senderId = QStringLiteral("system");
        row.text = L("Cuộc gọi nhóm đã kết thúc", "Group call ended");
    } else {
        const bool missed = seconds <= 0;
        QString duration;
        if (!missed) {
            duration = seconds >= 60 ? L("%1 phút %2 giây", "%1 min %2 s").arg(seconds / 60).arg(seconds % 60)
                                     : L("%1 giây", "%1 s").arg(seconds);
        }
        row.senderId = outgoing ? (m_myUid.isEmpty() ? QStringLiteral("0") : m_myUid) : convId;
        row.text = finishedCallText(isVideo, outgoing, missed);
        row.setExtra(extraOf({.video = isVideo, .missed = missed, .outgoing = outgoing, .seconds = seconds,
                             .duration = duration, .group = isGroupThread(convId)}));
    }
    const QString theirPrefix = row.senderName.isEmpty() ? QString() : row.senderName + ": ";
    postCallRow(convId, row, outgoing ? L("Bạn: ", "You: ") : theirPrefix, groupCall);
}

void ZaloClient::onCallFinished(const QString& peerId, bool outgoing, int seconds, bool isVideo, bool groupCall) {
    if (groupCall && peerId.isEmpty()) return;
    const QString targetId = peerId.isEmpty() ? m_currentConvId : peerId;
    const bool isGroup = groupCall || (!targetId.isEmpty() && isGroupThread(targetId));
    if (!targetId.isEmpty()) postFinishedCall(targetId, outgoing, seconds, isVideo, groupCall);
    if (!m_isLoggedIn || !m_apiClient || !m_apiClient->session()) return;
    QTimer::singleShot(800, this, [this, isGroup]() {
        if (!m_isLoggedIn || !m_apiClient || !m_apiClient->session()) return;
        if (m_apiClient->session()->isRealtimeConnected()) m_apiClient->session()->requestOldMessages(isGroup, QString());
    });
}

}
