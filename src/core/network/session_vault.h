#pragma once

#include <QByteArray>
#include <QString>

namespace Zalos::Core::Network::SessionVault {

enum class Protection { PlainWithNotice, Protected };

Protection protectionOf(const QString& path);
QByteArray readFile(const QString& path, bool* ok);
bool writeFile(const QString& path, const QByteArray& plain);

}
