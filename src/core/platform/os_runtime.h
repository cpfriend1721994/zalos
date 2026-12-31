#pragma once

#include <functional>

#include <QString>
#include <QStringList>

class QCoreApplication;

namespace Zalos::Core::Platform::OsRuntime {

void initProcessLimits();
void configureUmask();
void installGracefulQuitOnTerm(QCoreApplication* app);
void installGracefulQuitOnTerm(QCoreApplication* app, const std::function<void()>& quitApp);
bool hasInputMethodService(const QString& key);
void scanRunningInputMethods(bool& fcitxRunning, bool& ibusRunning);
QStringList sessionBusOwnedNames();
bool isAppImageRuntime();
void detachFromTerminalIfNeeded();
void markColdAnonymousMappings();
int discardWaylandBufferPages();
quint64 releaseRelocationPages();
quint64 currentUserId();
bool verifyDirOwner(const QString& path, quint64 uid);

}
