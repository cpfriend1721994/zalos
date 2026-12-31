#include "platform/os_runtime.h"

namespace Zalos::Core::Platform::OsRuntime {

void initProcessLimits() {}

void configureUmask() {}

void installGracefulQuitOnTerm(QCoreApplication*) {}

void installGracefulQuitOnTerm(QCoreApplication*, const std::function<void()>&) {}

bool hasInputMethodService(const QString&) {
    return false;
}

void scanRunningInputMethods(bool&, bool&) {}

QStringList sessionBusOwnedNames() {
    return {};
}

bool isAppImageRuntime() {
    return false;
}

void detachFromTerminalIfNeeded() {}

void markColdAnonymousMappings() {}

int discardWaylandBufferPages() {
    return 0;
}

quint64 releaseRelocationPages() {
    return 0;
}

quint64 currentUserId() {
    return 0;
}

bool verifyDirOwner(const QString&, quint64) {
    return true;
}

}
