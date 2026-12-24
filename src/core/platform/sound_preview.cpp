#include "sound_preview.h"

#include "sound_engine.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QPointer>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>

namespace Zalos::Core::Platform {

namespace {
constexpr int kSystemSoundLimitMs = 8000;
constexpr int kMinPreviewMs = 300;
}

SoundPreview::SoundPreview(SoundEngine* engine, QObject* parent)
    : QObject(parent), m_engine(engine), m_timer(new QTimer(this)) {
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &SoundPreview::finish);
    connect(m_engine, &SoundEngine::playingChanged, this, [this](bool playing) {
        if (!playing && m_playing && SoundEngine::isSystemKey(m_sound)) finish();
    });
}

void SoundPreview::play(const QString& soundType, const QString& soundKey) {
    if (soundKey == QLatin1String("none")) {
        stop();
        return;
    }
    m_sound = soundKey;
    m_type = soundType;
    m_playing = true;
    emit changed();
    const bool ringing = soundType == QLatin1String("ringtone") || soundType == QLatin1String("ringback");
    m_engine->play(ringing ? soundType : QStringLiteral("notification"), soundKey, false);
    m_timer->start(SoundEngine::isSystemKey(soundKey) ? kSystemSoundLimitMs : qMax(kMinPreviewMs, SoundEngine::durationMs(soundKey)));
}

void SoundPreview::stop() {
    m_engine->stop();
    finish();
}

void SoundPreview::finish() {
    m_timer->stop();
    m_playing = false;
    m_sound.clear();
    m_type.clear();
    emit changed();
}

void SoundPreview::loadSystemSounds() {
    if (m_systemSoundsRequested) return;
    m_systemSoundsRequested = true;
    QPointer<SoundPreview> self(this);
    QThreadPool::globalInstance()->start([self]() {
        const QVariantList sounds = SoundEngine::systemSounds();
        QObject* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(app, [self, sounds]() {
            if (!self) return;
            self->m_systemSounds = sounds;
            emit self->systemSoundsChanged();
        }, Qt::QueuedConnection);
    });
}

QString SoundPreview::customSoundLabel(const QString& key) const {
    return SoundEngine::isSystemKey(key) ? QFileInfo(key.mid(7)).fileName() : QString();
}

QString SoundPreview::soundKeyFromFileUrl(const QString& fileUrl) const {
    const QUrl url(fileUrl);
    const QString local = url.isLocalFile() ? url.toLocalFile() : fileUrl;
    if (local.isEmpty() || !QFileInfo::exists(local)) return {};
    return QStringLiteral("system:") + local;
}

}
