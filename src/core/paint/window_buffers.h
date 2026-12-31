// SPDX-License-Identifier: MIT
#pragma once

class QQuickWindow;

namespace Zalos::Core::Paint {

void requestFullRepaint(QQuickWindow* window);
bool releaseWindowBuffers(QQuickWindow* window);

}
