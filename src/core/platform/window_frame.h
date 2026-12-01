#pragma once

#include <QByteArray>
#include <QString>

namespace Zalos::Core::Platform::WindowFrame {

bool isGtkDesktop(const QString& desktopEnv);
QByteArray platformFor(const QByteArray& userQpa, bool waylandSession, bool hasX11Display);
QByteArray waylandDecorationFor(const QByteArray& userDecoration, bool waylandSession, const QString& desktopEnv,
                                bool hasAdwaitaPlugin, bool customFrame);
void applyPlatform();
bool customFrameEnabled();
void setCustomFrameEnabled(bool on);

}
