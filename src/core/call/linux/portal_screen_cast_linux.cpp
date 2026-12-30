// SPDX-License-Identifier: MIT
#include "../portal_screen_cast.h"

#include "../camera_sender.h"

#include <QDateTime>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusUnixFileDescriptor>
#include <QPointer>

#include <fcntl.h>
#include <unistd.h>

namespace Zalos::Core::Call {

namespace {

QString portalSenderName(const QDBusConnection& bus) {
    QString sender = bus.baseService().mid(1);
    sender.replace(QLatin1Char('.'), QLatin1Char('_'));
    return sender;
}

}

PortalScreenCast::PortalScreenCast(QObject* parent)
    : QObject(parent),
      m_stream(PipeWireVideoStream::Callbacks{
          [this](qint64 nowMs) { return admitFrame(nowMs); },
          [this]() {
              const quint64 gen = m_generation;
              const QPointer<PortalScreenCast> self(this);
              QMetaObject::invokeMethod(this, [this, self, gen]() {
                  if (!self || gen != m_generation) return;
                  emit started();
              }, Qt::QueuedConnection);
          },
          [this](const QString& msg) {
              const quint64 gen = m_generation;
              const QPointer<PortalScreenCast> self(this);
              QMetaObject::invokeMethod(this, [this, self, gen, msg]() {
                  if (!self || gen != m_generation) return;
                  stop();
                  emit failed(msg);
              }, Qt::QueuedConnection);
          },
          [this]() {
              const quint64 gen = m_generation;
              const QPointer<PortalScreenCast> self(this);
              QMetaObject::invokeMethod(this, [this, self, gen]() {
                  if (!self || gen != m_generation) return;
                  stop();
                  emit stoppedBySystem();
              }, Qt::QueuedConnection);
          },
          [this](const QImage& frame) {
              const quint64 gen = m_generation;
              const QPointer<PortalScreenCast> self(this);
              QMetaObject::invokeMethod(this, [this, self, gen, frame]() {
                  if (!self || gen != m_generation || m_stage != Stage::Streaming) return;
                  emit frameReady(frame);
              }, Qt::QueuedConnection);
          },
      }) {}

PortalScreenCast::~PortalScreenCast() {
    stop();
}

bool PortalScreenCast::pipeWireAvailable() {
    return PipeWireVideoStream::available();
}

bool PortalScreenCast::available() {
    return pipeWireAvailable() && QDBusConnection::sessionBus().isConnected();
}

QByteArray PortalScreenCast::buildVideoFormatPod() {
    return PipeWireVideoStream::buildVideoFormatPod();
}

QByteArray PortalScreenCast::buildBuffersParamPod() {
    return PipeWireVideoStream::buildBuffersParamPod();
}

bool PortalScreenCast::parseVideoFormatPod(const void* pod, quint32* formatOut, int* widthOut, int* heightOut) {
    return PipeWireVideoStream::parseVideoFormatPod(pod, formatOut, widthOut, heightOut);
}

QImage PortalScreenCast::convertVideoBuffer(quint32 spaFormat, int width, int height,
                                            const uchar* data, int stride, int size) {
    return PipeWireVideoStream::convertVideoBuffer(spaFormat, width, height, data, stride, size);
}

int PortalScreenCast::downscaleFactor(int width, int height, int maxSide, int maxShort) {
    return PipeWireVideoStream::downscaleFactor(width, height, maxSide, maxShort);
}

void PortalScreenCast::setMaxFrameSize(int maxSide, int maxShort) {
    m_stream.setMaxFrameSize(maxSide, maxShort);
}

void PortalScreenCast::setMaxFrameRate(int fps) {
    m_maxFps.store(fps);
}

bool PortalScreenCast::admitFrame(qint64 nowMs) {
    const int fps = m_maxFps.load();
    if (!CameraSender::frameDue(nowMs, m_nextDueMs, fps)) return false;
    m_nextDueMs = CameraSender::nextFrameDue(nowMs, m_nextDueMs, fps);
    return true;
}

QImage PortalScreenCast::convertVideoBuffer(quint32 spaFormat, int width, int height,
                                            const uchar* data, int stride, int size, int maxSide, int maxShort) {
    return PipeWireVideoStream::convertVideoBuffer(spaFormat, width, height, data, stride, size, maxSide, maxShort);
}

bool PortalScreenCast::start() {
    stop();
    if (!available()) return false;
    m_active = true;
    m_stream.resetStreamingState();
    callCreateSession();
    return true;
}

void PortalScreenCast::stop() {
    ++m_generation;
    m_stage = Stage::Idle;
    m_active = false;
    m_stream.resetStreamingState();
    clearPortalRequest();
    teardownPipeWire();
    closePortalSession();
    m_nextDueMs = -1;
}

void PortalScreenCast::bindPortalRequest(const QString& path) {
    clearPortalRequest();
    m_requestPath = path;
    QDBusConnection::sessionBus().connect(
        QStringLiteral("org.freedesktop.portal.Desktop"), m_requestPath,
        QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
        this, SLOT(onPortalResponse(uint,QVariantMap)));
}

void PortalScreenCast::clearPortalRequest() {
    if (m_requestPath.isEmpty()) return;
    QDBusConnection::sessionBus().disconnect(
        QStringLiteral("org.freedesktop.portal.Desktop"), m_requestPath,
        QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
        this, SLOT(onPortalResponse(uint,QVariantMap)));
    m_requestPath.clear();
}

void PortalScreenCast::closePortalSession() {
    if (m_sessionHandle.isEmpty()) return;
    const QString handle = m_sessionHandle;
    m_sessionHandle.clear();
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.portal.Desktop"), handle,
        QStringLiteral("org.freedesktop.portal.Session"), QStringLiteral("Close"));
    QDBusConnection::sessionBus().asyncCall(msg);
}

void PortalScreenCast::requestPortal(Stage stage, const QString& method, const QString& token,
                                     const QVariantList& arguments, const QString& errorCode) {
    QDBusConnection bus = QDBusConnection::sessionBus();
    m_stage = stage;
    bindPortalRequest(QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2")
                          .arg(portalSenderName(bus), token));

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.portal.Desktop"),
        QStringLiteral("/org/freedesktop/portal/desktop"),
        QStringLiteral("org.freedesktop.portal.ScreenCast"),
        method);
    msg.setArguments(arguments);

    const quint64 gen = m_generation;
    const QPointer<PortalScreenCast> self(this);
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, self, gen, stage, errorCode](QDBusPendingCallWatcher* w) {
        w->deleteLater();
        if (!self || gen != m_generation || m_stage != stage) return;
        if (w->isError()) {
            stop();
            emit failed(errorCode);
            return;
        }
        QDBusPendingReply<QDBusObjectPath> reply = *w;
        if (reply.isValid() && !reply.value().path().isEmpty() && reply.value().path() != m_requestPath) {
            bindPortalRequest(reply.value().path());
        }
    });
}

void PortalScreenCast::callCreateSession() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString token = QStringLiteral("zalos_sc_req_%1_%2").arg(now).arg(m_generation.load());
    const QString sessionToken = QStringLiteral("zalos_sc_sess_%1_%2").arg(now).arg(m_generation.load());
    const QVariantMap options{{QStringLiteral("handle_token"), token},
                              {QStringLiteral("session_handle_token"), sessionToken}};
    requestPortal(Stage::CreateSession, QStringLiteral("CreateSession"), token, {QVariant(options)},
                  QStringLiteral("portal_create_session_failed"));
}

void PortalScreenCast::callSelectSources() {
    const QString token = QStringLiteral("zalos_sc_sel_%1_%2").arg(QDateTime::currentMSecsSinceEpoch()).arg(m_generation.load());
    const QVariantMap options{{QStringLiteral("handle_token"), token},
                              {QStringLiteral("types"), quint32(3)},
                              {QStringLiteral("multiple"), false},
                              {QStringLiteral("cursor_mode"), quint32(2)}};
    requestPortal(Stage::SelectSources, QStringLiteral("SelectSources"), token,
                  {QVariant::fromValue(QDBusObjectPath(m_sessionHandle)), QVariant(options)},
                  QStringLiteral("portal_select_sources_failed"));
}

void PortalScreenCast::callStart() {
    const QString token = QStringLiteral("zalos_sc_start_%1_%2").arg(QDateTime::currentMSecsSinceEpoch()).arg(m_generation.load());
    const QVariantMap options{{QStringLiteral("handle_token"), token}};
    requestPortal(Stage::Start, QStringLiteral("Start"), token,
                  {QVariant::fromValue(QDBusObjectPath(m_sessionHandle)), QVariant(QString()), QVariant(options)},
                  QStringLiteral("portal_start_failed"));
}

void PortalScreenCast::onPortalResponse(uint response, const QVariantMap& results) {
    clearPortalRequest();
    const Stage finishedStage = m_stage;
    if (finishedStage == Stage::Idle) return;

    if (response != 0) {
        const bool wasSelectOrStart = (finishedStage == Stage::SelectSources || finishedStage == Stage::Start);
        stop();
        if (wasSelectOrStart) emit cancelled();
        else emit failed(QStringLiteral("portal_rejected"));
        return;
    }

    if (finishedStage == Stage::CreateSession) {
        m_sessionHandle = results.value(QStringLiteral("session_handle")).toString();
        if (m_sessionHandle.isEmpty()) {
            stop();
            emit failed(QStringLiteral("portal_missing_session"));
            return;
        }
        callSelectSources();
        return;
    }

    if (finishedStage == Stage::SelectSources) {
        callStart();
        return;
    }

    if (finishedStage == Stage::Start) {
        quint32 nodeId = 0;
        const QVariant streamsVar = results.value(QStringLiteral("streams"));
        if (streamsVar.canConvert<QDBusArgument>()) {
            const auto arg = streamsVar.value<QDBusArgument>();
            arg.beginArray();
            while (!arg.atEnd()) {
                quint32 sid = 0;
                QVariantMap props;
                arg.beginStructure();
                arg >> sid >> props;
                arg.endStructure();
                if (sid != 0 && nodeId == 0) nodeId = sid;
            }
            arg.endArray();
        }
        if (nodeId == 0) {
            stop();
            emit cancelled();
            return;
        }
        callOpenPipeWireRemote(nodeId);
    }
}

void PortalScreenCast::callOpenPipeWireRemote(quint32 nodeId) {
    m_stage = Stage::OpenRemote;
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.portal.Desktop"),
        QStringLiteral("/org/freedesktop/portal/desktop"),
        QStringLiteral("org.freedesktop.portal.ScreenCast"),
        QStringLiteral("OpenPipeWireRemote"));
    msg << QDBusObjectPath(m_sessionHandle) << QVariantMap{};

    const quint64 gen = m_generation;
    const QPointer<PortalScreenCast> self(this);
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, self, gen, nodeId](QDBusPendingCallWatcher* w) {
        w->deleteLater();
        if (!self || gen != m_generation || m_stage != Stage::OpenRemote) return;
        if (w->isError()) {
            stop();
            emit failed(QStringLiteral("portal_open_remote_failed"));
            return;
        }
        QDBusPendingReply<QDBusUnixFileDescriptor> reply = *w;
        if (!reply.isValid() || !reply.value().isValid()) {
            stop();
            emit failed(QStringLiteral("portal_invalid_fd"));
            return;
        }
        const int dupFd = ::fcntl(reply.value().fileDescriptor(), F_DUPFD_CLOEXEC, 0);
        if (dupFd < 0) {
            stop();
            emit failed(QStringLiteral("portal_fd_dup_failed"));
            return;
        }
        startPipeWireStream(dupFd, nodeId);
    });
}

void PortalScreenCast::startPipeWireStream(int fd, quint32 nodeId) {
    m_stage = Stage::Streaming;
    QString err;
    if (!m_stream.start(fd, nodeId, &err)) {
        stop();
        emit failed(err);
    }
}

void PortalScreenCast::teardownPipeWire() {
    m_stream.teardown();
}

void PortalScreenCast::handleStreamAddBuffer(void* rawBuf) {
    m_stream.handleAddBuffer(rawBuf);
}

void PortalScreenCast::handleStreamRemoveBuffer(void* rawBuf) {
    m_stream.handleRemoveBuffer(rawBuf);
}

void PortalScreenCast::handleStreamParamChanged(quint32 id, const void* param) {
    m_stream.handleParamChanged(id, param);
}

void PortalScreenCast::handleStreamStateChanged(int state, const char* error) {
    m_stream.handleStateChanged(state, error);
}

void PortalScreenCast::handleStreamProcess() {
    m_stream.handleProcess();
}

}
