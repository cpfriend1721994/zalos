#pragma once

#include <QList>
#include <QString>

#include <functional>

namespace Zalos::Core::Media::Audio {

struct DeviceEntry {
    QString id;
    QString name;
    bool isDefault{false};
};

struct DeviceLists {
    QList<DeviceEntry> capture;
    QList<DeviceEntry> playback;
};

DeviceLists listDevices();
bool hasCaptureDevice();
void setNullBackendForTesting(bool enabled);

class PlaybackStream {
public:
    using DataCallback = std::function<quint32(float* out, quint32 frames)>;

    PlaybackStream() = default;
    ~PlaybackStream();

    bool start(int sampleRate, int channels, DataCallback callback);
    void stop();
    bool setPaused(bool paused);
    bool isRunning() const;

private:
    struct Impl;
    Impl* m_impl{nullptr};
};

class CaptureStream {
public:
    using DataCallback = std::function<void(const float* in, quint32 frames)>;

    CaptureStream() = default;
    ~CaptureStream();

    bool start(int sampleRate, int channels, DataCallback callback);
    void stop();
    bool isRunning() const;

private:
    struct Impl;
    Impl* m_impl{nullptr};
};

class SoundFilePlayer {
public:
    SoundFilePlayer() = default;
    ~SoundFilePlayer();

    bool playFile(const QString& path, bool loop, float volume, std::function<void(bool)> onPlayingChanged);
    void stop();
    bool isPlaying() const;

private:
    struct Impl;
    Impl* m_impl{nullptr};
};

}
