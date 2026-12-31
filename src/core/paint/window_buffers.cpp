// SPDX-License-Identifier: MIT
#include "window_buffers.h"

#include "platform/os_runtime.h"

#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGRectangleNode>
#include <QSGRendererInterface>

namespace Zalos::Core::Paint {

namespace {

constexpr qreal kFullRepaintZ = 1e9;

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

bool otherWindowCreated(const QQuickWindow* window) {
    const auto windows = QGuiApplication::topLevelWindows();
    for (const QWindow* other : windows) {
        if (other != window && other->handle()) return true;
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

bool releaseWindowBuffers(QQuickWindow* window) {
    if (!window || window->isVisible() || !window->handle()) return false;
    if (!QGuiApplication::platformName().startsWith(QLatin1String("wayland")) || !window->isSceneGraphInitialized()) return false;
    const QSGRendererInterface* renderer = window->rendererInterface();
    if (!renderer || renderer->graphicsApi() != QSGRendererInterface::Software) return false;
    const int height = window->height();
    window->setHeight(height + 1);
    const bool replaced = window->height() != height && !window->grabWindow().isNull();
    window->setHeight(height);
    if (replaced && !otherWindowCreated(window)) Platform::OsRuntime::discardWaylandBufferPages();
    requestFullRepaint(window);
    return replaced;
}

}
