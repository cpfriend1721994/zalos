#include "voice_playback.h"

#include "platform/media_controls.h"
#include "platform/multimedia_support.h"

#include <QAudioOutput>
#include <QDebug>
#include <QMediaPlayer>
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
#include <QPlaybackOptions>
#endif
#include <QTimer>
#include <QUrl>

#include <chrono>

namespace Zalos::Core::Media {

VoicePlayback::VoicePlayback(QObject* parent) : QObject(parent) {
    initMediaControls();
}

VoicePlayback::~VoicePlayback() = default;

QString VoicePlayback::localized(const QString& vi, const QString& en) const {
    return m_localize ? m_localize(vi, en) : vi;
}

qint64 VoicePlayback::voicePosition() const {
    return m_player ? m_player->position() : 0;
}

qint64 VoicePlayback::voiceDuration() const {
    return m_player ? m_player->duration() : 0;
}

qreal VoicePlayback::voiceProgress() const {
    const qint64 duration = voiceDuration();
    return duration > 0 ? qBound(0.0, qreal(voicePosition()) / qreal(duration), 1.0) : 0.0;
}

bool VoicePlayback::voicePaused() const {
    return m_player && m_player->playbackState() == QMediaPlayer::PausedState;
}

void VoicePlayback::reset() {
    m_startedId.clear();
    if (m_player) m_player->stop();
    m_playingVoiceId.clear();
    m_errors.clear();
    emit changed();
}

void VoicePlayback::seekVoice(qint64 positionMs) {
    if (m_player && !m_playingVoiceId.isEmpty()) {
        m_player->setPosition(qMax<qint64>(0, positionMs));
    }
}

void VoicePlayback::seekVoiceTo(qreal progress) {
    seekVoice(qRound64(qBound(0.0, progress, 1.0) * qreal(voiceDuration())));
}

void VoicePlayback::pauseVoice() {
    if (!m_player || m_playingVoiceId.isEmpty() || m_player->playbackState() != QMediaPlayer::PlayingState) return;
    m_player->pause();
}

void VoicePlayback::resumeVoice() {
    if (!m_player || m_playingVoiceId.isEmpty() || m_player->playbackState() != QMediaPlayer::PausedState) return;
    m_player->play();
}

void VoicePlayback::initMediaControls() {
    m_mediaControls = new Platform::MediaControls(this);
    m_mediaControls->start();
    connect(m_mediaControls, &Platform::MediaControls::playRequested, this, &VoicePlayback::resumeVoice);
    connect(m_mediaControls, &Platform::MediaControls::pauseRequested, this, &VoicePlayback::pauseVoice);
    connect(m_mediaControls, &Platform::MediaControls::playPauseRequested, this, [this]() {
        if (voicePaused()) resumeVoice();
        else pauseVoice();
    });
    connect(m_mediaControls, &Platform::MediaControls::stopRequested, this, [this]() {
        if (m_player && !m_playingVoiceId.isEmpty()) {
            m_startedId.clear();
            m_player->stop();
        }
    });
    connect(m_mediaControls, &Platform::MediaControls::seekRequested, this, [this](qint64 offsetMs) {
        seekVoice(voicePosition() + offsetMs);
    });
    connect(m_mediaControls, &Platform::MediaControls::setPositionRequested, this, &VoicePlayback::seekVoice);
    connect(this, &VoicePlayback::changed, this, &VoicePlayback::syncMediaControls);
}

void VoicePlayback::syncMediaControls() {
    if (!m_mediaControls) return;
    using Status = Platform::MediaControls::Status;
    Status status = Status::Stopped;
    if (!m_playingVoiceId.isEmpty()) status = voicePaused() ? Status::Paused : Status::Playing;
    const QString title = status == Status::Stopped ? QString() : localized("Tin nhắn thoại", "Voice message");
    m_mediaControls->update(status, title, voiceDuration(), voicePosition());
}

void VoicePlayback::setVoicePlaybackRate(qreal rate) {
    if (qFuzzyCompare(m_playbackRate, rate) || rate <= 0.0) return;
    m_playbackRate = rate;
    if (m_player) {
        m_player->setPlaybackRate(m_playbackRate);
    }
    emit changed();
}

void VoicePlayback::ensurePlayer() {
    if (m_player) return;
    m_player = new QMediaPlayer(this);
    m_player->setAudioOutput(new QAudioOutput(m_player));
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    QPlaybackOptions options;
    options.setProbeSize(64 * 1024);
    options.setNetworkTimeout(std::chrono::seconds(20));
    m_player->setPlaybackOptions(options);
#endif
    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64) {
        emit changed();
    });
    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64) {
        emit changed();
    });
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        if (state == QMediaPlayer::StoppedState) {
            m_playingVoiceId.clear();
            releaseFinishedSource();
        }
        emit changed();
    });
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status != QMediaPlayer::EndOfMedia || m_startedId.isEmpty()) return;
        const QString finished = m_startedId;
        m_startedId.clear();
        if (!m_nextLookup) return;
        const QVariantMap next = m_nextLookup(finished);
        if (next.isEmpty()) return;
        const QString id = next.value(QStringLiteral("id")).toString();
        const QString url = next.value(QStringLiteral("url")).toString();
        QTimer::singleShot(250, this, [this, id, url]() {
            if (m_playingVoiceId.isEmpty()) toggleVoice(id, url);
        });
    });
    connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString& err) {
        m_startedId.clear();
        const QString url = m_player->source().toString();
        const QString id = m_playingVoiceId;
        if (!id.isEmpty()) m_errors.insert(id);
        qWarning() << "voice playback failed:" << err;
        m_playingVoiceId.clear();
        releaseFinishedSource();
        emit changed();
        emit notice(localized("Không phát được trong ứng dụng, mở bằng trình phát của hệ thống…",
                              "Can't play it in the app; opening it with the system player…"));
        emit fallbackOpenRequested(url, QStringLiteral("voice-%1.aac").arg(id),
                                   localized("Tin nhắn thoại không tồn tại", "The voice message no longer exists"));
    });
}

void VoicePlayback::releaseFinishedSource() {
    QMetaObject::invokeMethod(this, [this]() {
        if (m_player && m_playingVoiceId.isEmpty()) m_player->setSource(QUrl());
    }, Qt::QueuedConnection);
}

void VoicePlayback::toggleVoice(const QString& msgId, const QString& url) {
    if (msgId.isEmpty() || url.isEmpty()) return;
    if (m_player && m_playingVoiceId == msgId) {
        if (voicePaused()) {
            resumeVoice();
            return;
        }
        if (m_player->playbackState() == QMediaPlayer::PlayingState) {
            pauseVoice();
            return;
        }
        m_startedId.clear();
        m_playingVoiceId.clear();
        m_player->stop();
        releaseFinishedSource();
        emit changed();
        return;
    }
    if (!m_player && !Platform::MultimediaSupport::available()) {
        emit notice(localized("Máy này thiếu thành phần phát âm thanh nên chưa phát được tin nhắn thoại. Hãy cập nhật hoặc cài lại Zalos.",
                              "This computer is missing the playback component, so voice messages can't play. Update or reinstall Zalos."));
        return;
    }
    ensurePlayer();
    m_player->stop();
    m_playingVoiceId = msgId;
    m_startedId = msgId;
    emit changed();
    const QString archivedVoice = m_localPath ? m_localPath(url) : QString();
    m_player->setSource(archivedVoice.isEmpty() ? QUrl(url) : QUrl::fromLocalFile(archivedVoice));
    m_player->setPlaybackRate(m_playbackRate);
    m_player->play();
}

}
