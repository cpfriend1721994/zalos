#pragma once

#include "pipewire_video_stream.h"

#include <QByteArray>
#include <QImage>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <atomic>

namespace Zalos::Core::Call {

class PortalScreenCast : public QObject {
    Q_OBJECT

public:
    static constexpr quint32 kSpaVideoFormatRGBx = 7;
    static constexpr quint32 kSpaVideoFormatBGRx = 8;
    static constexpr quint32 kSpaVideoFormatRGBA = 11;
    static constexpr quint32 kSpaVideoFormatBGRA = 12;

    explicit PortalScreenCast(QObject* parent = nullptr);
    ~PortalScreenCast() override;

    static bool pipeWireAvailable();
    static bool available();

    bool start();
    void stop();
    bool active() const { return m_active; }

    static QByteArray buildVideoFormatPod();
    static QByteArray buildBuffersParamPod();
    static bool parseVideoFormatPod(const void* pod, quint32* formatOut, int* widthOut, int* heightOut);
    static QImage convertVideoBuffer(quint32 spaFormat, int width, int height,
                                     const uchar* data, int stride, int size);
    static QImage convertVideoBuffer(quint32 spaFormat, int width, int height,
                                     const uchar* data, int stride, int size, int maxSide, int maxShort);
    static int downscaleFactor(int width, int height, int maxSide, int maxShort);
    void setMaxFrameSize(int maxSide, int maxShort);
    void setMaxFrameRate(int fps);
    bool admitFrame(qint64 nowMs);

    void handleStreamParamChanged(quint32 id, const void* param);
    void handleStreamStateChanged(int state, const char* error);
    void handleStreamAddBuffer(void* buf);
    void handleStreamRemoveBuffer(void* buf);
    void handleStreamProcess();

signals:
    void started();
    void cancelled();
    void stoppedBySystem();
    void failed(const QString& reason);
    void frameReady(const QImage& frame);

private slots:
    void onPortalResponse(uint response, const QVariantMap& results);

private:
    enum class Stage {
        Idle,
        CreateSession,
        SelectSources,
        Start,
        OpenRemote,
        Streaming
    };

    void requestPortal(Stage stage, const QString& method, const QString& token,
                       const QVariantList& arguments, const QString& errorCode);
    void callCreateSession();
    void callSelectSources();
    void callStart();
    void callOpenPipeWireRemote(quint32 nodeId);
    void startPipeWireStream(int fd, quint32 nodeId);
    void teardownPipeWire();
    void closePortalSession();
    void bindPortalRequest(const QString& path);
    void clearPortalRequest();

    std::atomic<quint64> m_generation{0};
    Stage m_stage{Stage::Idle};
    QString m_requestPath;
    QString m_sessionHandle;
    bool m_active{false};
    PipeWireVideoStream m_stream;
    qint64 m_nextDueMs{-1};
    std::atomic<int> m_maxFps{10};
};

}
