#pragma once

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QString>
#include <QVariantList>

class QTimer;

namespace Zalos::Core::Platform {

class SoundEngine;

class SoundPreview : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool playing READ playing NOTIFY changed FINAL)
    Q_PROPERTY(QString sound READ sound NOTIFY changed FINAL)
    Q_PROPERTY(QString type READ type NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList systemSounds READ systemSounds NOTIFY systemSoundsChanged FINAL)

public:
    explicit SoundPreview(SoundEngine* engine, QObject* parent = nullptr);

    bool playing() const { return m_playing; }
    QString sound() const { return m_sound; }
    QString type() const { return m_type; }
    QVariantList systemSounds() const { return m_systemSounds; }

    Q_INVOKABLE void play(const QString& soundType, const QString& soundKey);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void loadSystemSounds();
    Q_INVOKABLE QString customSoundLabel(const QString& key) const;
    Q_INVOKABLE QString soundKeyFromFileUrl(const QString& fileUrl) const;

signals:
    void changed();
    void systemSoundsChanged();

private:
    void finish();

    SoundEngine* m_engine;
    QTimer* m_timer;
    bool m_playing{false};
    QString m_sound;
    QString m_type;
    QVariantList m_systemSounds;
    bool m_systemSoundsRequested{false};
};

}
