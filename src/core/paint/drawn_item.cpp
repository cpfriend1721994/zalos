#include "drawn_item.h"

#include "platform/language.h"
#include "platform/theme_manager.h"

#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlProperty>
#include <QQuickWindow>
#include <QTimerEvent>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kFrameMs = 16;

void syncTree(QQuickItem* item) {
    if (auto* drawn = qobject_cast<DrawnItem*>(item)) drawn->syncAccess();
    const QList<QQuickItem*> children = item->childItems();
    for (QQuickItem* child : children) syncTree(child);
}

class AccessObserver : public QAccessible::ActivationObserver {
public:
    AccessObserver() { QAccessible::installActivationObserver(this); }
    ~AccessObserver() override { QAccessible::removeActivationObserver(this); }
    AccessObserver(const AccessObserver&) = delete;
    AccessObserver& operator=(const AccessObserver&) = delete;

    void accessibilityActiveChanged(bool active) override {
        if (!active) return;
        const QWindowList windows = QGuiApplication::allWindows();
        for (QWindow* window : windows) {
            if (auto* quick = qobject_cast<QQuickWindow*>(window)) syncTree(quick->contentItem());
        }
    }
};

}

struct DrawnItem::AccessLink {
    QObject* attached{nullptr};
    bool ownRole{true};
    bool ownName{true};
};

DrawnItem::DrawnItem(QQuickItem* parent) : QQuickItem(parent) {
    static AccessObserver observer;
    setFlag(ItemHasContents, true);
    if (auto* theme = ThemeManager::s_instance) connect(theme, &ThemeManager::lookChanged, this, &DrawnItem::onThemeChanged);
}

DrawnItem::~DrawnItem() = default;

void DrawnItem::syncAccess() {
    if (!QAccessible::isActive() || !isComponentComplete()) return;
    const Access state = access();
    if (state.role == QAccessible::NoRole) return;
    if (!m_access) {
        const QQmlProperty role(this, QStringLiteral("Accessible.role"), qmlContext(this));
        if (!role.isValid() || !role.object() || role.object() == this) return;
        m_access = std::make_unique<AccessLink>();
        m_access->attached = role.object();
        m_access->ownRole = m_access->attached->property("role").toInt() == QAccessible::NoRole;
        m_access->ownName = m_access->attached->property("name").toString().isEmpty();
        if (state.role != QAccessible::StaticText) m_access->attached->setProperty("focusable", true);
        connect(m_access->attached, state.checkable ? SIGNAL(toggleAction()) : SIGNAL(pressAction()), this, SLOT(accessClick()));
    }
    QObject* attached = m_access->attached;
    if (m_access->ownRole) attached->setProperty("role", QVariant::fromValue(state.role));
    if (m_access->ownName) attached->setProperty("name", state.name);
    if (!state.checkable) return;
    attached->setProperty("checkable", true);
    attached->setProperty("checked", state.checked);
}

void DrawnItem::onThemeChanged() {
    markThemeDirty();
    if (!isVisible()) {
        m_themeDirty = true;
        return;
    }
    refresh();
}

void DrawnItem::followLanguage() {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &DrawnItem::onThemeChanged);
}

void DrawnItem::refresh() {
    if (!ready()) return;
    m_themeDirty = false;
    measure();
    repaint();
    syncAccess();
}

void DrawnItem::refreshPaint() {
    if (!ready()) return;
    repaint();
    syncAccess();
}

void DrawnItem::run(Tween& tween, qreal target, int duration) {
    if (duration <= 0 || !isComponentComplete() || !isVisible() || !window()) {
        tween.jump(target);
        return;
    }
    const auto* theme = ThemeManager::s_instance;
    if (theme && theme->reducedMotion()) tween.jump(target);
    else tween.go(target, duration);
    if (!m_frameTimer.isActive()) m_frameTimer.start(kFrameMs, this);
}

void DrawnItem::componentComplete() {
    QQuickItem::componentComplete();
    refresh();
}

void DrawnItem::timerEvent(QTimerEvent* event) {
    if (event->timerId() != m_frameTimer.timerId()) {
        QQuickItem::timerEvent(event);
        return;
    }
    if (!animating()) m_frameTimer.stop();
    frame();
}

void DrawnItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) refresh();
}

void DrawnItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemSceneChange) refresh();
    else if (change == ItemDevicePixelRatioHasChanged) repaint();
    else if (change == ItemVisibleHasChanged && value.boolValue && m_themeDirty) refresh();
}

}
