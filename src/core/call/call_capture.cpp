#include "call_capture.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QPixmap>
#include <QScreen>
#include <QStandardPaths>
#include <QThreadPool>

#include <utility>

#include "camera_sender.h"
#include "portal_screen_cast.h"

namespace Zalos::Core::Call {

CallCapture::CallCapture(Link link, QObject* parent) : QObject(parent), m_link(std::move(link)) {
    connect(this, &CallCapture::screenSourcesChanged, this, &CallCapture::syncScreenSourceViews);
}

void CallCapture::prepareCall(bool wantCamera) {
    m_cameraError.clear();
    m_cameraOn = probeCamera() && wantCamera;
}

bool CallCapture::probeCamera() {
    m_cameraPresent = CameraSender::cameraAvailable();
    return cameraAvailable();
}

void CallCapture::refreshCamera() {
    setCameraPresent(CameraSender::cameraAvailable());
}

void CallCapture::setCameraPresent(bool present) {
    if (m_cameraPresent == present) return;
    m_cameraPresent = present;
    emit stateChanged();
}

void CallCapture::setPreferredCamera(const QString& id) {
    m_preferredCameraId = id;
    if (m_sender) m_sender->setPreferredCameraId(id);
}

void CallCapture::setCallConnected(bool connected, bool justConnected) {
    if (!m_sender) return;
    m_sender->setEncodingEnabled(connected);
    if (justConnected && (m_cameraOn || m_screenShareOn)) m_sender->requestKeyFrame();
}

void CallCapture::applyEngineState(const QJsonObject& state) {
    if (!m_sender) return;
    const QJsonObject camera = state.value("cameraEncode").toObject();
    if (!camera.isEmpty()) {
        m_sender->setProfile(QSize(camera.value("width").toInt(), camera.value("height").toInt()), camera.value("fps").toInt(15),
                             camera.value("bitrate").toInt(300000), qRound(camera.value("keyMs").toDouble()));
    }
    const QJsonObject screen = state.value("screenEncode").toObject();
    if (!screen.isEmpty()) {
        m_sender->setScreenProfile(1280, screen.value("maxShort").toInt(720), screen.value("fps").toInt(10),
                                   screen.value("bitrate").toInt(1500000));
    }
}

void CallCapture::requestKeyFrame() {
    if (m_sender) m_sender->requestKeyFrame();
}

void CallCapture::stop() {
    if (m_sender) m_sender->stop();
    m_cameraOn = false;
    m_prevCameraOn = false;
    m_screenShareOn = false;
    m_screenSharePending = false;
    closeScreenPicker();
}

CameraSender* CallCapture::sender() {
    if (!m_sender) {
        m_sender = new CameraSender(this);
        m_sender->setPreviewSink(m_localSink);
        m_sender->setPreferredCameraId(m_preferredCameraId);
        connect(m_sender, &CameraSender::frameEncoded, this, [this](bool key, const QByteArray& au, int w, int h) {
            if (!m_link.connected() || (!m_cameraOn && !m_screenShareOn)) return;
            const qint64 backlog = m_link.unsentBytes();
            if (backlog < 0) return;
            if (au.isEmpty() || au.size() > 4 * 1024 * 1024) return;
            if (!key && backlog > 2 * au.size()) {
                m_sender->requestKeyFrame();
                return;
            }
            const QJsonObject head{{"action", "videoFrame"}, {"key", key}, {"screen", m_screenShareOn},
                                   {"w", w}, {"h", h}, {"bin", au.size()}};
            m_link.sendVideo(head, au);
        });
        connect(m_sender, &CameraSender::failed, this, [this](const QString& reason) {
            m_cameraError = reason;
            if (m_cameraOn) setCamera(false);
            if (m_screenShareOn || m_screenSharePending) setScreenShare(false);
            emit stateChanged();
        });
        connect(m_sender, &CameraSender::portalScreenStarted, this, [this]() {
            m_screenSharePending = false;
            m_prevCameraOn = m_cameraOn;
            m_cameraOn = false;
            m_cameraError.clear();
            m_screenShareOn = true;
            emit stateChanged();
            m_link.sendAction({{"action", "screen"}, {"on", true}});
            m_link.sendAction({{"action", "camera"}, {"on", !m_link.isGroup()}});
        });
        connect(m_sender, &CameraSender::portalScreenCancelled, this, [this]() {
            if (!m_screenSharePending) return;
            m_screenSharePending = false;
            emit stateChanged();
        });
        connect(m_sender, &CameraSender::portalScreenUnavailable, this, [this]() {
            if (!m_screenSharePending) return;
            m_screenSharePending = false;
            emit stateChanged();
            applyScreenShareTarget(QString());
        });
        connect(m_sender, &CameraSender::portalScreenStopped, this, [this]() {
            if (m_screenShareOn || m_screenSharePending) setScreenShare(false);
        });
    }
    return m_sender;
}

bool CallCapture::cameraAvailable() const {
    if (!CameraSender::encoderAvailable()) return false;
    if (!m_cameraPresent) m_cameraPresent = CameraSender::cameraAvailable();
    return *m_cameraPresent;
}

bool CallCapture::screenShareAvailable() const {
    return CameraSender::encoderAvailable() && CameraSender::screenAvailable();
}

void CallCapture::setLocalVideoSink(Media::ZVideoSink* sink) {
    m_localSink = sink;
    if (m_sender) m_sender->setPreviewSink(sink);
}

void CallCapture::setCamera(bool on) {
    if (on) {
        if (m_screenPickerOpen) closeScreenPicker();
        if (m_screenShareOn || m_screenSharePending) {
            m_screenShareOn = false;
            m_screenSharePending = false;
            m_prevCameraOn = false;
            m_link.sendAction({{"action", "screen"}, {"on", false}});
        }
        m_link.prepareVideo();
        QString error;
        sender()->setEncodingEnabled(m_link.connected());
        if (!sender()->start(&error)) {
            m_cameraError = error;
            m_cameraPresent = CameraSender::cameraAvailable();
            on = false;
        } else {
            m_cameraPresent = true;
            m_cameraError.clear();
            m_sender->requestKeyFrame();
        }
    } else {
        if (m_sender && !m_screenShareOn) m_sender->stop();
        m_cameraPresent = CameraSender::cameraAvailable();
    }
    m_cameraOn = on;
    emit stateChanged();
    m_link.sendAction({{"action", "camera"}, {"on", on}});
}

void CallCapture::setScreenShare(bool on) {
    if (on) {
        if (!m_link.connected() || !m_link.isVideo()) return;
        const bool wasCameraOn = m_cameraOn;
        if (!m_screenShareOn) m_prevCameraOn = wasCameraOn;
        m_cameraOn = false;
        m_link.prepareVideo();
        QString error;
        sender()->setEncodingEnabled(true);
        if (!sender()->startScreen(&error)) {
            m_cameraError = error;
            m_screenShareOn = false;
            emit stateChanged();
            if (m_prevCameraOn && m_link.isVideo() && probeCamera()) {
                m_prevCameraOn = false;
                setCamera(true);
            }
            return;
        }
        m_cameraError.clear();
        m_sender->requestKeyFrame();
        m_screenShareOn = true;
        emit stateChanged();
        m_link.sendAction({{"action", "screen"}, {"on", true}});
        m_link.sendAction({{"action", "camera"}, {"on", !m_link.isGroup()}});
        return;
    }

    if (!m_screenShareOn && !m_screenSharePending) return;
    const bool wasSharing = m_screenShareOn;
    m_screenSharePending = false;
    if (m_sender) m_sender->stop();
    m_screenShareOn = false;
    emit stateChanged();
    if (!wasSharing) return;
    m_link.sendAction({{"action", "screen"}, {"on", false}});
    const bool restoreCam = m_prevCameraOn && m_link.isVideo() && m_link.connected() && probeCamera();
    m_prevCameraOn = false;
    if (restoreCam) {
        setCamera(true);
    } else {
        m_link.sendAction({{"action", "camera"}, {"on", false}});
    }
}

QVariantList CallCapture::buildScreenSourcesFromDescriptors(const QList<ScreenSourceDesc>& screens, const QString& allPreview) {
    QVariantList out;
    QRect unionRect;
    for (int i = 0; i < screens.size(); ++i) {
        const ScreenSourceDesc& s = screens.at(i);
        unionRect = unionRect.united(s.geometry);
        out.append(QVariantMap{
            {QStringLiteral("id"), QStringLiteral("screen:%1").arg(i)},
            {QStringLiteral("index"), i},
            {QStringLiteral("name"), s.name},
            {QStringLiteral("width"), s.geometry.width()},
            {QStringLiteral("height"), s.geometry.height()},
            {QStringLiteral("isPrimary"), s.isPrimary},
            {QStringLiteral("isAll"), false},
            {QStringLiteral("screenCount"), screens.size()},
            {QStringLiteral("preview"), s.preview}
        });
    }
    if (screens.size() > 1) {
        out.append(QVariantMap{
            {QStringLiteral("id"), QStringLiteral("all")},
            {QStringLiteral("index"), -1},
            {QStringLiteral("name"), QString()},
            {QStringLiteral("width"), unionRect.width()},
            {QStringLiteral("height"), unionRect.height()},
            {QStringLiteral("isPrimary"), false},
            {QStringLiteral("isAll"), true},
            {QStringLiteral("screenCount"), screens.size()},
            {QStringLiteral("preview"), allPreview}
        });
    }
    return out;
}

void CallCapture::requestScreenShare() {
    if (m_screenShareOn || m_screenSharePending) {
        setScreenShare(false);
        return;
    }
    if (!m_link.connected() || !m_link.isVideo()) return;
    closeScreenPicker();

    const bool isWayland = QGuiApplication::platformName().contains(QLatin1String("wayland"));
    if (isWayland && PortalScreenCast::available()) {
        applyScreenShareTarget(QStringLiteral("portal"));
        return;
    }

    const QList<QScreen*> screens = QGuiApplication::screens();
    if (screens.size() <= 1) {
        applyScreenShareTarget(QString());
        return;
    }
    if (isWayland && QStandardPaths::findExecutable(QStringLiteral("grim")).isEmpty()) {
        applyScreenShareTarget(QString());
        return;
    }

    QScreen* primary = QGuiApplication::primaryScreen();
    QList<ScreenSourceDesc> descs;
    CameraSender::ScreenParts shots;
    descs.reserve(screens.size());
    for (QScreen* s : screens) {
        if (!s) continue;
        if (!isWayland) shots.append(qMakePair(s->geometry(), s->grabWindow(0).toImage()));
        descs.append(ScreenSourceDesc{s->name(), s->geometry(), s == primary, QString()});
    }
    m_screenSources = buildScreenSourcesFromDescriptors(descs, QString());
    emit screenSourcesChanged();
    m_screenPickerOpen = true;
    emit screenPickerChanged();
    if (!shots.isEmpty()) loadPreviews(descs, shots);
}

void CallCapture::loadPreviews(QList<ScreenSourceDesc> screens, const QList<QPair<QRect, QImage>>& shots) {
    const quint64 run = ++m_previewRun;
    const QPointer<CallCapture> self(this);
    QThreadPool::globalInstance()->start([self, run, screens = std::move(screens), shots]() mutable {
        for (qsizetype i = 0; i < screens.size(); ++i) screens[i].preview = CameraSender::previewOf({shots.at(i)});
        const QString all = CameraSender::previewOf(shots);
        QObject* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(app, [self, run, screens, all]() {
            if (!self || run != self->m_previewRun || !self->m_screenPickerOpen) return;
            self->m_screenSources = buildScreenSourcesFromDescriptors(screens, all);
            emit self->screenSourcesChanged();
        }, Qt::QueuedConnection);
    });
}

void CallCapture::startScreenShareTarget(const QString& targetId) {
    closeScreenPicker();
    applyScreenShareTarget(targetId);
}

void CallCapture::closeScreenPicker() {
    if (!m_screenPickerOpen && m_screenSources.isEmpty()) return;
    m_screenPickerOpen = false;
    m_screenSources.clear();
    emit screenPickerChanged();
    emit screenSourcesChanged();
}

void CallCapture::applyScreenShareTarget(const QString& targetId) {
    if (targetId == QLatin1String("portal")) {
        if (!m_link.connected() || !m_link.isVideo()) return;
        m_link.prepareVideo();
        QString error;
        sender()->setEncodingEnabled(true);
        if (sender()->startPortalScreen(&error)) {
            m_screenSharePending = true;
            m_cameraError.clear();
            emit stateChanged();
            return;
        }
        if (error == QLatin1String("no_encoder")) {
            m_cameraError = error;
            emit stateChanged();
            return;
        }
        sender()->setScreenTarget(QString());
        setScreenShare(true);
        return;
    }
    sender()->setScreenTarget(targetId);
    setScreenShare(true);
}

void CallCapture::openScreenPickerForTesting(const QVariantList& sources) {
    m_screenSources = sources;
    emit screenSourcesChanged();
    if (!m_screenPickerOpen) {
        m_screenPickerOpen = true;
        emit screenPickerChanged();
    }
}

void CallCapture::syncScreenSourceViews() {
    syncViews(m_screenViews, this, m_screenSources);
}

}
