#pragma once

#include <QtQml/qqmlregistration.h>

#include "network/bounded_hash.h"

#include <QObject>
#include <QString>
#include <QVariantMap>

#include <functional>
#include <utility>

class QMediaPlayer;

namespace Zalos::Core::Platform {
class MediaControls;
}

namespace Zalos::Core::Media {

class VoicePlayback : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString playingVoiceId READ playingVoiceId NOTIFY changed FINAL)
    Q_PROPERTY(qint64 voicePosition READ voicePosition NOTIFY changed FINAL)
    Q_PROPERTY(qint64 voiceDuration READ voiceDuration NOTIFY changed FINAL)
    Q_PROPERTY(qreal voicePlaybackRate READ voicePlaybackRate WRITE setVoicePlaybackRate NOTIFY changed FINAL)
    Q_PROPERTY(bool voicePaused READ voicePaused NOTIFY changed FINAL)

public:
    using NextLookup = std::function<QVariantMap(const QString& msgId)>;
    using LocalPathLookup = std::function<QString(const QString& url)>;
    using Localizer = std::function<QString(const QString& vi, const QString& en)>;

    explicit VoicePlayback(QObject* parent = nullptr);
    ~VoicePlayback() override;

    void setNextLookup(NextLookup lookup) { m_nextLookup = std::move(lookup); }
    void setLocalPathLookup(LocalPathLookup lookup) { m_localPath = std::move(lookup); }
    void setLocalizer(Localizer localizer) { m_localize = std::move(localizer); }
    void reset();

    QString playingVoiceId() const { return m_playingVoiceId; }
    qint64 voicePosition() const;
    qint64 voiceDuration() const;
    qreal voicePlaybackRate() const { return m_playbackRate; }
    bool voicePaused() const;

    Q_INVOKABLE void toggleVoice(const QString& msgId, const QString& url);
    Q_INVOKABLE void seekVoice(qint64 positionMs);
    Q_INVOKABLE void setVoicePlaybackRate(qreal rate);
    Q_INVOKABLE bool isVoiceFailed(const QString& msgId) const { return m_errors.contains(msgId); }

signals:
    void changed();
    void notice(const QString& message);
    void fallbackOpenRequested(const QString& url, const QString& fileName, const QString& goneText);

private:
    QString localized(const QString& vi, const QString& en) const;
    void ensurePlayer();
    void initMediaControls();
    void syncMediaControls();
    void pauseVoice();
    void resumeVoice();

    NextLookup m_nextLookup;
    LocalPathLookup m_localPath;
    Localizer m_localize;
    QMediaPlayer* m_player{nullptr};
    Platform::MediaControls* m_mediaControls{nullptr};
    QString m_playingVoiceId;
    QString m_startedId;
    qreal m_playbackRate{1.0};
    Network::BoundedSet<QString> m_errors;
};

}
