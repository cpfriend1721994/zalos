#include "../portal_request.h"

#include <QDBusConnection>

namespace Zalos::Core::Platform::PortalRequest {

namespace {

const QString kService = QStringLiteral("org.freedesktop.portal.Desktop");
const QString kRequestInterface = QStringLiteral("org.freedesktop.portal.Request");
const QString kResponseSignal = QStringLiteral("Response");

QDBusConnection requestBus(const QString& busName) {
    return busName.isEmpty() ? QDBusConnection::sessionBus() : QDBusConnection(busName);
}

}

QString objectPath(const QString& token, const QString& busName) {
    QString sender = requestBus(busName).baseService();
    sender.remove(0, sender.startsWith(QLatin1Char(':')) ? 1 : 0).replace(QLatin1Char('.'), QLatin1Char('_'));
    return QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);
}

void listen(const QString& path, QObject* receiver, const char* slot, const QString& busName) {
    requestBus(busName).connect(kService, path, kRequestInterface, kResponseSignal, receiver, slot);
}

void unlisten(const QString& path, QObject* receiver, const char* slot, const QString& busName) {
    requestBus(busName).disconnect(kService, path, kRequestInterface, kResponseSignal, receiver, slot);
}

}
