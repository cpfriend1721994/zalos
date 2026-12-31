#include "ui_window.h"

#include <utility>

namespace Zalos::Core::Platform {

void UiWindow::setWindow(QQuickWindow* window) {
    if (m_window == window) return;
    if (m_window) disconnect(m_window, nullptr, this, nullptr);
    m_window = window;
    if (window) {
        connect(window, &QWindow::visibleChanged, this, &UiWindow::refresh);
        connect(window, &QWindow::visibilityChanged, this, &UiWindow::refresh);
    }
    emit windowChanged();
    refresh();
}

void UiWindow::refresh() {
    const bool showing = !m_window || (m_window->isVisible() && m_window->visibility() != QWindow::Minimized);
    if (std::exchange(m_showing, showing) != showing) emit showingChanged();
}

}
