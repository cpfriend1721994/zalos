#pragma once

#include "core/media/z_video_frame.h"
#include "h264_codec.h"
#include "screen_grabber.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QImage>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QPair>
#include <QPointer>
#include <QRect>
#include <QSize>
#include <QString>
#include <atomic>
#include <functional>
#include <memory>

class QThread;
class QTimer;

namespace Zalos::Core::Call {

class IPlatformCamera;
class PortalScreenCast;

struct CameraFormatChoice {
    QSize size;
    int pixelRank{10};
    float maxFps{0.0f};
};

class CameraSender : public QObject {
    Q_OBJECT

public:
    static constexpr int kKeyIntervalMs = 3000;
    static constexpr int kScreenKeyIntervalMs = 2000;
    static constexpr int kMaxCameraSide = 1920;
    static constexpr int kMinCameraFps = 20;

    explicit CameraSender(QObject* parent = nullptr);
    ~CameraSender() override;

    static bool cameraAvailable();
    static bool screenAvailable();
    static bool encoderAvailable();

    bool start(QString* error = nullptr);
    bool startScreen(QString* error = nullptr);
    bool startPortalScreen(QString* error = nullptr);
    void stop();
    bool running() const;
    void setScreenTarget(const QString& target) { m_grabber.setTarget(target); }

    using ScreenParts = ScreenGrabber::ScreenParts;
    static QImage stitchScreenCaptures(const ScreenParts& parts, int maxSide = 0, int maxShort = 0);
    static QString previewOf(const ScreenParts& parts);
    static int pickCameraFormat(const QList<CameraFormatChoice>& formats, bool wantBig);
    static bool frameDue(qint64 nowMs, qint64 dueMs, int fps);
    static qint64 nextFrameDue(qint64 nowMs, qint64 dueMs, int fps);
    static QString encodePreviewDataUrl(const QImage& image);

    void setProfile(QSize size, int fps, int bitrate, int keyMs = 0);
    void setScreenProfile(int maxSide, int maxShort, int fps, int bitrate);
    QSize size() const;
    int fps() const;
    int bitrate() const;
    void requestKeyFrame() { m_forceKey = true; }
    void setPreviewSink(Media::ZVideoSink* sink) { m_preview = sink; }
    void setPreferredCameraId(const QString& id);
    void setEncodingEnabled(bool enabled);
    bool encodingEnabled() const { return m_encodingEnabled.load(); }

    void processFrame(const Media::ZVideoFrame& frame);
    void processScreenImage(const QImage& image);

signals:
    void frameEncoded(bool key, const QByteArray& annexB, int width, int height);
    void failed(const QString& reason);
    void portalScreenStarted();
    void portalScreenCancelled();
    void portalScreenUnavailable();
    void portalScreenStopped();

private:
    static size_t sampledImageSignature(const QImage& img);
    void ensureEncodeThread();
    void stopEncodeThread();
    void stopLocalCapture();
    void stopPortalCast();
    PortalScreenCast* detachPortalCast();
    void resetForScreenContent();
    bool claimEncoder();
    void postEncode(qint64 now, std::function<void()> encode);
    void onCameraFrame(const Media::ZVideoFrame& frame);
    ScreenParts grabScreens() const;
    void composeOffThread(const ScreenParts& parts);
    void shareToolCapture();
    void shareCapture(const QImage& image, size_t signature);
    void startWaylandGrab();
    bool screenCaptureExhausted() const;
    void captureScreenFrame();
    void showPreview(const QImage& image);
    void dispatchScreenImage(const QImage& image, bool paced = false);
    void encodeFrame(const Media::ZVideoFrame& frame, qint64 now);
    void encodeImage(const QImage& image, qint64 now);
    void encodeI420Buffer(const QByteArray& i420, QSize targetSize, int fps, int bitrate,
                          bool needReopen, bool screenContent, qint64 now, bool needRetune = false);

    std::unique_ptr<IPlatformCamera> m_camera;
    QTimer* m_repeatTimer{nullptr};
    Media::ZVideoFrame m_lastCameraFrame;
    QString m_preferredCameraId;
    QTimer* m_screenTimer{nullptr};
    ScreenGrabber m_grabber;
    bool m_composing{false};
    quint64 m_captureRun{0};
    std::atomic<bool> m_previewBusy{false};
    QImage m_lastScreenImage;
    QThread* m_encodeThread{nullptr};
    QObject* m_encodeWorker{nullptr};
    std::atomic<bool> m_encodeBusy{false};
    mutable QMutex m_stateMutex;
    QPointer<Media::ZVideoSink> m_preview;
    H264Encoder m_encoder;
    QByteArray m_i420Buf;
    QSize m_size{640, 360};
    int m_fps{15};
    int m_bitrate{300000};
    QSize m_camSize{640, 360};
    int m_camFps{15};
    int m_camBitrate{300000};
    int m_screenMaxSide{1280};
    int m_screenMaxShort{720};
    int m_screenFps{10};
    int m_screenBitrate{1500000};
    QSize m_screenEncodedSize;
    bool m_reopen{true};
    bool m_retune{false};
    bool m_screenContent{false};
    std::atomic<bool> m_forceKey{true};
    std::atomic<int> m_keyIntervalMs{kKeyIntervalMs};
    std::atomic<bool> m_encodingEnabled{true};
    QElapsedTimer m_clock;
    qint64 m_lastFrameMs{-1};
    qint64 m_nextDueMs{-1};
    qint64 m_nextScreenDueMs{-1};
    qint64 m_lastDispatchedKey{0};
    size_t m_lastScreenSignature{0};
    qint64 m_lastKeyMs{-1};
    PortalScreenCast* m_portalCast{nullptr};
    bool m_portalStreaming{false};
};

}
