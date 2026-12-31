#pragma once

#include <QString>

class QObject;

namespace Zalos::Core::Platform::PortalRequest {

QString objectPath(const QString& token, const QString& busName = {});
void listen(const QString& path, QObject* receiver, const char* slot, const QString& busName = {});
void unlisten(const QString& path, QObject* receiver, const char* slot, const QString& busName = {});

}
