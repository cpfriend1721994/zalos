#include "../portal_request.h"

namespace Zalos::Core::Platform::PortalRequest {

QString objectPath(const QString& token, const QString& busName) {
    Q_UNUSED(token);
    Q_UNUSED(busName);
    return {};
}

void listen(const QString& path, QObject* receiver, const char* slot, const QString& busName) {
    Q_UNUSED(busName);
    Q_UNUSED(path);
    Q_UNUSED(receiver);
    Q_UNUSED(slot);
}

void unlisten(const QString& path, QObject* receiver, const char* slot, const QString& busName) {
    Q_UNUSED(busName);
    Q_UNUSED(path);
    Q_UNUSED(receiver);
    Q_UNUSED(slot);
}

}
