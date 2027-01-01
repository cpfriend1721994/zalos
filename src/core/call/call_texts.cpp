#include "call_texts.h"

#include "call_bridge.h"

#include <QDateTime>

#include <cmath>

namespace Zalos::Core::Call {

namespace {

struct StatusRow {
    const char* code;
    const char* vi;
    const char* en;
};

constexpr StatusRow kStatusRows[] = {
    {"ringing", "Đang đổ chuông...", "Ringing..."},
    {"groupRinging", "Đang đổ chuông...", "Ringing..."},
    {"endedWithDuration", "Cuộc gọi đã kết thúc · %1", "Call ended · %1"},
    {"disconnected", "Mất kết nối với bộ gọi điện", "Lost connection to the call engine"},
    {"recipientUnreachable", "Người nhận không liên lạc được", "The recipient can't be reached"},
    {"recipientNoAnswer", "Người nhận không trả lời", "No answer"},
    {"memberNoAnswer", "%1 không trả lời", "%1 did not answer"},
    {"memberDeclined", "%1 đã từ chối", "%1 declined"},
    {"memberBusy", "%1 đang bận", "%1 is busy"},
    {"memberNotJoined", "%1 không tham gia cuộc gọi", "%1 did not join the call"},
    {"groupInviteFailed", "Chưa mời được %1. Thử lại sau.", "Couldn't invite %1. Try again later."},
    {"groupFull", "Cuộc gọi đã đủ người", "The call is full"},
    {"recipientDeclined", "Người nhận đã từ chối cuộc gọi", "The recipient declined the call"},
    {"callFailed", "Không gọi được", "Couldn't place the call"},
    {"serverUnreachable", "Không kết nối được máy chủ cuộc gọi", "Couldn't reach the call server"},
    {"groupUnsupported", "Gọi nhóm chưa được hỗ trợ trên Linux", "Group calls aren't supported on Linux yet"},
    {"groupCallIgnored", "Đã bỏ qua cuộc gọi nhóm", "Group call ignored"},
    {"groupCallFailed", "Không gọi được nhóm", "Couldn't start the group call"},
    {"groupCallFailedReason", "Không gọi được nhóm. Kiểm tra kết nối mạng rồi thử lại.",
     "Couldn't start the group call. Check your connection and try again."},
    {"groupJoinRejected", "Không vào được cuộc gọi nhóm (máy chủ từ chối)",
     "Couldn't join the group call (refused by the server)"},
    {"groupJoinFailed", "Không vào được cuộc gọi nhóm. Kiểm tra kết nối mạng rồi thử lại.",
     "Couldn't join the group call. Check your connection and try again."},
    {"groupJoinBusy", "Bạn đang trong một cuộc gọi khác", "You're already in another call"},
    {"holdFailed", "Không giữ máy được. Thử lại sau.", "Couldn't put the call on hold. Try again later."},
    {"resumeFailed", "Không tiếp tục được cuộc gọi. Thử lại sau.", "Couldn't resume the call. Try again later."},
    {"videoUpgradeFailed", "Không chuyển được sang video", "Couldn't switch the call to video"},
    {"groupDeclined", "Đã từ chối cuộc gọi nhóm", "Group call declined"},
    {"groupKicked", "Bạn đã bị mời ra khỏi cuộc gọi", "You were removed from the call"},
    {"groupNoAnswer", "Không ai trả lời", "Nobody answered"},
    {"groupCancelled", "Đã hủy cuộc gọi nhóm", "Group call cancelled"},
    {"groupWaitingOthers", "Đang chờ người khác...", "Waiting for others..."},
    {"groupParticipants", "%1 người: Bạn, %2", "%1 people: You, %2"},
    {"incomingGroupInvite", "%1 mời bạn vào cuộc gọi nhóm", "%1 invited you to a group call"},
    {"incomingGroupUnsupported", "%1 đang gọi nhóm. Zalos không vào được cuộc gọi này, hãy nghe trên điện thoại.",
     "%1 is calling the group. Zalos can't join this call, so please answer on your phone."},
    {"audioMicSpeakerFailed", "Không mở được micro và loa. Hãy kiểm tra thiết bị âm thanh trong cài đặt hệ thống.",
     "Couldn't open the microphone and speaker. Check the sound devices in your system settings."},
    {"audioMicFailed", "Không mở được micro, người kia không nghe thấy bạn. Hãy kiểm tra micro trong cài đặt hệ thống.",
     "Couldn't open the microphone, so the other person can't hear you. Check the microphone in your system settings."},
    {"audioSpeakerFailed", "Không phát được âm thanh ra loa. Hãy kiểm tra loa trong cài đặt hệ thống.",
     "Couldn't play sound on the speaker. Check the speaker in your system settings."},
    {"screen_capture_unavailable", "Máy này chưa chia sẻ được màn hình, nên không có gì được chia sẻ.",
     "Screen sharing isn't available on this computer, so nothing is shared."},
};

QString pick(bool english, const char* vi, const char* en) {
    return QString::fromUtf8(english ? en : vi);
}

QString clockText(double seconds) {
    const qint64 total = std::isfinite(seconds) && seconds > 0 ? qint64(std::floor(seconds)) : 0;
    return QStringLiteral("%1:%2").arg(total / 60, 2, 10, QLatin1Char('0')).arg(total % 60, 2, 10, QLatin1Char('0'));
}

QString participantNames(const QStringList& names, bool english) {
    QStringList parts;
    parts.reserve(names.size());
    for (const QString& name : names) parts.append(name.isEmpty() ? pick(english, "Thành viên", "Participant") : name);
    return parts.join(QStringLiteral(", "));
}

}

QString callStatusText(const CallNotice& notice, bool english) {
    QString text;
    for (const StatusRow& row : kStatusRows) {
        if (notice.code != QLatin1String(row.code)) continue;
        text = pick(english, row.vi, row.en);
        break;
    }
    if (!text.contains(QLatin1String("%1"))) return text;
    if (notice.code == QLatin1String("groupParticipants")) return text.arg(notice.count).arg(participantNames(notice.names, english));
    if (notice.code == QLatin1String("endedWithDuration")) return text.arg(clockText(notice.duration));
    if (!notice.inviter.isEmpty()) return text.arg(notice.inviter);
    if (notice.code == QLatin1String("groupInviteFailed")) return text.arg(pick(english, "thành viên này", "this member"));
    return text.arg(notice.code.startsWith(QLatin1String("member")) ? pick(english, "Một thành viên", "A member")
                                                                    : pick(english, "Ai đó", "Someone"));
}

QString callPhaseText(const QString& phase, bool video, bool group, const CallNotice& status, bool english) {
    if (phase == QLatin1String("connected") && !group) return {};
    const QString label = callStatusText(status, english);
    if (!label.isEmpty()) return label;
    if (phase == QLatin1String("outgoing")) {
        if (group) return video ? pick(english, "Đang gọi video nhóm...", "Calling group video...") : pick(english, "Đang gọi nhóm...", "Calling group...");
        return video ? pick(english, "Đang gọi video...", "Calling video...") : pick(english, "Đang gọi...", "Calling...");
    }
    if (phase == QLatin1String("incoming")) {
        if (group) return video ? pick(english, "Cuộc gọi video nhóm đến", "Incoming group video call") : pick(english, "Cuộc gọi nhóm đến", "Incoming group call");
        return video ? pick(english, "Cuộc gọi video đến", "Incoming video call") : pick(english, "Cuộc gọi thoại đến", "Incoming audio call");
    }
    if (phase == QLatin1String("connecting"))
        return video ? pick(english, "Đang kết nối video...", "Connecting video...") : pick(english, "Đang kết nối...", "Connecting...");
    if (phase == QLatin1String("ended")) {
        if (group) return pick(english, "Cuộc gọi nhóm đã kết thúc", "Group call ended");
        return video ? pick(english, "Cuộc gọi video đã kết thúc", "Video call ended") : pick(english, "Cuộc gọi đã kết thúc", "Call ended");
    }
    return {};
}

QString callNoticeText(const QString& phase, const CallNotice& notice, bool english) {
    return phase == QLatin1String("ended") ? QString() : callStatusText(notice, english);
}

QString callVideoNoteText(const CallVideoTrouble& trouble, bool english) {
    if (!trouble.videoCall && !trouble.sharing && trouble.error.isEmpty()) return {};
    if (trouble.codecMissing)
        return pick(english,
                    "Máy chưa có OpenH264 nên không gửi và xem được hình. Cài gói openh264 (Fedora) hoặc libopenh264 (Ubuntu/Debian) rồi mở lại Zalos. Cuộc gọi này chỉ có âm thanh.",
                    "OpenH264 is not installed, so no pictures are sent or shown. Install openh264 (Fedora) or libopenh264 (Ubuntu/Debian) and restart Zalos. This call is audio only.");
    const bool cameraMissing = trouble.error == QLatin1String("no_camera");
    if (trouble.error == QLatin1String("no_screen"))
        return pick(english, "Không tìm thấy màn hình để chia sẻ.", "No screen found to share.");
    if (trouble.videoCall && (cameraMissing || trouble.noCamera))
        return pick(english, "Không tìm thấy camera: người kia chỉ nghe thấy tiếng.", "No camera found: the other person only hears you.");
    if (trouble.error == QLatin1String("screen_capture_unavailable"))
        return callStatusText({trouble.error, {}, 0, 0, {}}, english);
    if (trouble.error.isEmpty() || cameraMissing || trouble.error == QLatin1String("no_encoder")) return {};
    return pick(english, "Không mở được camera. Camera có thể đang được ứng dụng khác dùng.",
                "Couldn't open the camera. Another app may be using it.");
}

CallTexts::CallTexts(QObject* parent) : QObject(parent) {
    m_clock.setInterval(1000);
    connect(&m_clock, &QTimer::timeout, this, &CallTexts::refreshDuration);
}
CallTexts::~CallTexts() = default;

CallBridge* CallTexts::calls() const { return m_calls; }

void CallTexts::setCalls(CallBridge* calls) {
    if (m_calls == calls) return;
    if (m_calls) {
        disconnect(m_calls, nullptr, this, nullptr);
        disconnect(m_calls->capture(), nullptr, this, nullptr);
    }
    m_calls = calls;
    if (m_calls) {
        connect(m_calls, &CallBridge::stateChanged, this, &CallTexts::refresh);
        connect(m_calls->capture(), &CallCapture::stateChanged, this, &CallTexts::refresh);
    }
    emit callsChanged();
    refresh();
}

void CallTexts::setEnglish(bool english) {
    if (m_english == english) return;
    m_english = english;
    emit englishChanged();
    refresh();
}

void CallTexts::setTicking(bool ticking) {
    if (m_ticking == ticking) return;
    m_ticking = ticking;
    emit tickingChanged();
    refreshDuration();
}

void CallTexts::refresh() {
    QString phaseText;
    QString noticeText;
    QString videoNoteText;
    if (m_calls) {
        const QString phase = m_calls->phase();
        const bool video = m_calls->isVideo();
        phaseText = callPhaseText(phase, video, m_calls->isGroup(), m_calls->statusNotice(), m_english);
        noticeText = callNoticeText(phase, m_calls->activeNotice(), m_english);
        if (phase != QLatin1String("ended")) {
            const CallCapture* capture = m_calls->capture();
            const bool sharing = capture->screenShareOn();
            const bool noCamera = video && !sharing && !capture->cameraOn() && !capture->cameraAvailable();
            videoNoteText = callVideoNoteText({capture->cameraError(), !CallBridge::videoSupported(), video, noCamera, sharing}, m_english);
        }
    }
    const bool phaseChanged = m_phaseText != phaseText;
    const bool noticeChanged = m_noticeText != noticeText;
    const bool videoNoteChanged = m_videoNoteText != videoNoteText;
    m_phaseText = phaseText;
    m_noticeText = noticeText;
    m_videoNoteText = videoNoteText;
    if (phaseChanged) emit phaseTextChanged();
    if (noticeChanged) emit noticeTextChanged();
    if (videoNoteChanged) emit videoNoteTextChanged();
    refreshDuration();
}

void CallTexts::refreshDuration() {
    const qint64 since = m_calls && m_calls->phase() == QLatin1String("connected") ? m_calls->since() : 0;
    if (since <= 0 || !m_ticking) m_clock.stop();
    else if (!m_clock.isActive()) m_clock.start();
    const QString text = since > 0 ? clockText(double(QDateTime::currentMSecsSinceEpoch() - since) / 1000.0) : QString();
    if (m_durationText == text) return;
    m_durationText = text;
    emit durationTextChanged();
}

}
