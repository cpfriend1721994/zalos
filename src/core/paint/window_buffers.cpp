// SPDX-License-Identifier: MIT
#include "window_buffers.h"

#include "platform/os_runtime.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QMargins>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGRectangleNode>
#include <QSGRendererInterface>
#include <QTimer>
#include <QVariant>

namespace Zalos::Core::Paint {

namespace {

constexpr qreal kFullRepaintZ = 1e9;
constexpr int kStillMs = 250;
constexpr int kStillTries = 40;
constexpr char kClientDecorated[] = "zalosClientDecorated";

class FullRepaintItem final : public QQuickItem {
public:
    explicit FullRepaintItem(QQuickItem* parent) : QQuickItem(parent) {
        setParent(parent);
        setObjectName(QStringLiteral("zalosFullRepaint"));
        setFlag(ItemHasContents);
        setZ(kFullRepaintZ);
    }

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override {
        auto* node = static_cast<QSGRectangleNode*>(oldNode);
        if (!node) {
            node = window()->createRectangleNode();
            node->setColor(Qt::transparent);
        }
        node->setRect(boundingRect());
        node->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
        return node;
    }
};

class StillWindowRelease final : public QObject {
public:
    explicit StillWindowRelease(QQuickWindow* window) : QObject(window), m_window(window) {
        setObjectName(QStringLiteral("zalosStillRelease"));
        m_timer.setSingleShot(true);
        connect(&m_timer, &QTimer::timeout, this, &StillWindowRelease::check);
        connect(window, &QQuickWindow::frameSwapped, this, [this]() { m_sinceFrame.restart(); });
        m_sinceFrame.start();
        m_timer.start(kStillMs);
    }

private:
    void check() {
        const qint64 left = kStillMs - m_sinceFrame.elapsed();
        if (left <= 0) releaseWindowBuffers(m_window);
        if (left <= 0 || ++m_tries >= kStillTries) {
            setObjectName(QString());
            deleteLater();
            return;
        }
        m_timer.start(int(left));
    }

    QQuickWindow* m_window;
    QTimer m_timer;
    QElapsedTimer m_sinceFrame;
    int m_tries{0};
};

bool otherWindowShown(const QQuickWindow* window) {
    const auto windows = QGuiApplication::topLevelWindows();
    for (const QWindow* other : windows) {
        if (other != window && other->isVisible()) return true;
    }
    return false;
}

}

void requestFullRepaint(QQuickWindow* window) {
    if (!window) return;
    QQuickItem* root = window->contentItem();
    QQuickItem* item = root->findChild<QQuickItem*>(QStringLiteral("zalosFullRepaint"), Qt::FindDirectChildrenOnly);
    if (!item) item = new FullRepaintItem(root);
    item->setSize(QSizeF(window->size()));
    item->update();
}

void noteWindowDecoration(QQuickWindow* window) {
    if (!window || !window->isExposed()) return;
    window->setProperty(kClientDecorated, !window->frameMargins().isNull());
}

bool releaseWindowBuffers(QQuickWindow* window) {
    if (!window || !QGuiApplication::platformName().startsWith(QLatin1String("wayland"))) return false;
    if (window->isVisible() && !window->isExposed()) return false;
    const QSGRendererInterface* renderer = window->rendererInterface();
    if (!renderer || renderer->graphicsApi() != QSGRendererInterface::Software) return false;
    if (window->property(kClientDecorated).toBool() || !window->frameMargins().isNull()) return false;
    if (otherWindowShown(window)) return false;
    if (Platform::OsRuntime::discardWaylandBufferPages() == 0) return false;
    requestFullRepaint(window);
    return true;
}

void releaseWindowBuffersWhenStill(QQuickWindow* window) {
    if (!window || !QGuiApplication::platformName().startsWith(QLatin1String("wayland"))) return;
    if (window->findChild<QObject*>(QStringLiteral("zalosStillRelease"), Qt::FindDirectChildrenOnly)) return;
    new StillWindowRelease(window);
}

}
