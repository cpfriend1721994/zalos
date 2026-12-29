#include "z_media_player.h"

#include "ffmpeg_lazy.h"
#include "miniaudio_engine.h"
#include "network/safe_network_access_manager.h"
#include "z_video_frame.h"

#include <QDebug>
#include <QMetaObject>
#include <QMutexLocker>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QThread>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <deque>

namespace Zalos::Core::Media {

namespace {

constexpr int kOutSampleRate = 48000;
constexpr int kOutChannels = 2;
constexpr size_t kMaxRingSamples = kOutSampleRate * kOutChannels * 2;
constexpr size_t kMaxAudioPackets = 96;
constexpr size_t kMaxVideoPackets = 96;
constexpr int kMaxDecodeThreads = 4;

using SteadyClock = std::chrono::steady_clock;

qint64 nowSteadyMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(SteadyClock::now().time_since_epoch()).count();
}

struct RingBuffer {
    std::mutex mutex;
    std::vector<float> buf;
    size_t readPos{0};
    size_t writePos{0};
    size_t count{0};
    quint64 framesConsumed{0};
    qint64 lastPullSteadyMs{0};

    explicit RingBuffer(size_t capacity) : buf(capacity, 0.0f) {}

    void clear() {
        std::lock_guard lock(mutex);
        readPos = writePos = count = 0;
        framesConsumed = 0;
        lastPullSteadyMs = 0;
    }

    size_t push(const float* data, size_t samples) {
        std::lock_guard lock(mutex);
        const size_t n = std::min(samples, buf.size() - count);
        for (size_t i = 0; i < n; ++i) {
            buf[writePos] = data[i];
            writePos = (writePos + 1) % buf.size();
        }
        count += n;
        return n;
    }

    size_t pop(float* out, size_t samples, float gain, bool paused) {
        std::lock_guard lock(mutex);
        if (paused) return 0;
        const size_t n = std::min(samples, count);
        for (size_t i = 0; i < n; ++i) {
            out[i] = buf[readPos] * gain;
            readPos = (readPos + 1) % buf.size();
        }
        count -= n;
        if (n > 0) {
            framesConsumed += n / kOutChannels;
            lastPullSteadyMs = nowSteadyMs();
        }
        return n;
    }

    size_t available() {
        std::lock_guard lock(mutex);
        return count;
    }

    quint64 framesPushed() {
        std::lock_guard lock(mutex);
        return framesConsumed + count / kOutChannels;
    }

    std::pair<quint64, qint64> clockSnapshot() {
        std::lock_guard lock(mutex);
        return {framesConsumed, lastPullSteadyMs};
    }
};

struct QueuedPacket {
    AVPacket* pkt{nullptr};
    quint64 serial{0};
    bool flush{false};
};

class PacketQueue {
public:
    PacketQueue(const FFmpegApi& ff, size_t maxSize) : m_ff(ff), m_maxSize(maxSize) {}

    ~PacketQueue() { clear(); }

    void clear() {
        std::lock_guard lock(m_mutex);
        while (!m_queue.empty()) {
            if (m_queue.front().pkt) m_ff.av_packet_free(&m_queue.front().pkt);
            m_queue.pop_front();
        }
        m_cvNotFull.notify_all();
    }

    void close() {
        std::lock_guard lock(m_mutex);
        m_closed = true;
        m_cvNotEmpty.notify_all();
        m_cvNotFull.notify_all();
    }

    void setEof(bool eof) {
        std::lock_guard lock(m_mutex);
        m_eof = eof;
        m_cvNotEmpty.notify_all();
    }

    void pushFlush(quint64 serial) {
        std::lock_guard lock(m_mutex);
        while (!m_queue.empty()) {
            if (m_queue.front().pkt) m_ff.av_packet_free(&m_queue.front().pkt);
            m_queue.pop_front();
        }
        m_eof = false;
        m_queue.push_back({nullptr, serial, true});
        m_cvNotEmpty.notify_all();
        m_cvNotFull.notify_all();
    }

    bool push(AVPacket* src, quint64 serial, const std::atomic<bool>& stopFlag) {
        AVPacket* copy = m_ff.av_packet_alloc();
        if (!copy) return false;
        m_ff.av_packet_move_ref(copy, src);
        std::unique_lock lock(m_mutex);
        m_cvNotFull.wait(lock, [&]() {
            return m_closed || stopFlag.load() || m_queue.size() < m_maxSize;
        });
        if (m_closed || stopFlag.load()) {
            m_ff.av_packet_free(&copy);
            return false;
        }
        m_queue.push_back({copy, serial, false});
        m_cvNotEmpty.notify_one();
        return true;
    }

    bool pop(QueuedPacket& out, bool& gotEof, bool& closed, const std::atomic<bool>& stopFlag,
             const std::atomic<bool>& paused) {
        gotEof = false;
        closed = false;
        std::unique_lock lock(m_mutex);
        m_cvNotEmpty.wait(lock, [&]() {
            return m_closed || stopFlag.load() || (!paused.load() && (!m_queue.empty() || m_eof));
        });
        if (m_closed || stopFlag.load()) {
            closed = m_closed;
            return false;
        }
        if (m_queue.empty()) {
            gotEof = m_eof;
            return false;
        }
        out = m_queue.front();
        m_queue.pop_front();
        m_cvNotFull.notify_one();
        return true;
    }

    void wakeAll() {
        std::lock_guard lock(m_mutex);
        m_cvNotEmpty.notify_all();
        m_cvNotFull.notify_all();
    }

    bool isFull() {
        std::lock_guard lock(m_mutex);
        return m_queue.size() >= m_maxSize;
    }

    bool isEmpty() {
        std::lock_guard lock(m_mutex);
        return m_queue.empty();
    }

private:
    const FFmpegApi& m_ff;
    size_t m_maxSize{32};
    std::mutex m_mutex;
    std::condition_variable m_cvNotEmpty;
    std::condition_variable m_cvNotFull;
    std::deque<QueuedPacket> m_queue;
    bool m_closed{false};
    bool m_eof{false};
};

struct MasterClock {
    std::mutex mutex;
    qint64 baseMediaMs{0};
    qint64 baseWallMs{0};
    bool hasAudioBase{false};
    qint64 audioBaseMediaMs{0};
    quint64 audioBaseFrames{0};
    double rate{1.0};

    void reset(qint64 mediaMs, double playbackRate) {
        std::lock_guard lock(mutex);
        baseMediaMs = mediaMs;
        baseWallMs = nowSteadyMs();
        hasAudioBase = false;
        audioBaseMediaMs = mediaMs;
        audioBaseFrames = 0;
        rate = playbackRate;
    }

    void anchorAudio(qint64 mediaMs, quint64 frame, double playbackRate) {
        std::lock_guard lock(mutex);
        if (!hasAudioBase) {
            hasAudioBase = true;
            audioBaseMediaMs = mediaMs;
            audioBaseFrames = frame;
        }
        rate = playbackRate;
    }

    void onResume(qint64 pausedAtMs, double playbackRate) {
        std::lock_guard lock(mutex);
        baseMediaMs = pausedAtMs;
        baseWallMs = nowSteadyMs();
        hasAudioBase = false;
        rate = playbackRate;
    }

    qint64 currentMs(RingBuffer& ring, bool audioRunning, double playbackRate) {
        const auto [frames, lastPullMs] = ring.clockSnapshot();
        const qint64 nowMs = nowSteadyMs();
        std::lock_guard lock(mutex);
        if (audioRunning && hasAudioBase && lastPullMs > 0 && (nowMs - lastPullMs) < 200) {
            const qint64 delta = qint64(frames) - qint64(audioBaseFrames);
            const qint64 sincePull = std::clamp<qint64>(nowMs - lastPullMs, 0, 60);
            const qint64 ms = audioBaseMediaMs
                + qint64(double(delta) * 1000.0 * playbackRate / kOutSampleRate)
                + qint64(double(sincePull) * playbackRate);
            baseMediaMs = ms;
            baseWallMs = nowMs;
            return ms;
        }
        const qint64 elapsed = std::max<qint64>(0, nowMs - baseWallMs);
        return baseMediaMs + qint64(double(elapsed) * playbackRate);
    }
};

struct MemoryReader {
    const uchar* data{nullptr};
    int64_t size{0};
    int64_t pos{0};
};

int readMemory(void* opaque, uint8_t* buf, int bufSize) {
    auto* r = static_cast<MemoryReader*>(opaque);
    if (!r || !r->data || r->pos >= r->size) return AVERROR_EOF;
    const int64_t n = std::min<int64_t>(bufSize, r->size - r->pos);
    std::memcpy(buf, r->data + r->pos, size_t(n));
    r->pos += n;
    return int(n);
}

int64_t seekMemory(void* opaque, int64_t offset, int whence) {
    auto* r = static_cast<MemoryReader*>(opaque);
    if (!r) return -1;
    if (whence == AVSEEK_SIZE) return r->size;
    int64_t target = r->pos;
    if (whence == SEEK_SET) target = offset;
    else if (whence == SEEK_CUR) target = r->pos + offset;
    else if (whence == SEEK_END) target = r->size + offset;
    else return -1;
    if (target < 0 || target > r->size) return -1;
    r->pos = target;
    return target;
}

ZVideoFrame::ColorSpace toColorSpace(enum AVColorSpace cs) {
    switch (cs) {
    case AVCOL_SPC_BT709: return ZVideoFrame::ColorSpace::BT709;
    case AVCOL_SPC_BT470BG:
    case AVCOL_SPC_SMPTE170M: return ZVideoFrame::ColorSpace::BT601;
    default: return ZVideoFrame::ColorSpace::Undefined;
    }
}

ZVideoFrame::ColorRange toColorRange(enum AVColorRange cr) {
    return cr == AVCOL_RANGE_JPEG ? ZVideoFrame::ColorRange::Full : ZVideoFrame::ColorRange::Limited;
}

QString ffError(const FFmpegApi& api, int code) {
    char buf[128]{};
    if (api.av_strerror && api.av_strerror(code, buf, sizeof(buf)) == 0) {
        return QString::fromUtf8(buf);
    }
    return QStringLiteral("media_error_%1").arg(code);
}

qint64 frameTimestampMs(const FFmpegApi& ff, const AVFrame* frame, AVRational timeBase, qint64 fallbackMs) {
    int64_t ts = AV_NOPTS_VALUE;
    if (ff.av_frame_get_best_effort_timestamp) ts = ff.av_frame_get_best_effort_timestamp(frame);
    if (ts == AV_NOPTS_VALUE) ts = frame->pts;
    if (ts == AV_NOPTS_VALUE) ts = frame->pkt_dts;
    if (ts == AV_NOPTS_VALUE) return fallbackMs;
    return ff.av_rescale_q(ts, timeBase, AVRational{1, 1000});
}

}

ZMediaPlayer::ZMediaPlayer(QObject* parent) : QObject(parent) {}

ZMediaPlayer::~ZMediaPlayer() {
    cancelDownload();
    stopWorker();
}

void ZMediaPlayer::setSource(const QUrl& source) {
    if (m_source == source) return;
    stop();
    m_source = source;
    m_cachedMemory.clear();
    m_positionMs.store(0);
    m_durationMs.store(0);
    m_seekable.store(false);
    m_error = NoError;
    m_errorString.clear();
    emit errorChanged();
    emit durationChanged(0);
    emit positionChanged(0);
    emit seekableChanged();
    emit sourceChanged();
    setStatus(source.isEmpty() ? NoMedia : LoadedMedia);
}

void ZMediaPlayer::setMuted(bool muted) {
    if (m_muted.exchange(muted) == muted) return;
    emit mutedChanged();
}

void ZMediaPlayer::setVolume(qreal volume) {
    const double clamped = std::clamp(double(volume), 0.0, 1.0);
    if (qFuzzyCompare(1.0 + m_volume.load(), 1.0 + clamped)) return;
    m_volume.store(clamped);
    emit volumeChanged();
}

void ZMediaPlayer::setPlaybackRate(qreal rate) {
    const double clamped = std::clamp(double(rate), 0.25, 4.0);
    if (qFuzzyCompare(m_playbackRate.load(), clamped)) return;
    m_playbackRate.store(clamped);
    emit playbackRateChanged();
}

void ZMediaPlayer::setLoops(int loops) {
    if (m_loops.exchange(loops) == loops) return;
    emit loopsChanged();
}

void ZMediaPlayer::setPosition(qint64 positionMs) {
    const qint64 target = qMax<qint64>(0, positionMs);
    m_positionMs.store(target);
    m_seekTargetMs.store(target);
    wakeWorker();
    emit positionChanged(target);
}

ZVideoSink* ZMediaPlayer::resolvedSink() const {
    if (!m_videoOutput) return nullptr;
    if (auto* direct = qobject_cast<ZVideoSink*>(m_videoOutput.data())) return direct;
    const QVariant prop = m_videoOutput->property("videoSink");
    return prop.value<ZVideoSink*>();
}

void ZMediaPlayer::setVideoOutput(QObject* output) {
    if (m_videoOutput.data() == output) return;
    m_videoOutput = output;
    ZVideoSink* nextSink = resolvedSink();
    {
        QMutexLocker lock(&m_sinkMutex);
        m_sink = nextSink;
    }
    emit videoOutputChanged();
}

void ZMediaPlayer::setState(PlaybackState state) {
    if (m_playbackState == state) return;
    m_playbackState = state;
    emit playbackStateChanged(state);
}

void ZMediaPlayer::setStatus(MediaStatus status) {
    if (m_mediaStatus == status) return;
    m_mediaStatus = status;
    emit mediaStatusChanged(status);
}

void ZMediaPlayer::setError(Error err, const QString& text) {
    m_error = err;
    m_errorString = text;
    emit errorChanged();
    if (err != NoError) {
        setStatus(InvalidMedia);
        emit errorOccurred(err, text);
    }
}

void ZMediaPlayer::cancelDownload() {
    if (m_reply) {
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
}

void ZMediaPlayer::wakeWorker() {
    { std::lock_guard lock(m_wakeMutex); }
    m_wakeCv.notify_all();
}

void ZMediaPlayer::stopWorker() {
    ++m_generation;
    m_stopFlag.store(true);
    m_paused.store(false);
    wakeWorker();
    if (m_worker.joinable()) m_worker.join();
    m_stopFlag.store(false);
}

void ZMediaPlayer::fetchRemote(const QUrl& url) {
    cancelDownload();
    if (!m_nam) m_nam = new Network::SafeNetworkAccessManager(this);
    setStatus(LoadingMedia);
    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(20000);
    m_reply = m_nam->get(req);
    QNetworkReply* reply = m_reply.data();
    const quint64 gen = m_generation.load();
    connect(reply, &QNetworkReply::finished, this, [this, reply, gen]() {
        if (m_reply == reply) m_reply = nullptr;
        reply->deleteLater();
        if (gen != m_generation.load() || m_playbackState == StoppedState) return;
        if (reply->error() != QNetworkReply::NoError) {
            setState(StoppedState);
            setError(ResourceError, reply->errorString());
            return;
        }
        m_cachedMemory = reply->readAll();
        if (m_cachedMemory.isEmpty()) {
            setState(StoppedState);
            setError(ResourceError, QStringLiteral("empty_media"));
            return;
        }
        if (m_playPending) {
            m_playPending = false;
            startWorker(QString(), m_cachedMemory);
        }
    });
}

void ZMediaPlayer::play() {
    if (m_source.isEmpty()) return;
    if (m_playbackState == PausedState && m_worker.joinable()) {
        m_paused.store(false);
        setState(PlayingState);
        wakeWorker();
        return;
    }
    if (m_playbackState == PlayingState && (m_worker.joinable() || m_reply)) return;
    stopWorker();
    m_error = NoError;
    m_errorString.clear();
    emit errorChanged();
    {
        QMutexLocker lock(&m_sinkMutex);
        m_sink = resolvedSink();
    }
    m_paused.store(false);
    setState(PlayingState);
    if (m_source.isLocalFile()) {
        startWorker(m_source.toLocalFile(), {});
    } else if (m_source.scheme().isEmpty()) {
        startWorker(m_source.toString(), {});
    } else if (!m_cachedMemory.isEmpty()) {
        startWorker(QString(), m_cachedMemory);
    } else {
        m_playPending = true;
        fetchRemote(m_source);
    }
}

void ZMediaPlayer::pause() {
    if (m_playbackState != PlayingState) return;
    m_paused.store(true);
    wakeWorker();
    setState(PausedState);
}

void ZMediaPlayer::stop() {
    m_playPending = false;
    cancelDownload();
    stopWorker();
    m_positionMs.store(0);
    ZVideoSink* sink = nullptr;
    {
        QMutexLocker lock(&m_sinkMutex);
        sink = m_sink.data();
    }
    if (sink) sink->setVideoFrame(ZVideoFrame());
    setState(StoppedState);
    emit positionChanged(0);
}

void ZMediaPlayer::startWorker(const QString& localPath, QByteArray memoryData) {
    const quint64 gen = ++m_generation;
    m_stopFlag.store(false);
    m_paused.store(false);
    m_seekTargetMs.store(-1);
    setStatus(LoadingMedia);
    m_worker = std::thread(&ZMediaPlayer::workerMain, this, localPath, std::move(memoryData), gen);
}

void ZMediaPlayer::workerMain(QString localPath, QByteArray memoryData, quint64 gen) {
    const FFmpegApi& ff = loadFFmpeg();
    if (!ff.loaded) {
        QMetaObject::invokeMethod(this, [this, gen, err = ff.error]() {
            if (gen != m_generation.load()) return;
            setState(StoppedState);
            setError(ResourceError, err);
        }, Qt::QueuedConnection);
        return;
    }

    AVFormatContext* fmt = nullptr;
    AVIOContext* avio = nullptr;
    MemoryReader reader;
    int openRc = 0;

    if (!localPath.isEmpty()) {
        openRc = ff.avformat_open_input(&fmt, localPath.toUtf8().constData(), nullptr, nullptr);
    } else {
        reader.data = reinterpret_cast<const uchar*>(memoryData.constData());
        reader.size = memoryData.size();
        auto* ioBuf = static_cast<unsigned char*>(ff.av_malloc(65536));
        avio = ff.avio_alloc_context(ioBuf, 65536, 0, &reader, &readMemory, nullptr, &seekMemory);
        fmt = ff.avformat_alloc_context();
        if (!avio || !fmt) {
            if (avio) ff.avio_context_free(&avio);
            if (fmt) ff.avformat_free_context(fmt);
            openRc = AVERROR(ENOMEM);
        } else {
            fmt->pb = avio;
            openRc = ff.avformat_open_input(&fmt, nullptr, nullptr, nullptr);
        }
    }

    auto cleanupFormat = [&]() {
        if (fmt) ff.avformat_close_input(&fmt);
        if (avio) {
            if (avio->buffer) ff.av_free(avio->buffer);
            ff.avio_context_free(&avio);
        }
    };

    if (openRc < 0 || !fmt) {
        cleanupFormat();
        QMetaObject::invokeMethod(this, [this, gen, err = ffError(ff, openRc)]() {
            if (gen != m_generation.load()) return;
            setState(StoppedState);
            setError(ResourceError, err);
        }, Qt::QueuedConnection);
        return;
    }

    if (ff.avformat_find_stream_info(fmt, nullptr) < 0) {
        cleanupFormat();
        QMetaObject::invokeMethod(this, [this, gen]() {
            if (gen != m_generation.load()) return;
            setState(StoppedState);
            setError(FormatError, QStringLiteral("stream_info_failed"));
        }, Qt::QueuedConnection);
        return;
    }

    const AVCodec* audioCodec = nullptr;
    const AVCodec* videoCodec = nullptr;
    const int audioIdx = ff.av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, &audioCodec, 0);
    const int videoIdx = ff.av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &videoCodec, 0);
    if (audioIdx < 0 && videoIdx < 0) {
        cleanupFormat();
        QMetaObject::invokeMethod(this, [this, gen]() {
            if (gen != m_generation.load()) return;
            setState(StoppedState);
            setError(FormatError, QStringLiteral("no_playable_stream"));
        }, Qt::QueuedConnection);
        return;
    }

    AVCodecContext* audioCtx = nullptr;
    AVCodecContext* videoCtx = nullptr;
    auto closeCodecs = [&]() {
        if (audioCtx) ff.avcodec_free_context(&audioCtx);
        if (videoCtx) ff.avcodec_free_context(&videoCtx);
    };

    if (audioIdx >= 0 && audioCodec) {
        audioCtx = ff.avcodec_alloc_context3(audioCodec);
        if (!audioCtx || ff.avcodec_parameters_to_context(audioCtx, fmt->streams[audioIdx]->codecpar) < 0
            || ff.avcodec_open2(audioCtx, audioCodec, nullptr) < 0) {
            qWarning() << "ZMediaPlayer audio decoder open failed";
            ff.avcodec_free_context(&audioCtx);
        }
    }

    if (videoIdx >= 0 && videoCodec) {
        videoCtx = ff.avcodec_alloc_context3(videoCodec);
        if (videoCtx && ff.avcodec_parameters_to_context(videoCtx, fmt->streams[videoIdx]->codecpar) >= 0) {
            videoCtx->thread_count = qBound(1, QThread::idealThreadCount() / 2, kMaxDecodeThreads);
            videoCtx->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;
            if (ff.avcodec_open2(videoCtx, videoCodec, nullptr) < 0) {
                qWarning() << "ZMediaPlayer video decoder open failed";
                ff.avcodec_free_context(&videoCtx);
            }
        } else {
            qWarning() << "ZMediaPlayer video decoder open failed";
            ff.avcodec_free_context(&videoCtx);
        }
    }

    if (!audioCtx && !videoCtx) {
        closeCodecs();
        cleanupFormat();
        QMetaObject::invokeMethod(this, [this, gen]() {
            if (gen != m_generation.load()) return;
            setState(StoppedState);
            setError(FormatError, QStringLiteral("codec_open_failed"));
        }, Qt::QueuedConnection);
        return;
    }

    const qint64 durMs = fmt->duration > 0 ? (fmt->duration / (AV_TIME_BASE / 1000)) : 0;
    m_durationMs.store(durMs);
    m_seekable.store(durMs > 0);
    QMetaObject::invokeMethod(this, [this, gen, durMs]() {
        if (gen != m_generation.load()) return;
        emit durationChanged(durMs);
        emit seekableChanged();
        setStatus(BufferedMedia);
    }, Qt::QueuedConnection);

    RingBuffer ring(kMaxRingSamples);
    Audio::PlaybackStream audioOut;
    std::atomic<bool> audioRunning{false};
    if (audioCtx) {
        audioRunning = audioOut.start(kOutSampleRate, kOutChannels, [this, &ring](float* out, quint32 frames) -> quint32 {
            const float gain = m_muted.load() ? 0.0f : float(m_volume.load());
            const size_t popped = ring.pop(out, size_t(frames) * kOutChannels, gain, m_paused.load());
            return quint32(popped / kOutChannels);
        });
        if (!audioRunning) qWarning() << "ZMediaPlayer audio output unavailable, continuing with wall clock";
    }

    MasterClock clock;
    clock.reset(0, m_playbackRate.load());
    PacketQueue audioQueue(ff, kMaxAudioPackets);
    PacketQueue videoQueue(ff, kMaxVideoPackets);
    std::atomic<quint64> seekSerial{1};
    std::atomic<bool> audioDone{audioCtx == nullptr};
    std::atomic<bool> videoDone{videoCtx == nullptr};
    std::atomic<qint64> lastReportedMs{-1};
    std::atomic<qint64> lastEmitSteadyMs{0};

    std::atomic<bool> clockHeld{false};

    auto onHold = [&]() { return m_paused.load() || clockHeld.load(); };
    auto waitForResume = [&](quint64 serial) {
        std::unique_lock lock(m_wakeMutex);
        m_wakeCv.wait(lock, [&]() { return m_stopFlag.load() || !onHold() || serial != seekSerial.load(); });
    };

    auto emitPos = [&](qint64 ms, bool force) {
        if (!force && m_paused.load()) return;
        if (durMs > 0) ms = std::clamp<qint64>(ms, 0, durMs);
        else ms = qMax<qint64>(0, ms);
        m_positionMs.store(ms);
        const qint64 nowMs = nowSteadyMs();
        if (!force && (ms == lastReportedMs.load() || nowMs - lastEmitSteadyMs.load() < 60)) return;
        lastReportedMs.store(ms);
        lastEmitSteadyMs.store(nowMs);
        QMetaObject::invokeMethod(this, [this, gen, ms]() {
            if (gen == m_generation.load() && (!m_paused.load() || ms == m_positionMs.load())) emit positionChanged(ms);
        }, Qt::QueuedConnection);
    };

    const AVRational audioTb = audioIdx >= 0 ? fmt->streams[audioIdx]->time_base : AVRational{1, 1000};
    const AVRational videoTb = videoIdx >= 0 ? fmt->streams[videoIdx]->time_base : AVRational{1, 1000};
    qint64 videoFrameDurMs = 33;
    if (videoIdx >= 0) {
        const AVRational fr = fmt->streams[videoIdx]->avg_frame_rate;
        if (fr.num > 0 && fr.den > 0) {
            videoFrameDurMs = std::clamp<qint64>(std::lround(1000.0 * double(fr.den) / double(fr.num)), 8, 100);
        }
    }

    std::thread audioThread;
    if (audioCtx) {
        audioThread = std::thread([&]() {
            AVFrame* frame = ff.av_frame_alloc();
            SwrContext* swr = nullptr;
            int swrSampleRate = 0;
            int swrFormat = -1;
            int swrChannels = 0;
            double swrRate = 0.0;
            quint64 localSerial = seekSerial.load();
            qint64 lastPtsMs = 0;

            auto ensureSwr = [&](const AVFrame* af) -> bool {
                const int inRate = af->sample_rate > 0 ? af->sample_rate : std::max(8000, audioCtx->sample_rate);
                const int inFmt = af->format;
                const int inChannels = af->ch_layout.nb_channels > 0 ? af->ch_layout.nb_channels
                                                                     : std::max(1, audioCtx->ch_layout.nb_channels);
                const double rate = m_playbackRate.load();
                if (swr && swrSampleRate == inRate && swrFormat == inFmt && swrChannels == inChannels
                    && std::abs(swrRate - rate) < 1e-4) {
                    return true;
                }
                if (swr) ff.swr_free(&swr);
                AVChannelLayout inLayout{};
                if (af->ch_layout.nb_channels > 0 && af->ch_layout.order != AV_CHANNEL_ORDER_UNSPEC) {
                    ff.av_channel_layout_copy(&inLayout, &af->ch_layout);
                } else {
                    ff.av_channel_layout_default(&inLayout, inChannels);
                }
                AVChannelLayout outLayout{};
                ff.av_channel_layout_default(&outLayout, kOutChannels);
                const int targetInRate = std::max(8000, int(std::lround(inRate * rate)));
                const int rc = ff.swr_alloc_set_opts2(&swr, &outLayout, AV_SAMPLE_FMT_FLT, kOutSampleRate,
                                                      &inLayout, static_cast<AVSampleFormat>(inFmt), targetInRate,
                                                      0, nullptr);
                ff.av_channel_layout_uninit(&outLayout);
                ff.av_channel_layout_uninit(&inLayout);
                if (rc < 0 || !swr || ff.swr_init(swr) < 0) {
                    ff.swr_free(&swr);
                    return false;
                }
                swrSampleRate = inRate;
                swrFormat = inFmt;
                swrChannels = inChannels;
                swrRate = rate;
                return true;
            };

            auto pushFrameSamples = [&](const AVFrame* af) {
                if (!ensureSwr(af)) return;
                const double rate = m_playbackRate.load();
                const int64_t delay = ff.swr_get_delay(swr, swrSampleRate);
                const int maxOut = std::max(
                    256,
                    int(std::ceil((af->nb_samples + delay) * double(kOutSampleRate)
                                  / std::max(1.0, double(swrSampleRate) * rate)))
                        + 32);
                std::vector<float> pcm(size_t(maxOut) * kOutChannels);
                uint8_t* dst[1] = {reinterpret_cast<uint8_t*>(pcm.data())};
                const int converted = ff.swr_convert(swr, dst, maxOut,
                                                     const_cast<const uint8_t**>(af->data), af->nb_samples);
                if (converted <= 0) return;
                const qint64 ptsMs = frameTimestampMs(ff, af, audioTb, lastPtsMs);
                lastPtsMs = ptsMs + qint64(double(af->nb_samples) * 1000.0 / std::max(1, swrSampleRate));
                if (audioRunning) {
                    clock.anchorAudio(ptsMs, ring.framesPushed(), rate);
                }
                size_t offset = 0;
                const size_t total = size_t(converted) * kOutChannels;
                while (offset < total && !m_stopFlag.load() && localSerial == seekSerial.load()) {
                    if (onHold()) {
                        waitForResume(localSerial);
                        continue;
                    }
                    if (!audioRunning) {
                        const qint64 clockMs = clock.currentMs(ring, false, rate);
                        const qint64 waitMs = ptsMs - clockMs;
                        if (waitMs > 2) {
                            std::unique_lock lock(m_wakeMutex);
                            m_wakeCv.wait_for(lock, std::chrono::milliseconds(std::min<qint64>(waitMs, 100)));
                            continue;
                        }
                        break;
                    }
                    const size_t pushed = ring.push(pcm.data() + offset, total - offset);
                    offset += pushed;
                    if (offset < total) {
                        std::unique_lock lock(m_wakeMutex);
                        m_wakeCv.wait_for(lock, std::chrono::milliseconds(8));
                    }
                }
                if (videoCtx == nullptr && localSerial == seekSerial.load()) {
                    emitPos(clock.currentMs(ring, audioRunning, rate), false);
                }
            };

            while (!m_stopFlag.load()) {
                QueuedPacket qp;
                bool gotEof = false;
                bool closed = false;
                if (!audioQueue.pop(qp, gotEof, closed, m_stopFlag, m_paused)) {
                    if (closed) break;
                    if (gotEof) {
                        while (audioRunning && !m_stopFlag.load() && ring.available() > 0 && localSerial == seekSerial.load()) {
                            if (onHold()) {
                                waitForResume(localSerial);
                                continue;
                            }
                            if (videoCtx == nullptr) emitPos(clock.currentMs(ring, true, m_playbackRate.load()), false);
                            std::unique_lock lock(m_wakeMutex);
                            m_wakeCv.wait_for(lock, std::chrono::milliseconds(15));
                        }
                        audioDone.store(true);
                        m_wakeCv.notify_all();
                        std::unique_lock lock(m_wakeMutex);
                        m_wakeCv.wait_for(lock, std::chrono::milliseconds(20));
                        if (!audioQueue.isEmpty()) audioDone.store(false);
                    }
                    continue;
                }
                if (qp.flush) {
                    ff.avcodec_flush_buffers(audioCtx);
                    if (swr) ff.swr_free(&swr);
                    localSerial = qp.serial;
                    audioDone.store(false);
                    continue;
                }
                if (qp.serial != seekSerial.load()) {
                    if (qp.pkt) ff.av_packet_free(&qp.pkt);
                    continue;
                }
                audioDone.store(false);
                if (ff.avcodec_send_packet(audioCtx, qp.pkt) >= 0) {
                    while (!m_stopFlag.load() && localSerial == seekSerial.load()
                           && ff.avcodec_receive_frame(audioCtx, frame) >= 0) {
                        pushFrameSamples(frame);
                        ff.av_frame_unref(frame);
                    }
                }
                if (qp.pkt) ff.av_packet_free(&qp.pkt);
            }
            if (swr) ff.swr_free(&swr);
            if (frame) ff.av_frame_free(&frame);
            audioDone.store(true);
        });
    }

    std::thread videoThread;
    if (videoCtx) {
        videoThread = std::thread([&]() {
            AVFrame* frame = ff.av_frame_alloc();
            SwsContext* sws = nullptr;
            int swsW = 0;
            int swsH = 0;
            AVPixelFormat swsFmt = AV_PIX_FMT_NONE;
            quint64 localSerial = seekSerial.load();
            qint64 lastPtsMs = 0;

            auto dispatchVideo = [&](AVFrame* vf) {
                const int w = vf->width;
                const int h = vf->height;
                if (w <= 0 || h <= 0) return;
                ZVideoFrame zf;
                if (vf->format == AV_PIX_FMT_YUV420P || vf->format == AV_PIX_FMT_YUVJ420P) {
                    const auto range = vf->format == AV_PIX_FMT_YUVJ420P
                        ? ZVideoFrame::ColorRange::Full
                        : toColorRange(vf->color_range);
                    zf = ZVideoFrame::fromYuv420p(QSize(w, h), vf->data[0], vf->linesize[0],
                                                  vf->data[1], vf->linesize[1],
                                                  vf->data[2], vf->linesize[2],
                                                  toColorSpace(vf->colorspace), range);
                } else if (vf->format == AV_PIX_FMT_NV12) {
                    zf = ZVideoFrame::fromNv12(QSize(w, h), vf->data[0], vf->linesize[0],
                                               vf->data[1], vf->linesize[1],
                                               toColorSpace(vf->colorspace), toColorRange(vf->color_range));
                } else {
                    const auto srcFmt = static_cast<AVPixelFormat>(vf->format);
                    if (!sws || swsW != w || swsH != h || swsFmt != srcFmt) {
                        if (sws) ff.sws_freeContext(sws);
                        sws = ff.sws_getContext(w, h, srcFmt, w, h, AV_PIX_FMT_YUV420P,
                                                SWS_BILINEAR, nullptr, nullptr, nullptr);
                        swsW = w;
                        swsH = h;
                        swsFmt = srcFmt;
                    }
                    if (sws) {
                        ZVideoFrame dst(QSize(w, h), ZVideoFrame::PixelFormat::YUV420P,
                                        toColorSpace(vf->colorspace), toColorRange(vf->color_range));
                        uint8_t* dstData[3] = {dst.writableBits(0), dst.writableBits(1), dst.writableBits(2)};
                        int dstStride[3] = {dst.bytesPerLine(0), dst.bytesPerLine(1), dst.bytesPerLine(2)};
                        ff.sws_scale(sws, vf->data, vf->linesize, 0, h, dstData, dstStride);
                        zf = dst;
                    }
                }
                if (!zf.isValid()) return;
                QPointer<ZVideoSink> sink;
                {
                    QMutexLocker lock(&m_sinkMutex);
                    sink = m_sink;
                }
                if (!sink) return;
                QMetaObject::invokeMethod(sink.data(), [sink, zf]() {
                    if (sink) sink->setVideoFrame(zf);
                }, Qt::QueuedConnection);
            };

            while (!m_stopFlag.load()) {
                QueuedPacket qp;
                bool gotEof = false;
                bool closed = false;
                if (!videoQueue.pop(qp, gotEof, closed, m_stopFlag, m_paused)) {
                    if (closed) break;
                    if (gotEof) {
                        videoDone.store(true);
                        m_wakeCv.notify_all();
                        std::unique_lock lock(m_wakeMutex);
                        m_wakeCv.wait_for(lock, std::chrono::milliseconds(20));
                        if (!videoQueue.isEmpty()) videoDone.store(false);
                    }
                    continue;
                }
                if (qp.flush) {
                    ff.avcodec_flush_buffers(videoCtx);
                    localSerial = qp.serial;
                    lastPtsMs = m_positionMs.load();
                    videoDone.store(false);
                    continue;
                }
                if (qp.serial != seekSerial.load()) {
                    if (qp.pkt) ff.av_packet_free(&qp.pkt);
                    continue;
                }
                videoDone.store(false);
                if (ff.avcodec_send_packet(videoCtx, qp.pkt) >= 0) {
                    while (!m_stopFlag.load() && localSerial == seekSerial.load()
                           && ff.avcodec_receive_frame(videoCtx, frame) >= 0) {
                        const qint64 ptsMs = frameTimestampMs(ff, frame, videoTb, lastPtsMs);
                        lastPtsMs = ptsMs + videoFrameDurMs;
                        const double rate = m_playbackRate.load();
                        while (!m_stopFlag.load() && localSerial == seekSerial.load()) {
                            if (onHold()) {
                                waitForResume(localSerial);
                                continue;
                            }
                            const qint64 clockMs = clock.currentMs(ring, audioRunning, rate);
                            const qint64 waitMs = ptsMs - clockMs;
                            if (waitMs > 2 && waitMs < 2000) {
                                std::unique_lock lock(m_wakeMutex);
                                m_wakeCv.wait_for(lock, std::chrono::milliseconds(std::min<qint64>(waitMs - 1, 15)));
                                continue;
                            }
                            if (waitMs >= -250) dispatchVideo(frame);
                            emitPos(ptsMs, false);
                            break;
                        }
                        ff.av_frame_unref(frame);
                    }
                }
                if (qp.pkt) ff.av_packet_free(&qp.pkt);
            }
            if (sws) ff.sws_freeContext(sws);
            if (frame) ff.av_frame_free(&frame);
            videoDone.store(true);
        });
    }

    AVPacket* pkt = ff.av_packet_alloc();
    int loopCount = 0;
    bool eof = false;
    bool wasPaused = false;

    auto performSeek = [&](qint64 targetMs) {
        const quint64 nextSerial = ++seekSerial;
        const int64_t ts = targetMs * (AV_TIME_BASE / 1000);
        ff.av_seek_frame(fmt, -1, ts, AVSEEK_FLAG_BACKWARD);
        ring.clear();
        clock.reset(targetMs, m_playbackRate.load());
        if (audioCtx) {
            audioDone.store(false);
            audioQueue.pushFlush(nextSerial);
        }
        if (videoCtx) {
            videoDone.store(false);
            videoQueue.pushFlush(nextSerial);
        }
        eof = false;
        emitPos(targetMs, true);
        wakeWorker();
    };

    while (!m_stopFlag.load()) {
        const bool paused = m_paused.load();
        if (paused != wasPaused) {
            wasPaused = paused;
            if (paused) clockHeld = true;
            if (audioRunning && !audioOut.setPaused(paused) && !paused) audioRunning = false;
            if (!paused) {
                clock.onResume(m_positionMs.load(), m_playbackRate.load());
                clockHeld = false;
            }
            audioQueue.wakeAll();
            videoQueue.wakeAll();
            wakeWorker();
        }

        const qint64 seekReq = m_seekTargetMs.exchange(-1);
        if (seekReq >= 0) performSeek(seekReq);

        if (paused) {
            std::unique_lock lock(m_wakeMutex);
            m_wakeCv.wait(lock, [this]() { return m_stopFlag.load() || !m_paused.load() || m_seekTargetMs.load() >= 0; });
            continue;
        }

        if (eof) {
            if (audioDone.load() && videoDone.load()) {
                const int maxLoops = m_loops.load();
                if (maxLoops == Infinite || loopCount + 1 < maxLoops) {
                    ++loopCount;
                    performSeek(0);
                    continue;
                }
                emitPos(durMs > 0 ? durMs : m_positionMs.load(), true);
                break;
            }
            std::unique_lock lock(m_wakeMutex);
            m_wakeCv.wait_for(lock, std::chrono::milliseconds(15));
            continue;
        }

        if ((audioCtx && audioQueue.isFull()) || (videoCtx && videoQueue.isFull())) {
            std::unique_lock lock(m_wakeMutex);
            m_wakeCv.wait_for(lock, std::chrono::milliseconds(10));
            continue;
        }

        const int readRc = ff.av_read_frame(fmt, pkt);
        if (readRc < 0) {
            eof = true;
            if (audioCtx) audioQueue.setEof(true);
            if (videoCtx) videoQueue.setEof(true);
            continue;
        }

        const quint64 curSerial = seekSerial.load();
        if (pkt->stream_index == audioIdx && audioCtx) {
            audioQueue.push(pkt, curSerial, m_stopFlag);
        } else if (pkt->stream_index == videoIdx && videoCtx) {
            videoQueue.push(pkt, curSerial, m_stopFlag);
        } else {
            ff.av_packet_unref(pkt);
        }
    }

    audioQueue.close();
    videoQueue.close();
    m_wakeCv.notify_all();
    if (audioThread.joinable()) audioThread.join();
    if (videoThread.joinable()) videoThread.join();
    audioOut.stop();
    if (pkt) ff.av_packet_free(&pkt);
    closeCodecs();
    cleanupFormat();

    if (!m_stopFlag.load()) {
        QMetaObject::invokeMethod(this, [this, gen]() {
            if (gen != m_generation.load()) return;
            setStatus(EndOfMedia);
            setState(StoppedState);
        }, Qt::QueuedConnection);
    }
}

}
