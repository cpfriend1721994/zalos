#pragma once

#include <QString>

class QObject;

namespace Zalos::Core::Platform::PortalRequest {

QString objectPath(const QString& token);
void listen(const QString& path, QObject* receiver, const char* slot);
void unlisten(const QString& path, QObject* receiver, const char* slot);

}
