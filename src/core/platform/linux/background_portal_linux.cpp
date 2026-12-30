#include "platform/background_portal.h"
#include "platform/portal_request.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDateTime>
#include <QStringList>

#include <atomic>

namespace Zalos::Core::Platform {

namespace {

const QString kService = QStringLiteral("org.freedesktop.portal.Desktop");
std::atomic<quint64> g_requestSeq{0};

}

void BackgroundPortal::clearRequest() {
    if (m_requestPath.isEmpty()) return;
    PortalRequest::unlisten(m_requestPath, this, SLOT(onResponse(uint,QVariantMap)));
    m_requestPath.clear();
}

void BackgroundPortal::cancel() {
    if (m_requestPath.isEmpty()) return;
    QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(kService, m_requestPath,
                                                                      QStringLiteral("org.freedesktop.portal.Request"),
                                                                      QStringLiteral("Close")));
    clearRequest();
}

void BackgroundPortal::send(bool autostart, const QString& reason) {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        emit finished(Result::Failed, false);
        return;
    }
    clearRequest();
    const QString token = QStringLiteral("zalos_bg_%1_%2").arg(QDateTime::currentMSecsSinceEpoch()).arg(++g_requestSeq);
    m_requestPath = PortalRequest::objectPath(token);
    PortalRequest::listen(m_requestPath, this, SLOT(onResponse(uint,QVariantMap)));

    QDBusMessage msg = QDBusMessage::createMethodCall(kService, QStringLiteral("/org/freedesktop/portal/desktop"),
                                                      QStringLiteral("org.freedesktop.portal.Background"),
                                                      QStringLiteral("RequestBackground"));
    msg << QString() << QVariantMap{{QStringLiteral("handle_token"), token},
                                    {QStringLiteral("reason"), reason},
                                    {QStringLiteral("autostart"), autostart},
                                    {QStringLiteral("commandline"), QStringList{QStringLiteral("zalos"), QStringLiteral("--autostart")}},
                                    {QStringLiteral("dbus-activatable"), false}};
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher* w) {
        w->deleteLater();
        if (m_requestPath.isEmpty() || !QDBusPendingReply<QDBusObjectPath>(*w).isError()) return;
        clearRequest();
        emit finished(Result::Failed, false);
    });
}

void BackgroundPortal::onResponse(uint response, const QVariantMap& results) {
    clearRequest();
    const Result result = response == 0 ? Result::Granted : response == 1 ? Result::Refused : Result::Failed;
    emit finished(result, result == Result::Granted && results.value(QStringLiteral("autostart")).toBool());
}

}
