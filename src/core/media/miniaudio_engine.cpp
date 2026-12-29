#include "miniaudio_engine.h"

#include <QDebug>
#include <QMutex>

#include <algorithm>
#include <atomic>
#include <cstring>

#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_ENGINE
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#include "miniaudio/miniaudio.h"

namespace Zalos::Core::Media::Audio {

namespace {

QMutex g_contextMutex;
ma_context g_context;
bool g_contextInit = false;
bool g_nullBackend = false;

bool ensureContext() {
    QMutexLocker lock(&g_contextMutex);
    if (g_contextInit) return true;
    if (g_nullBackend) {
        static const ma_backend kNull[] = {ma_backend_null};
        g_contextInit = ma_context_init(kNull, 1, nullptr, &g_context) == MA_SUCCESS;
        return g_contextInit;
    }
#ifdef __linux__
    static const ma_backend kBackends[] = {ma_backend_pulseaudio, ma_backend_alsa};
    const ma_result rc = ma_context_init(kBackends, sizeof(kBackends) / sizeof(kBackends[0]), nullptr, &g_context);
#else
    const ma_result rc = ma_context_init(nullptr, 0, nullptr, &g_context);
#endif
    if (rc != MA_SUCCESS) {
        qWarning() << "miniaudio context init failed:" << int(rc);
        return false;
    }
    g_contextInit = true;
    return true;
}

QList<DeviceEntry> enumerate(bool capture) {
    QList<DeviceEntry> out;
    if (!ensureContext()) return out;
    QMutexLocker lock(&g_contextMutex);
    ma_device_info* playback = nullptr;
    ma_uint32 playbackCount = 0;
    ma_device_info* cap = nullptr;
    ma_uint32 capCount = 0;
    if (ma_context_get_devices(&g_context, &playback, &playbackCount, &cap, &capCount) != MA_SUCCESS) return out;
    const ma_device_info* list = capture ? cap : playback;
    const ma_uint32 count = capture ? capCount : playbackCount;
    out.reserve(int(count));
    for (ma_uint32 i = 0; i < count; ++i) {
        DeviceEntry e;
        const QString name = QString::fromUtf8(list[i].name);
        e.id = name;
        e.name = name;
        e.isDefault = list[i].isDefault != MA_FALSE;
        out.append(e);
    }
    return out;
}

}

QList<DeviceEntry> listPlaybackDevices() { return enumerate(false); }
QList<DeviceEntry> listCaptureDevices() { return enumerate(true); }
bool hasCaptureDevice() { return !enumerate(true).isEmpty(); }

void setNullBackendForTesting(bool enabled) {
    QMutexLocker lock(&g_contextMutex);
    if (g_contextInit) ma_context_uninit(&g_context);
    g_contextInit = false;
    g_nullBackend = enabled;
}

struct PlaybackStream::Impl {
    ma_device device{};
    bool active{false};
    bool paused{false};
    DataCallback callback;
};

PlaybackStream::~PlaybackStream() { stop(); }

bool PlaybackStream::start(int sampleRate, int channels, DataCallback callback) {
    stop();
    if (!callback || !ensureContext()) return false;
    auto* impl = new Impl;
    impl->callback = std::move(callback);
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = ma_uint32(channels);
    cfg.sampleRate = ma_uint32(sampleRate);
    cfg.performanceProfile = ma_performance_profile_conservative;
    cfg.pUserData = impl;
    cfg.dataCallback = [](ma_device* dev, void* output, const void*, ma_uint32 frameCount) {
        auto* self = static_cast<Impl*>(dev->pUserData);
        auto* out = static_cast<float*>(output);
        const quint32 ch = dev->playback.channels;
        const quint32 got = self->callback ? self->callback(out, frameCount) : 0;
        if (got < frameCount) {
            std::memset(out + qsizetype(got) * ch, 0, size_t(frameCount - got) * ch * sizeof(float));
        }
    };
    QMutexLocker lock(&g_contextMutex);
    const ma_result initRc = ma_device_init(&g_context, &cfg, &impl->device);
    if (initRc != MA_SUCCESS) {
        qWarning() << "miniaudio playback init failed:" << int(initRc);
        delete impl;
        return false;
    }
    const ma_result startRc = ma_device_start(&impl->device);
    if (startRc != MA_SUCCESS) {
        qWarning() << "miniaudio playback start failed:" << int(startRc);
        ma_device_uninit(&impl->device);
        delete impl;
        return false;
    }
    impl->active = true;
    m_impl = impl;
    return true;
}

void PlaybackStream::stop() {
    if (!m_impl) return;
    Impl* impl = m_impl;
    m_impl = nullptr;
    if (impl->active) ma_device_uninit(&impl->device);
    delete impl;
}

bool PlaybackStream::setPaused(bool paused) {
    if (!m_impl || !m_impl->active) return false;
    if (m_impl->paused == paused) return true;
    const ma_result rc = paused ? ma_device_stop(&m_impl->device) : ma_device_start(&m_impl->device);
    if (rc != MA_SUCCESS) {
        qWarning() << "miniaudio playback pause toggle failed:" << int(rc);
        return false;
    }
    m_impl->paused = paused;
    return true;
}

bool PlaybackStream::isRunning() const { return m_impl != nullptr && m_impl->active; }

struct CaptureStream::Impl {
    ma_device device{};
    bool active{false};
    DataCallback callback;
};

CaptureStream::~CaptureStream() { stop(); }

bool CaptureStream::start(int sampleRate, int channels, DataCallback callback) {
    stop();
    if (!callback || !ensureContext()) return false;
    auto* impl = new Impl;
    impl->callback = std::move(callback);
    ma_device_config cfg = ma_device_config_init(ma_device_type_capture);
    cfg.capture.format = ma_format_f32;
    cfg.capture.channels = ma_uint32(channels);
    cfg.sampleRate = ma_uint32(sampleRate);
    cfg.pUserData = impl;
    cfg.dataCallback = [](ma_device* dev, void*, const void* input, ma_uint32 frameCount) {
        auto* self = static_cast<Impl*>(dev->pUserData);
        if (self->callback && input) self->callback(static_cast<const float*>(input), frameCount);
    };
    QMutexLocker lock(&g_contextMutex);
    if (ma_device_init(&g_context, &cfg, &impl->device) != MA_SUCCESS) {
        delete impl;
        return false;
    }
    if (ma_device_start(&impl->device) != MA_SUCCESS) {
        ma_device_uninit(&impl->device);
        delete impl;
        return false;
    }
    impl->active = true;
    m_impl = impl;
    return true;
}

void CaptureStream::stop() {
    if (!m_impl) return;
    Impl* impl = m_impl;
    m_impl = nullptr;
    if (impl->active) ma_device_uninit(&impl->device);
    delete impl;
}

bool CaptureStream::isRunning() const { return m_impl != nullptr && m_impl->active; }

struct SoundFilePlayer::Impl {
    ma_decoder decoder{};
    ma_device device{};
    bool hasDecoder{false};
    bool hasDevice{false};
    bool loop{false};
    float volume{1.0f};
    std::atomic<bool> playing{false};
    std::function<void(bool)> onPlayingChanged;
};

SoundFilePlayer::~SoundFilePlayer() { stop(); }

bool SoundFilePlayer::playFile(const QString& path, bool loop, float volume, std::function<void(bool)> onPlayingChanged) {
    stop();
    if (path.isEmpty() || !ensureContext()) return false;
    auto* impl = new Impl;
    impl->loop = loop;
    impl->volume = std::clamp(volume, 0.0f, 1.0f);
    impl->onPlayingChanged = std::move(onPlayingChanged);
    ma_decoder_config dcfg = ma_decoder_config_init(ma_format_f32, 0, 0);
    if (ma_decoder_init_file(path.toUtf8().constData(), &dcfg, &impl->decoder) != MA_SUCCESS) {
        delete impl;
        return false;
    }
    impl->hasDecoder = true;
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = impl->decoder.outputChannels;
    cfg.sampleRate = impl->decoder.outputSampleRate;
    cfg.pUserData = impl;
    cfg.dataCallback = [](ma_device* dev, void* output, const void*, ma_uint32 frameCount) {
        auto* self = static_cast<Impl*>(dev->pUserData);
        auto* out = static_cast<float*>(output);
        ma_uint64 framesRead = 0;
        ma_result r = ma_decoder_read_pcm_frames(&self->decoder, out, frameCount, &framesRead);
        if (framesRead < frameCount && self->loop) {
            ma_decoder_seek_to_pcm_frame(&self->decoder, 0);
            ma_uint64 extra = 0;
            ma_decoder_read_pcm_frames(&self->decoder, out + qsizetype(framesRead) * dev->playback.channels,
                                       frameCount - framesRead, &extra);
            framesRead += extra;
        }
        const float vol = self->volume;
        const ma_uint64 samples = framesRead * dev->playback.channels;
        for (ma_uint64 i = 0; i < samples; ++i) out[i] *= vol;
        if (framesRead < frameCount) {
            std::memset(out + qsizetype(framesRead) * dev->playback.channels, 0,
                        size_t(frameCount - framesRead) * dev->playback.channels * sizeof(float));
            if (r == MA_AT_END || framesRead == 0) self->playing.store(false);
        }
    };
    QMutexLocker lock(&g_contextMutex);
    if (ma_device_init(&g_context, &cfg, &impl->device) != MA_SUCCESS) {
        ma_decoder_uninit(&impl->decoder);
        delete impl;
        return false;
    }
    impl->hasDevice = true;
    impl->playing.store(true);
    if (ma_device_start(&impl->device) != MA_SUCCESS) {
        ma_device_uninit(&impl->device);
        ma_decoder_uninit(&impl->decoder);
        delete impl;
        return false;
    }
    m_impl = impl;
    if (m_impl->onPlayingChanged) m_impl->onPlayingChanged(true);
    return true;
}

void SoundFilePlayer::stop() {
    if (!m_impl) return;
    Impl* impl = m_impl;
    m_impl = nullptr;
    const bool wasPlaying = impl->playing.exchange(false);
    if (impl->hasDevice) ma_device_uninit(&impl->device);
    if (impl->hasDecoder) ma_decoder_uninit(&impl->decoder);
    auto cb = std::move(impl->onPlayingChanged);
    delete impl;
    if (wasPlaying && cb) cb(false);
}

bool SoundFilePlayer::isPlaying() const { return m_impl != nullptr && m_impl->playing.load(); }

}
