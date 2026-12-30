#include "window_state_keeper.h"

#include <QGuiApplication>
#include <QScreen>

#include <algorithm>
#include <utility>

#include "base/app_settings.h"

namespace Zalos::Core::Platform {

namespace {
constexpr int kWindowSaveDelayMs = 400;
constexpr int kWindowMinSavedWidth = 480;
constexpr int kWindowMinSavedHeight = 440;
constexpr int kWindowLoginMargin = 40;

bool isLargeWindowState(QWindow::Visibility visibility) {
    return visibility == QWindow::Maximized || visibility == QWindow::FullScreen;
}

bool isNormalWindowState(QWindow::Visibility visibility) {
    return visibility == QWindow::Windowed || visibility == QWindow::AutomaticVisibility;
}
}

WindowStateKeeper::WindowStateKeeper(QObject* parent) : QObject(parent) {
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(kWindowSaveDelayMs);
    connect(&m_saveTimer, &QTimer::timeout, this, &WindowStateKeeper::record);
}

void WindowStateKeeper::setWindow(QQuickWindow* window) {
    if (m_window == window) return;
    m_window = window;
    emit windowChanged();
}

WindowStateKeeper::SavedState WindowStateKeeper::fitToScreens(const SavedState& saved, const QList<ScreenArea>& screens) {
    SavedState out = saved;
    out.rect.setSize(saved.rect.size().expandedTo(QSize(kWindowMinSavedWidth, kWindowMinSavedHeight)));
    out.hasPosition = saved.hasPosition && !screens.isEmpty();
    if (screens.isEmpty()) return out;

    auto screen = screens.cend();
    if (out.hasPosition) {
        screen = std::find_if(screens.cbegin(), screens.cend(),
                              [&out](const ScreenArea& s) { return s.full.contains(out.rect.center()); });
        if (screen == screens.cend())
            screen = std::find_if(screens.cbegin(), screens.cend(),
                                  [&out](const ScreenArea& s) { return s.available.intersects(out.rect); });
    }
    const QRect area = screen == screens.cend() ? screens.first().available : screen->available;
    if (!area.isValid()) return out;

    out.rect.setSize(out.rect.size().boundedTo(area.size()));
    if (out.hasPosition) {
        out.rect.moveTo(qBound(area.left(), out.rect.x(), area.right() - out.rect.width() + 1),
                        qBound(area.top(), out.rect.y(), area.bottom() - out.rect.height() + 1));
    }
    return out;
}

QWindow::Visibility WindowStateKeeper::activationTarget(QWindow::Visibility current, QWindow::Visibility hiddenFrom,
                                                        QWindow::Visibility lastShown) {
    if (current == QWindow::Hidden) return isLargeWindowState(hiddenFrom) ? hiddenFrom : QWindow::AutomaticVisibility;
    if (current == QWindow::Minimized) return isLargeWindowState(lastShown) ? lastShown : QWindow::Windowed;
    return current;
}

QWindow::Visibility WindowStateKeeper::screenshotTarget(QWindow::Visibility current, QWindow::Visibility remembered,
                                                        QWindow::Visibility lastShown) {
    if (remembered != QWindow::AutomaticVisibility) return remembered;
    return current == QWindow::Hidden || current == QWindow::Minimized ? lastShown : current;
}

WindowStateKeeper::SavedState WindowStateKeeper::load() {
    AppSettings::Scope settings;
    SavedState saved;
    saved.hasPosition = settings.contains(QStringLiteral("window/x")) && settings.contains(QStringLiteral("window/y"));
    saved.rect = QRect(settings.value(QStringLiteral("window/x"), -1).toInt(),
                       settings.value(QStringLiteral("window/y"), -1).toInt(),
                       settings.value(QStringLiteral("window/width"), 1040).toInt(),
                       settings.value(QStringLiteral("window/height"), 680).toInt());
    saved.maximized = settings.value(QStringLiteral("window/maximized"), false).toBool();
    return saved;
}

void WindowStateKeeper::save(const QRect& rect, QWindow::Visibility visibility) {
    const bool maximized = visibility == QWindow::Maximized;
    if (!maximized && !isNormalWindowState(visibility)) return;
    AppSettings::Scope settings;
    if (!maximized && rect.width() > 0 && rect.height() > 0) {
        settings.setValue(QStringLiteral("window/x"), rect.x());
        settings.setValue(QStringLiteral("window/y"), rect.y());
        settings.setValue(QStringLiteral("window/width"), rect.width());
        settings.setValue(QStringLiteral("window/height"), rect.height());
    }
    settings.setValue(QStringLiteral("window/maximized"), maximized);
}

void WindowStateKeeper::restore(bool startHidden) {
    if (!m_window) return;
    for (const auto moved : {&QWindow::xChanged, &QWindow::yChanged, &QWindow::widthChanged, &QWindow::heightChanged})
        connect(m_window, moved, &m_saveTimer, qOverload<>(&QTimer::start));
    connect(m_window, &QWindow::visibilityChanged, this, [this]() {
        record();
        rememberShown();
    });
    rememberShown();

    QList<ScreenArea> screens;
    for (const QScreen* screen : QGuiApplication::screens()) screens.append({screen->geometry(), screen->availableGeometry()});
    const SavedState saved = fitToScreens(load(), screens);
    if (saved.rect.width() >= m_window->minimumWidth()) m_window->setWidth(saved.rect.width());
    if (saved.rect.height() >= m_window->minimumHeight()) m_window->setHeight(saved.rect.height());
    if (saved.hasPosition) {
        m_window->setX(saved.rect.x());
        m_window->setY(saved.rect.y());
    }
    if (startHidden) emit hiddenToTray();
    if (!saved.maximized) return;
    if (startHidden) m_hiddenFrom = QWindow::Maximized;
    else m_window->setProperty("visibility", QVariant::fromValue(QWindow::Maximized));
}

void WindowStateKeeper::record() {
    if (m_window) save(m_window->geometry(), m_window->visibility());
}

void WindowStateKeeper::growHeight(qreal needed) {
    if (!m_window || !isNormalWindowState(m_window->visibility())) return;
    const QScreen* screen = m_window->screen();
    const int available = screen ? screen->availableVirtualSize().height() : 0;
    const int target = int(available > 0 ? qMin(needed, qreal(available - kWindowLoginMargin)) : needed);
    if (target > m_window->height()) m_window->setHeight(target);
}

void WindowStateKeeper::hideToTray() {
    if (!m_window) return;
    record();
    m_hiddenFrom = isLargeWindowState(m_window->visibility()) ? m_window->visibility() : QWindow::AutomaticVisibility;
    m_window->hide();
    emit hiddenToTray();
}

void WindowStateKeeper::toggle() {
    if (current() == QWindow::Hidden || current() == QWindow::Minimized) showAndActivate();
    else hideToTray();
}

void WindowStateKeeper::showAndActivate() {
    activate(activationTarget(current(), m_hiddenFrom, m_lastShown));
    m_hiddenFrom = QWindow::AutomaticVisibility;
}

void WindowStateKeeper::hideForScreenshot() {
    if (!m_window) return;
    const QWindow::Visibility now = m_window->visibility();
    m_beforeScreenshot = isLargeWindowState(now) || now == QWindow::Windowed ? now : m_lastShown;
    m_window->hide();
}

void WindowStateKeeper::restoreAfterScreenshot() {
    activate(screenshotTarget(current(), std::exchange(m_beforeScreenshot, QWindow::AutomaticVisibility), m_lastShown));
}

QWindow::Visibility WindowStateKeeper::current() const {
    return m_window && m_window->isVisible() ? m_window->visibility() : QWindow::Hidden;
}

void WindowStateKeeper::rememberShown() {
    const QWindow::Visibility now = m_window ? m_window->visibility() : QWindow::Hidden;
    if (isLargeWindowState(now) || now == QWindow::Windowed) m_lastShown = now;
}

void WindowStateKeeper::present(QWindow::Visibility target) {
    if (target == QWindow::FullScreen) m_window->showFullScreen();
    else if (target == QWindow::Maximized) m_window->showMaximized();
    else if (target == QWindow::Windowed) m_window->showNormal();
    else m_window->show();
}

void WindowStateKeeper::activate(QWindow::Visibility target) {
    if (!m_window) return;
    if (target != current()) present(target);
    m_window->raise();
    m_window->requestActivate();
}

}
