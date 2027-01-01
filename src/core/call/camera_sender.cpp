#include "camera_sender.h"
#include "platform_camera.h"
#include "portal_screen_cast.h"

#include <QGuiApplication>
#include <QMutexLocker>
#include <QThread>
#include <QTimer>

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <utility>

namespace Zalos::Core::Call {

namespace {

QSize screenEncodeSize(const QSize& source, int maxSide, int maxShort) {
    return ScreenGrabber::screenEncodeSize(source, maxSide, maxShort);
}

Media::ZVideoFrame previewFrameFor(const QImage& img) {
    if (img.isNull()) return {};
    constexpr int kPreviewMaxSide = 640;
    QImage scaled = (img.width() > kPreviewMaxSide || img.height() > kPreviewMaxSide)
        ? img.scaled(kPreviewMaxSide, kPreviewMaxSide, Qt::KeepAspectRatio, Qt::FastTransformation)
        : img;
    return Media::ZVideoFrame::fromImage(scaled);
}

}

CameraSender::CameraSender(QObject* parent) : QObject(parent) {
    m_clock.start();
}

CameraSender::~CameraSender() {
    stop();
}

bool CameraSender::cameraAvailable() {
    return platformCameraAvailable();
}

bool CameraSender::running() const {
    return m_camera && m_camera->isOpen();
}

bool CameraSender::screenAvailable() {
    return QGuiApplication::primaryScreen() != nullptr || PortalScreenCast::available();
}

QImage CameraSender::stitchScreenCaptures(const ScreenParts& parts, int maxSide, int maxShort) {
    return ScreenGrabber::stitchScreenCaptures(parts, maxSide, maxShort);
}

QString CameraSender::previewOf(const ScreenParts& parts) {
    return ScreenGrabber::previewOf(parts);
}

bool CameraSender::frameDue(qint64 nowMs, qint64 dueMs, int fps) {
    if (dueMs < 0) return true;
    const qint64 interval = 1000 / qBound(1, fps, 60);
    return nowMs >= dueMs - interval / 2;
}

qint64 CameraSender::nextFrameDue(qint64 nowMs, qint64 dueMs, int fps) {
    const qint64 interval = 1000 / qBound(1, fps, 60);
    if (dueMs < 0 || nowMs - dueMs >= interval) return nowMs + interval;
    return dueMs + interval;
}

int CameraSender::pickCameraFormat(const QList<CameraFormatChoice>& formats, bool wantBig) {
    const qint64 targetArea = wantBig ? (1280 * 720) : (640 * 360);
    int best = -1;
    qint64 bestScore = std::numeric_limits<qint64>::max();
    for (int i = 0; i < formats.size(); ++i) {
        const CameraFormatChoice& f = formats.at(i);
        const int w = f.size.width();
        const int h = f.size.height();
        if (w <= 0 || h <= 0 || w > 1280 || h > 720) continue;
        const bool slow = f.maxFps > 0.0f && f.maxFps < float(kMinCameraFps);
        const qint64 score = (slow ? 100000000LL : 0LL) + qint64(f.pixelRank) * 500000 + std::abs(qint64(w) * h - targetArea);
        if (score < bestScore) {
            bestScore = score;
            best = i;
        }
    }
    return best;
}

QString CameraSender::encodePreviewDataUrl(const QImage& image) {
    return ScreenGrabber::encodePreviewDataUrl(image);
}

bool CameraSender::encoderAvailable() {
    return OpenH264::instance().available();
}

void CameraSender::ensureEncodeThread() {
    if (m_encodeThread) return;
    m_encodeThread = new QThread(this);
    m_encodeThread->setObjectName(QStringLiteral("zalos-cam-enc"));
    m_encodeWorker = new QObject;
    m_encodeWorker->moveToThread(m_encodeThread);
    connect(m_encodeThread, &QThread::finished, m_encodeWorker, &QObject::deleteLater);
    m_encodeBusy.store(false);
    m_encodeThread->start();
}

void CameraSender::stopEncodeThread() {
    if (m_encodeThread) {
        m_encodeThread->quit();
        m_encodeThread->wait();
        m_encodeThread->deleteLater();
        m_encodeThread = nullptr;
        m_encodeWorker = nullptr;
    }
    m_encodeBusy.store(false);
    m_previewBusy.store(false);
    m_composing = false;
    ++m_captureRun;
}

bool CameraSender::start(QString* error) {
    if (running()) return true;
    if (m_screenTimer || m_portalCast) stop();
    if (!encoderAvailable()) {
        if (error) *error = QStringLiteral("no_encoder");
        return false;
    }
    if (!m_camera) m_camera = createPlatformCamera(this);
    if (!m_camera) {
        if (error) *error = QStringLiteral("no_camera");
        return false;
    }
    bool wantBig = false;
    {
        QMutexLocker lock(&m_stateMutex);
        wantBig = m_camSize.width() > 640;
    }
    const QPointer<CameraSender> self(this);
    m_camera->setFrameCallback([this, self](const Media::ZVideoFrame& frame) {
        if (self) onCameraFrame(frame);
    });
    m_camera->setErrorCallback([this, self](const QString& reason) {
        if (!self) return;
        stop();
        emit failed(reason);
    });
    if (!m_camera->open(m_preferredCameraId, wantBig, error)) {
        return false;
    }

    m_lastCameraFrame = Media::ZVideoFrame();
    ensureEncodeThread();

    m_repeatTimer = new QTimer(this);
    m_repeatTimer->setInterval(250);
    connect(m_repeatTimer, &QTimer::timeout, this, [this]() {
        if (!running() || !m_encodingEnabled.load() || !m_lastCameraFrame.isValid() || m_lastFrameMs < 0) return;
        const qint64 now = m_clock.elapsed();
        if (now - m_lastFrameMs < 600) return;
        if (!claimEncoder()) return;
        postEncode(now, [this, held = m_lastCameraFrame, now]() { encodeFrame(held, now); });
    });
    m_repeatTimer->start();

    m_forceKey.store(true);
    {
        QMutexLocker lock(&m_stateMutex);
        m_screenContent = false;
        m_size = m_camSize;
        m_fps = m_camFps;
        m_bitrate = m_camBitrate;
        m_reopen = true;
    }
    m_lastFrameMs = -1;
    m_nextDueMs = -1;
    return true;
}

void CameraSender::onCameraFrame(const Media::ZVideoFrame& frame) {
    if (!frame.isValid()) return;
    m_lastCameraFrame = frame;
    if (m_preview) m_preview->setVideoFrame(frame);
    if (!m_encodingEnabled.load()) return;
    const qint64 now = m_clock.elapsed();
    int fps = 15;
    {
        QMutexLocker lock(&m_stateMutex);
        fps = m_fps;
    }
    if (!frameDue(now, m_nextDueMs, fps)) return;
    if (!claimEncoder()) return;
    m_nextDueMs = nextFrameDue(now, m_nextDueMs, fps);
    postEncode(now, [this, frame, now]() { encodeFrame(frame, now); });
}

bool CameraSender::claimEncoder() {
    return m_encodeWorker && !m_encodeBusy.exchange(true);
}

void CameraSender::postEncode(qint64 now, std::function<void()> encode) {
    m_lastFrameMs = now;
    QMetaObject::invokeMethod(m_encodeWorker, [this, encode = std::move(encode)]() {
        encode();
        m_encodeBusy.store(false);
    }, Qt::QueuedConnection);
}

void CameraSender::startWaylandGrab() {
    if (!m_screenTimer) return;
    const quint64 run = m_captureRun;
    const QPointer<CameraSender> self(this);
    m_grabber.startWaylandGrab(
        [this, self](std::function<void()> task) {
            if (!self || !m_encodeWorker) return;
            QMetaObject::invokeMethod(m_encodeWorker, std::move(task), Qt::QueuedConnection);
        },
        [this, self, run]() { return self && run == m_captureRun; });
}

CameraSender::ScreenParts CameraSender::grabScreens() const {
    return m_grabber.grabScreens();
}

void CameraSender::composeOffThread(const ScreenParts& parts) {
    int maxSide = 0;
    int maxShort = 0;
    {
        QMutexLocker lock(&m_stateMutex);
        maxSide = m_screenMaxSide;
        maxShort = m_screenMaxShort;
    }
    m_composing = true;
    QMetaObject::invokeMethod(m_encodeWorker, [this, parts, maxSide, maxShort, run = m_captureRun]() {
        const QImage composed = stitchScreenCaptures(parts, maxSide, maxShort);
        const size_t signature = sampledImageSignature(composed);
        QMetaObject::invokeMethod(this, [this, composed, signature, run]() {
            if (run != m_captureRun) return;
            m_composing = false;
            if (composed.isNull()) shareToolCapture();
            else shareCapture(composed, signature);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

bool CameraSender::screenCaptureExhausted() const {
    return m_grabber.exhausted();
}

void CameraSender::showPreview(const QImage& image) {
    if (!m_preview) return;
    if (!m_encodeWorker) {
        const Media::ZVideoFrame frame = previewFrameFor(image);
        if (frame.isValid()) m_preview->setVideoFrame(frame);
        return;
    }
    if (m_previewBusy.exchange(true)) return;
    QMetaObject::invokeMethod(m_encodeWorker, [this, image]() {
        const Media::ZVideoFrame frame = previewFrameFor(image);
        QMetaObject::invokeMethod(this, [this, frame]() {
            m_previewBusy.store(false);
            if (m_preview && frame.isValid()) m_preview->setVideoFrame(frame);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void CameraSender::dispatchScreenImage(const QImage& img, bool paced) {
    if (img.isNull()) return;
    showPreview(img);
    if (!m_encodingEnabled.load()) return;
    const qint64 now = m_clock.elapsed();
    int fps = 10;
    {
        QMutexLocker lock(&m_stateMutex);
        fps = m_screenFps;
    }
    if (!paced && !frameDue(now, m_nextScreenDueMs, qBound(1, fps, 30))) return;
    if (!claimEncoder()) return;
    m_nextScreenDueMs = nextFrameDue(now, m_nextScreenDueMs, qBound(1, fps, 30));
    postEncode(now, [this, img, now]() { encodeImage(img, now); });
}

size_t CameraSender::sampledImageSignature(const QImage& img) {
    return ScreenGrabber::sampledImageSignature(img);
}

void CameraSender::captureScreenFrame() {
    if (m_encodeBusy.load() || m_composing) return;
    if (!m_encodingEnabled.load() && (m_previewBusy.load() || !m_preview)) return;
    const bool wayland = QGuiApplication::platformName().contains(QLatin1String("wayland"));
    const ScreenParts parts = wayland || !m_encodeWorker ? ScreenParts() : grabScreens();
    if (parts.isEmpty()) shareToolCapture();
    else composeOffThread(parts);
}

void CameraSender::shareToolCapture() {
    startWaylandGrab();
    const QImage& lastDesktop = m_grabber.lastCapturedDesktop();
    if (lastDesktop.isNull() && screenCaptureExhausted()) {
        stop();
        emit failed(QStringLiteral("screen_capture_unavailable"));
        return;
    }
    const QImage image = lastDesktop.isNull() ? m_lastScreenImage : lastDesktop;
    if (!image.isNull()) shareCapture(image, sampledImageSignature(image));
}

void CameraSender::shareCapture(const QImage& image, size_t signature) {
    m_lastScreenImage = image;
    constexpr qint64 kUnchangedRefreshMs = 600;
    const bool recent = m_lastFrameMs >= 0 && m_clock.elapsed() - m_lastFrameMs < kUnchangedRefreshMs;
    if (recent && (image.cacheKey() == m_lastDispatchedKey || signature == m_lastScreenSignature)) return;
    m_lastDispatchedKey = image.cacheKey();
    m_lastScreenSignature = signature;
    dispatchScreenImage(image);
}

bool CameraSender::startScreen(QString* error) {
    if (m_screenTimer) return true;
    stopPortalCast();
    if (running()) stopLocalCapture();
    if (!encoderAvailable()) {
        if (error) *error = QStringLiteral("no_encoder");
        return false;
    }
    if (!screenAvailable()) {
        if (error) *error = QStringLiteral("screen_capture_unavailable");
        return false;
    }
    ensureEncodeThread();
    int intervalMs = 100;
    {
        QMutexLocker lock(&m_stateMutex);
        intervalMs = qMax(33, 1000 / qBound(1, m_screenFps, 30));
    }
    m_grabber.resetTools();
    m_lastScreenImage = QImage();
    resetForScreenContent();

    m_screenTimer = new QTimer(this);
    m_screenTimer->setTimerType(Qt::PreciseTimer);
    m_screenTimer->setInterval(intervalMs);
    connect(m_screenTimer, &QTimer::timeout, this, &CameraSender::captureScreenFrame);
    m_screenTimer->start();
    QTimer::singleShot(0, this, [this]() {
        if (m_screenTimer) captureScreenFrame();
    });
    return true;
}

void CameraSender::resetForScreenContent() {
    {
        QMutexLocker lock(&m_stateMutex);
        m_screenContent = true;
        m_screenEncodedSize = QSize();
        m_reopen = true;
    }
    m_forceKey.store(true);
    m_lastFrameMs = -1;
    m_nextScreenDueMs = -1;
}

bool CameraSender::startPortalScreen(QString* error) {
    if (m_portalCast) return true;
    if (!encoderAvailable()) {
        if (error) *error = QStringLiteral("no_encoder");
        return false;
    }
    if (!PortalScreenCast::available()) {
        if (error) *error = QStringLiteral("portal_unavailable");
        return false;
    }

    auto* cast = new PortalScreenCast(this);
    {
        QMutexLocker lock(&m_stateMutex);
        cast->setMaxFrameSize(m_screenMaxSide, m_screenMaxShort);
        cast->setMaxFrameRate(m_screenFps);
    }
    m_portalCast = cast;
    m_portalStreaming = false;
    const QPointer<CameraSender> self(this);

    connect(cast, &PortalScreenCast::started, this, [this, self, cast]() {
        if (!self || m_portalCast != cast) return;
        m_portalStreaming = true;
        stopLocalCapture();
        ensureEncodeThread();
        resetForScreenContent();
        emit portalScreenStarted();
    });

    connect(cast, &PortalScreenCast::frameReady, this, [this, self, cast](const QImage& img) {
        if (!self || m_portalCast != cast || !m_portalStreaming) return;
        dispatchScreenImage(img, true);
    });

    connect(cast, &PortalScreenCast::cancelled, this, [this, self, cast]() {
        if (!self || m_portalCast != cast) return;
        detachPortalCast();
        emit portalScreenCancelled();
    });

    connect(cast, &PortalScreenCast::failed, this, [this, self, cast](const QString&) {
        if (!self || m_portalCast != cast) return;
        const bool wasStreaming = m_portalStreaming;
        detachPortalCast();
        if (wasStreaming) emit portalScreenStopped();
        else emit portalScreenUnavailable();
    });

    connect(cast, &PortalScreenCast::stoppedBySystem, this, [this, self, cast]() {
        if (!self || m_portalCast != cast) return;
        detachPortalCast();
        emit portalScreenStopped();
    });

    if (!cast->start()) {
        stopPortalCast();
        if (error) *error = QStringLiteral("portal_unavailable");
        return false;
    }
    return true;
}

PortalScreenCast* CameraSender::detachPortalCast() {
    PortalScreenCast* cast = std::exchange(m_portalCast, nullptr);
    m_portalStreaming = false;
    if (!cast) return nullptr;
    cast->disconnect(this);
    cast->deleteLater();
    return cast;
}

void CameraSender::stopPortalCast() {
    if (PortalScreenCast* cast = detachPortalCast()) cast->stop();
}

void CameraSender::setPreferredCameraId(const QString& id) {
    if (m_preferredCameraId == id) return;
    m_preferredCameraId = id;
    if (running()) {
        stop();
        start();
    }
}

void CameraSender::stopLocalCapture() {
    if (m_repeatTimer) {
        m_repeatTimer->stop();
        m_repeatTimer->deleteLater();
        m_repeatTimer = nullptr;
    }
    m_lastCameraFrame = Media::ZVideoFrame();
    if (m_screenTimer) {
        m_screenTimer->stop();
        m_screenTimer->deleteLater();
        m_screenTimer = nullptr;
    }
    m_grabber.stop();
    m_lastScreenImage = QImage();
    if (m_camera) m_camera->close();
    stopEncodeThread();
    {
        QMutexLocker lock(&m_stateMutex);
        m_screenEncodedSize = QSize();
    }
    m_i420Buf.clear();
    m_i420Buf.squeeze();
    m_encoder.close();
    if (m_preview) m_preview->setVideoFrame(Media::ZVideoFrame());
    Media::ZVideoFrame::releasePool();
}

void CameraSender::stop() {
    stopPortalCast();
    stopLocalCapture();
}

void CameraSender::setProfile(QSize size, int fps, int bitrate, int keyMs) {
    size = QSize(size.width() & ~1, size.height() & ~1);
    if (size.width() < 16 || size.height() < 16 || size.width() > kMaxCameraSide || size.height() > kMaxCameraSide) return;
    m_keyIntervalMs.store(keyMs > 0 ? qBound(500, keyMs, kKeyIntervalMs) : kKeyIntervalMs);
    fps = qBound(1, fps, 30);
    bitrate = qBound(30000, bitrate, 4000000);
    QMutexLocker lock(&m_stateMutex);
    m_camSize = size;
    m_camFps = fps;
    m_camBitrate = bitrate;
    if (!m_screenContent) {
        if (size == m_size && fps == m_fps && bitrate == m_bitrate) return;
        if (size == m_size) m_retune = true;
        else m_reopen = true;
        m_size = size;
        m_fps = fps;
        m_bitrate = bitrate;
    }
}

void CameraSender::setScreenProfile(int maxSide, int maxShort, int fps, int bitrate) {
    maxSide = qBound(320, maxSide & ~1, 1920);
    maxShort = qBound(240, maxShort & ~1, 1080);
    fps = qBound(1, fps, 30);
    bitrate = qBound(100000, bitrate, 4000000);
    QMutexLocker lock(&m_stateMutex);
    if (maxSide == m_screenMaxSide && maxShort == m_screenMaxShort
        && fps == m_screenFps && bitrate == m_screenBitrate) {
        return;
    }
    const bool sameBounds = maxSide == m_screenMaxSide && maxShort == m_screenMaxShort;
    m_screenMaxSide = maxSide;
    m_screenMaxShort = maxShort;
    m_screenFps = fps;
    m_screenBitrate = bitrate;
    if (m_portalCast) {
        m_portalCast->setMaxFrameSize(maxSide, maxShort);
        m_portalCast->setMaxFrameRate(fps);
    }
    if (m_screenContent) {
        if (sameBounds) m_retune = true;
        else m_reopen = true;
    }
    if (m_screenTimer) {
        const int intervalMs = qMax(33, 1000 / fps);
        QMetaObject::invokeMethod(m_screenTimer, [timer = QPointer<QTimer>(m_screenTimer), intervalMs]() {
            if (timer) timer->setInterval(intervalMs);
        }, Qt::QueuedConnection);
    }
}

QSize CameraSender::size() const {
    QMutexLocker lock(&m_stateMutex);
    return m_size;
}

int CameraSender::fps() const {
    QMutexLocker lock(&m_stateMutex);
    return m_screenContent ? m_screenFps : m_fps;
}

int CameraSender::bitrate() const {
    QMutexLocker lock(&m_stateMutex);
    return m_screenContent ? m_screenBitrate : m_bitrate;
}

void CameraSender::setEncodingEnabled(bool enabled) {
    const bool prev = m_encodingEnabled.exchange(enabled);
    if (enabled && !prev) m_forceKey.store(true);
}

void CameraSender::processFrame(const Media::ZVideoFrame& frame) {
    if (!frame.isValid()) return;
    if (m_preview) m_preview->setVideoFrame(frame);
    if (!m_encodingEnabled.load()) return;
    const qint64 now = m_clock.elapsed();
    int fps = 15;
    {
        QMutexLocker lock(&m_stateMutex);
        fps = m_camFps;
    }
    if (!frameDue(now, m_nextDueMs, fps)) return;
    m_nextDueMs = nextFrameDue(now, m_nextDueMs, fps);
    m_lastFrameMs = now;
    encodeFrame(frame, now);
}

void CameraSender::processScreenImage(const QImage& image) {
    if (image.isNull()) return;
    showPreview(image);
    if (!m_encodingEnabled.load()) return;
    const qint64 now = m_clock.elapsed();
    int fps = 10;
    {
        QMutexLocker lock(&m_stateMutex);
        fps = m_screenFps;
        m_screenContent = true;
    }
    if (!frameDue(now, m_nextScreenDueMs, qBound(1, fps, 30))) return;
    m_nextScreenDueMs = nextFrameDue(now, m_nextScreenDueMs, qBound(1, fps, 30));
    m_lastFrameMs = now;
    encodeImage(image, now);
}

void CameraSender::encodeI420Buffer(const QByteArray& i420, QSize targetSize, int fps, int bitrate,
                                    bool needReopen, bool screenContent, qint64 now, bool needRetune) {
    if (i420.isEmpty()) return;
    if (!needReopen && needRetune && m_encoder.isOpen() && !m_encoder.retune(fps, bitrate)) needReopen = true;
    if (needReopen || !m_encoder.isOpen()) {
        if (!m_encoder.open(targetSize, fps, bitrate, screenContent)) {
            emit failed(QStringLiteral("encoder_open"));
            return;
        }
        m_forceKey.store(true);
    }
    const int keyInterval = screenContent ? kScreenKeyIntervalMs : m_keyIntervalMs.load();
    if (m_lastKeyMs < 0 || now - m_lastKeyMs >= keyInterval) m_forceKey.store(true);
    bool key = false;
    const QByteArray au = m_encoder.encodeI420(i420, now, m_forceKey.load(), &key);
    if (au.isEmpty()) return;
    if (key) {
        m_forceKey.store(false);
        m_lastKeyMs = now;
    }
    emit frameEncoded(key, au, targetSize.width(), targetSize.height());
}

void CameraSender::encodeFrame(const Media::ZVideoFrame& frame, qint64 now) {
    QSize targetSize;
    int fps = 15;
    int bitrate = 300000;
    bool needReopen = false;
    bool needRetune = false;
    {
        QMutexLocker lock(&m_stateMutex);
        targetSize = m_camSize;
        fps = m_camFps;
        bitrate = m_camBitrate;
        m_size = targetSize;
        m_fps = fps;
        m_bitrate = bitrate;
        needReopen = m_reopen || m_screenContent;
        needRetune = m_retune;
        m_screenContent = false;
        m_reopen = false;
        m_retune = false;
    }
    if (frameToI420Into(frame, targetSize, m_i420Buf)) {
        encodeI420Buffer(m_i420Buf, targetSize, fps, bitrate, needReopen, false, now, needRetune);
    }
}

void CameraSender::encodeImage(const QImage& image, qint64 now) {
    if (image.isNull()) return;
    int maxSide = 1280;
    int maxShort = 720;
    int fps = 10;
    int bitrate = 1500000;
    bool needReopen = false;
    bool needRetune = false;
    QSize targetSize;
    {
        QMutexLocker lock(&m_stateMutex);
        maxSide = m_screenMaxSide;
        maxShort = m_screenMaxShort;
        fps = m_screenFps;
        bitrate = m_screenBitrate;
        targetSize = screenEncodeSize(image.size(), maxSide, maxShort);
        needReopen = m_reopen || targetSize != m_screenEncodedSize || !m_screenContent;
        needRetune = m_retune;
        m_screenContent = true;
        m_screenEncodedSize = targetSize;
        m_size = targetSize;
        m_fps = fps;
        m_bitrate = bitrate;
        m_reopen = false;
        m_retune = false;
    }
    if (imageToI420Into(image, targetSize, m_i420Buf)) {
        encodeI420Buffer(m_i420Buf, targetSize, fps, bitrate, needReopen, true, now, needRetune);
    }
}

}
