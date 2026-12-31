#include "voice_transcriber.h"

#include "base/json_view.h"
#include "base/url_policy.h"
#include "zalo_session.h"

#include <QLatin1StringView>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Network {

namespace {

constexpr int kTranscribeRateLimited = 221;
constexpr int kTranscribeHttpRateLimited = 429;
constexpr int kTranscribeFileMissing = 212;

constexpr QLatin1StringView kTranscribeLoading("loading");
constexpr QLatin1StringView kTranscribeDone("done");
constexpr QLatin1StringView kTranscribeEmpty("empty");
constexpr QLatin1StringView kTranscribeMissing("missing");
constexpr QLatin1StringView kTranscribeFailed("failed");
constexpr QLatin1StringView kTranscribeTimeout("timeout");
constexpr QLatin1StringView kTranscribeLimited("limited");
constexpr QLatin1StringView kTranscribeUnavailable("unavailable");

bool transcriptIsFinal(const QString& state) {
    return state == kTranscribeDone || state == kTranscribeEmpty || state == kTranscribeMissing;
}

}

VoiceTranscriber::VoiceTranscriber(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

void VoiceTranscriber::reset() {
    dropPendingReplies();
    const bool hadEntries = !m_entries.isEmpty();
    m_entries.clear();
    m_messageByRequest.clear();
    m_early.clear();
    if (hadEntries) touch();
}

void VoiceTranscriber::refreshAvailability() {
    const bool next = serviceOffered();
    if (m_available == next) return;
    m_available = next;
    emit availableChanged();
}

bool VoiceTranscriber::serviceOffered() const {
    const ZaloSession* s = session();
    return s && !s->serviceUrls(QStringLiteral("ai_features")).isEmpty();
}

bool VoiceTranscriber::acceptsUrl(const QString& url) const {
    if (!UrlPolicy::isWebUrl(url) || url.contains(QLatin1String("e2esession"), Qt::CaseInsensitive)) return false;
    const QString path = QUrl(url).path();
    return !path.endsWith(QLatin1String(".amr"), Qt::CaseInsensitive) && !path.endsWith(QLatin1String(".mp3"), Qt::CaseInsensitive);
}

void VoiceTranscriber::transcribe(const QString& msgId, const QString& url) {
    if (msgId.isEmpty() || !acceptsUrl(url)) return;
    Entry entry = m_entries.value(msgId);
    if (entry.hidden) {
        entry.hidden = false;
        m_entries.insert(msgId, entry);
        touch();
        return;
    }
    if (entry.state == kTranscribeLoading || transcriptIsFinal(entry.state)) return;
    entry = Entry{};
    entry.token = ++m_nextToken;
    if (!serviceOffered()) {
        settle(msgId, entry, kTranscribeUnavailable);
        refreshAvailability();
        return;
    }
    settle(msgId, entry, kTranscribeLoading);
    armTimeout(msgId, entry.token, m_submitTimeoutMs);
    session()->convertVoiceToText(url, whileCurrent([this, msgId, token = entry.token](bool ok, const QJsonValue& data,
                                                                                       const QString& error, int code) {
        handleReply(msgId, token, ok, data, error, code);
    }));
}

void VoiceTranscriber::handleReply(const QString& msgId, quint64 token, bool ok, const QJsonValue& data, const QString& error,
                                   int code) {
    Entry entry = m_entries.value(msgId);
    if (entry.token != token || entry.state != kTranscribeLoading) return;
    const QString requestId = ok ? jsonStr(data.toObject().value(QLatin1String("req_id"))) : QString();
    if (requestId.isEmpty()) {
        QString state = kTranscribeFailed;
        if (!ok) {
            entry.error = error;
            entry.errorCode = code;
            if (code == kTranscribeRateLimited || code == kTranscribeHttpRateLimited) state = kTranscribeLimited;
            else if (error == QLatin1String("service_unavailable")) state = kTranscribeUnavailable;
        }
        settle(msgId, entry, state);
        dropStrayResults();
        return;
    }
    entry.requestId = requestId;
    entry.token = ++m_nextToken;
    m_entries.insert(msgId, entry);
    m_messageByRequest.insert(requestId, msgId);
    if (m_early.contains(requestId)) applyResult(msgId, requestId, m_early.take(requestId));
    else armTimeout(msgId, entry.token, m_resultTimeoutMs);
    dropStrayResults();
}

void VoiceTranscriber::handleControl(const QString& actType, const QString& act, const QJsonValue& data) {
    if (actType != QLatin1String("voice2text") || act != QLatin1String("convert_finish")) return;
    const QJsonObject result = data.toObject();
    const QString requestId = jsonStr(result.value(QLatin1String("req_id")));
    if (requestId.isEmpty() || !result.value(QLatin1String("err")).isDouble()) return;
    const QString msgId = m_messageByRequest.value(requestId);
    if (!msgId.isEmpty()) applyResult(msgId, requestId, result);
    else if (submitting()) m_early.insert(requestId, result);
}

void VoiceTranscriber::applyResult(const QString& msgId, const QString& requestId, const QJsonObject& result) {
    m_messageByRequest.remove(requestId);
    Entry entry = m_entries.value(msgId);
    if (entry.requestId != requestId || entry.state != kTranscribeLoading) return;
    if (m_hooks.isRecalled && m_hooks.isRecalled(msgId)) {
        forget(msgId);
        touch();
        return;
    }
    const int error = result.value(QLatin1String("err")).toInt(-1);
    if (error != 0) {
        settle(msgId, entry, error == kTranscribeFileMissing ? kTranscribeMissing : kTranscribeFailed);
        return;
    }
    entry.text = result.value(QLatin1String("text")).toString().trimmed();
    entry.partial = !entry.text.isEmpty() && result.value(QLatin1String("has_more")).toVariant().toBool();
    settle(msgId, entry, entry.text.isEmpty() ? kTranscribeEmpty : kTranscribeDone);
}

void VoiceTranscriber::armTimeout(const QString& msgId, quint64 token, int timeoutMs) {
    QTimer::singleShot(timeoutMs, this, [this, msgId, token]() {
        const Entry entry = m_entries.value(msgId);
        if (entry.token != token || entry.state != kTranscribeLoading) return;
        m_messageByRequest.remove(entry.requestId);
        settle(msgId, entry, kTranscribeTimeout);
        dropStrayResults();
    });
}

void VoiceTranscriber::settle(const QString& msgId, Entry entry, const QString& state) {
    entry.state = state;
    m_entries.remove(msgId);
    m_entries.insert(msgId, entry);
    touch();
}

void VoiceTranscriber::hide(const QString& msgId) {
    Entry entry = m_entries.value(msgId);
    if (entry.state.isEmpty() || entry.hidden) return;
    if (transcriptIsFinal(entry.state)) {
        entry.hidden = true;
        m_entries.insert(msgId, entry);
    } else {
        forget(msgId);
        dropStrayResults();
    }
    touch();
}

void VoiceTranscriber::forget(const QString& msgId) {
    m_messageByRequest.remove(m_entries.take(msgId).requestId);
}

void VoiceTranscriber::discard(const QString& msgId) {
    forget(msgId);
    dropStrayResults();
}

void VoiceTranscriber::dropRecalled() {
    if (m_entries.isEmpty() || !m_hooks.isRecalled) return;
    bool dropped = false;
    const QList<QString> ids = m_entries.keys();
    for (const QString& msgId : ids) {
        if (!m_hooks.isRecalled(msgId)) continue;
        forget(msgId);
        dropped = true;
    }
    if (!dropped) return;
    dropStrayResults();
    touch();
}

bool VoiceTranscriber::submitting() const {
    return std::any_of(m_entries.cbegin(), m_entries.cend(), [](const Entry& entry) {
        return entry.state == kTranscribeLoading && entry.requestId.isEmpty();
    });
}

void VoiceTranscriber::dropStrayResults() {
    if (!m_early.isEmpty() && !submitting()) m_early.clear();
}

void VoiceTranscriber::touch() {
    ++m_revision;
    emit changed();
}

QString VoiceTranscriber::stateOf(const QString& msgId) const {
    const Entry entry = m_entries.value(msgId);
    return entry.hidden ? QString() : entry.state;
}

QString VoiceTranscriber::textOf(const QString& msgId) const {
    return m_entries.value(msgId).text;
}

bool VoiceTranscriber::isPartial(const QString& msgId) const {
    return m_entries.value(msgId).partial;
}

QString VoiceTranscriber::errorOf(const QString& msgId) const {
    const Entry entry = m_entries.value(msgId);
    return entry.error.isEmpty() && entry.errorCode == 0 ? QString() : err(entry.error, entry.errorCode);
}

QString VoiceTranscriber::noteText(const QString& state, bool partial, const QString& errorDetail, bool english) const {
    const auto pick = [english](const QString& vi, const QString& en) { return english ? en : vi; };
    if (state == kTranscribeLoading)
        return pick(QStringLiteral("Đang chuyển thành văn bản…"), QStringLiteral("Converting to text…"));
    if (state == kTranscribeDone) {
        return partial ? pick(QStringLiteral("Zalo chỉ trả về một phần nội dung"), QStringLiteral("Zalo returned only part of the text"))
                       : pick(QStringLiteral("Chuyển thành văn bản bởi Zalo"), QStringLiteral("Converted to text by Zalo"));
    }
    if (state == kTranscribeEmpty)
        return pick(QStringLiteral("Không nhận ra lời nói trong tin nhắn thoại này"),
                    QStringLiteral("No speech was recognized in this voice message"));
    if (state == kTranscribeMissing)
        return pick(QStringLiteral("Không chuyển được vì Zalo không còn giữ tin nhắn thoại này"),
                    QStringLiteral("Can't convert because Zalo no longer keeps this voice message"));
    if (state == kTranscribeLimited)
        return pick(QStringLiteral("Bạn đã chuyển quá nhiều tin nhắn thoại, vui lòng thử lại sau"),
                    QStringLiteral("You've converted too many voice messages, please try again later"));
    if (state == kTranscribeTimeout)
        return pick(QStringLiteral("Zalo chưa trả về kết quả, vui lòng thử lại"),
                    QStringLiteral("Zalo hasn't returned a result, please try again"));
    if (state == kTranscribeUnavailable)
        return pick(QStringLiteral("Zalo chưa hỗ trợ chuyển thành văn bản cho tài khoản này"),
                    QStringLiteral("Zalo doesn't offer voice to text for this account yet"));
    if (errorDetail.isEmpty())
        return pick(QStringLiteral("Không thể chuyển tin nhắn thoại thành văn bản"), QStringLiteral("Can't convert voice message to text"));
    return pick(QStringLiteral("Không thể chuyển tin nhắn thoại thành văn bản: "),
                QStringLiteral("Can't convert voice message to text: ")) + errorDetail;
}

}
