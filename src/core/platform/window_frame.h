#pragma once

#include <QByteArray>

namespace Zalos::Core::Platform::WindowFrame {

QByteArray platformFor(const QByteArray& userQpa, bool waylandSession, bool hasX11Display);
void applyPlatform();
bool customFrameEnabled();
void setCustomFrameEnabled(bool on);

}
