// SPDX-License-Identifier: MIT
#include "window_buffers.h"

#include "platform/os_runtime.h"

#include <QGuiApplication>
#include <QMargins>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGRectangleNode>
#include <QSGRendererInterface>
#include <QVariant>

namespace Zalos::Core::Paint {

namespace {

constexpr qreal kFullRepaintZ = 1e9;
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

}
