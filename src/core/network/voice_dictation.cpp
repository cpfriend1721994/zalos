#include "voice_dictation.h"

#include "media/voice_recorder.h"
#include "voice_transcriber.h"
#include "zalo_session.h"

#include <QDateTime>
#include <QFile>
#include <QJsonObject>

#include <utility>

namespace Zalos::Core::Network {

namespace {

const QString kListening = QStringLiteral("listening");
const QString kWorking = QStringLiteral("working");
const QString kFailed = QStringLiteral("failed");

}

VoiceDictation::VoiceDictation(Hooks hooks, Media::VoiceRecorder* recorder, VoiceTranscriber* transcriber, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_recorder(recorder), m_transcriber(transcriber) {
    connect(m_recorder, &Media::VoiceRecorder::recordingChanged, this, &VoiceDictation::onRecordingChanged);
    connect(m_transcriber, &VoiceTranscriber::availableChanged, this, &VoiceDictation::changed);
    connect(m_transcriber, &VoiceTranscriber::changed, this, &VoiceDictation::onTranscriptChanged);
}

VoiceDictation::~VoiceDictation() {
    if (!m_path.isEmpty()) QFile::remove(m_path);
}

void VoiceDictation::reset() {
    dropPendingReplies();
    if (m_state == kListening) m_recorder->cancel();
    clear();
}

bool VoiceDictation::asText() const {
    return m_transcriber->available() && m_hooks.prefersText && m_hooks.prefersText();
}

void VoiceDictation::syncMode() {
    if (m_recorder->recording()) m_state = asText() ? kListening : QString();
    emit changed();
}

void VoiceDictation::start() {
    if (m_recorder->recording()) return;
    if (m_state == kWorking) {
        notice(t(QStringLiteral("Zalos đang chuyển đoạn bạn vừa nói, vui lòng đợi một chút."),
                 QStringLiteral("Zalos is still converting what you just said, please wait a moment.")));
        return;
    }
    clear();
    m_recorder->start();
}

bool VoiceDictation::finish() {
    if (!m_recorder->recording()) return false;
    m_recorder->stop();
    return true;
}

void VoiceDictation::cancel() {
    if (m_recorder->recording()) {
        m_recorder->cancel();
        return;
    }
    const QString uploadId = m_uploadId;
    clear();
    if (ZaloSession* s = session(); s && !uploadId.isEmpty()) s->cancelUpload(uploadId);
}

void VoiceDictation::retry() {
    if (m_state != kFailed) return;
    if (m_url.isEmpty()) upload();
    else transcribe();
}

void VoiceDictation::onRecordingChanged() {
    if (m_recorder->recording()) {
        m_awaitingClip = false;
        m_convId = m_hooks.currentConversation ? m_hooks.currentConversation() : QString();
        syncMode();
        return;
    }
    if (m_state != kListening) return;
    m_awaitingClip = true;
    setState(QString());
}

bool VoiceDictation::takeClip(const QString& filePath) {
    if (!std::exchange(m_awaitingClip, false)) return false;
    m_path = filePath;
    upload();
    return true;
}

void VoiceDictation::upload() {
    setState(kWorking);
    ZaloSession* s = session();
    if (!s) {
        failWith(err(QStringLiteral("not_logged_in"), -1));
        return;
    }
    const quint64 token = ++m_token;
    m_uploadId = QString::number(QDateTime::currentMSecsSinceEpoch());
    s->uploadVoiceClip(m_convId, m_hooks.isGroup && m_hooks.isGroup(m_convId), m_path, m_uploadId,
                       whileCurrent([this, token](bool ok, const QJsonValue& data, const QString& error, int code) {
        if (token != m_token || m_state != kWorking) return;
        m_uploadId.clear();
        const QString url = data.toObject().value(QLatin1String("url")).toString();
        if (!ok || !m_transcriber->acceptsUrl(url)) {
            failWith(ok ? QString() : err(error, code));
            return;
        }
        m_url = url;
        transcribe();
    }));
}

void VoiceDictation::transcribe() {
    setState(kWorking);
    m_key = QStringLiteral("dictation:%1").arg(++m_token);
    m_transcriber->transcribe(m_key, m_url);
}

void VoiceDictation::onTranscriptChanged() {
    if (m_state != kWorking || m_key.isEmpty()) return;
    const QString result = m_transcriber->stateOf(m_key);
    if (result.isEmpty() || result == QLatin1String("loading")) return;
    const QString key = std::exchange(m_key, QString());
    const QString text = m_transcriber->textOf(key);
    const QString detail = m_transcriber->errorOf(key);
    const bool partial = m_transcriber->isPartial(key);
    m_transcriber->discard(key);
    if (result == QLatin1String("done")) {
        const QString convId = m_convId;
        clear();
        if (m_hooks.deliver) m_hooks.deliver(convId, text);
        if (partial)
            notice(t(QStringLiteral("Zalo chỉ chuyển được một phần lời nói. Hãy nói từng đoạn ngắn hơn."),
                     QStringLiteral("Zalo converted only part of your speech. Try speaking in shorter parts.")));
        return;
    }
    if (result == QLatin1String("empty")) {
        clear();
        notice(t(QStringLiteral("Không nhận ra lời nói. Hãy nói gần micro hơn rồi thử lại."),
                 QStringLiteral("No speech was recognized. Move closer to the microphone and try again.")));
        return;
    }
    if (result == QLatin1String("missing")) m_url.clear();
    if (result == QLatin1String("limited"))
        fail(t(QStringLiteral("Bạn đã dùng nhiều lần liên tiếp, vui lòng thử lại sau."),
               QStringLiteral("You've used this many times in a row, please try again later.")));
    else if (result == QLatin1String("timeout"))
        fail(t(QStringLiteral("Zalo chưa trả về kết quả."), QStringLiteral("Zalo hasn't returned a result.")));
    else
        failWith(detail);
}

void VoiceDictation::fail(const QString& message) {
    m_key.clear();
    setState(kFailed, message);
}

void VoiceDictation::failWith(const QString& reason) {
    const QString message = t(QStringLiteral("Chưa chuyển được lời nói thành chữ"), QStringLiteral("Your speech wasn't converted to text"));
    fail(reason.isEmpty() ? message + QLatin1Char('.') : message + QStringLiteral(": ") + reason);
}

void VoiceDictation::clear() {
    ++m_token;
    m_uploadId.clear();
    m_url.clear();
    if (const QString key = std::exchange(m_key, QString()); !key.isEmpty()) m_transcriber->discard(key);
    if (const QString path = std::exchange(m_path, QString()); !path.isEmpty()) QFile::remove(path);
    setState(QString());
}

void VoiceDictation::setState(const QString& state, const QString& message) {
    if (m_state == state && m_message == message) return;
    m_state = state;
    m_message = message;
    emit changed();
}

}
