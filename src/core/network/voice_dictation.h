#pragma once

#include <QtQml/qqmlregistration.h>

#include <QString>

#include <functional>

#include "session_service.h"

namespace Zalos::Core::Media {
class VoiceRecorder;
}

namespace Zalos::Core::Network {

class VoiceTranscriber;

class VoiceDictation : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString state READ state NOTIFY changed FINAL)
    Q_PROPERTY(bool asText READ asText NOTIFY changed FINAL)
    Q_PROPERTY(QString conversationId READ conversationId NOTIFY changed FINAL)
    Q_PROPERTY(QString message READ message NOTIFY changed FINAL)

public:
    struct Hooks : ServiceHooks {
        std::function<QString()> currentConversation;
        std::function<bool()> prefersText;
        std::function<bool(const QString& convId)> isGroup;
        std::function<void(const QString& convId, const QString& text)> deliver;
    };

    VoiceDictation(Hooks hooks, Media::VoiceRecorder* recorder, VoiceTranscriber* transcriber, QObject* parent = nullptr);
    ~VoiceDictation() override;

    QString state() const { return m_state; }
    bool asText() const;
    QString conversationId() const { return m_convId; }
    QString message() const { return m_message; }

    void reset() override;
    bool takeClip(const QString& filePath);
    void syncMode();

    Q_INVOKABLE void start();
    Q_INVOKABLE bool finish();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void retry();

signals:
    void changed();

private:
    void onRecordingChanged();
    void onTranscriptChanged();
    void upload();
    void transcribe();
    void fail(const QString& message);
    void failWith(const QString& reason);
    void clear();
    void setState(const QString& state, const QString& message = {});

    Hooks m_hooks;
    Media::VoiceRecorder* m_recorder;
    VoiceTranscriber* m_transcriber;
    QString m_state;
    QString m_convId;
    QString m_message;
    QString m_path;
    QString m_url;
    QString m_key;
    QString m_uploadId;
    quint64 m_token{0};
    bool m_awaitingClip{false};
};

}
