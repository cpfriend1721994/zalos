// SPDX-License-Identifier: MIT
#pragma once

class QQuickWindow;

namespace Zalos::Core::Paint {

void requestFullRepaint(QQuickWindow* window);
void noteWindowDecoration(QQuickWindow* window);
bool releaseWindowBuffers(QQuickWindow* window);
void releaseWindowBuffersWhenStill(QQuickWindow* window);

}
