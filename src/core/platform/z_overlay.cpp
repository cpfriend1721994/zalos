#include "platform/z_overlay.h"

#include <QColor>
#include <QEvent>
#include <QHash>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QSGSimpleRectNode>
#include <QVector>

namespace Zalos::Core::Platform {

namespace {

class ModalDimItem : public QQuickItem {
public:
    explicit ModalDimItem(QQuickItem* parent = nullptr) : QQuickItem(parent) {
        setFlag(ItemHasContents, true);
        setAcceptedMouseButtons(Qt::AllButtons);
        setAcceptHoverEvents(true);
        setVisible(false);
    }

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override {
        auto* node = static_cast<QSGSimpleRectNode*>(oldNode);
        if (!node) node = new QSGSimpleRectNode;
        node->setRect(boundingRect());
        node->setColor(QColor(0, 0, 0, 96));
        return node;
    }

    void mousePressEvent(QMouseEvent* event) override { event->accept(); }
    void mouseReleaseEvent(QMouseEvent* event) override { event->accept(); }
    void wheelEvent(QWheelEvent* event) override { event->accept(); }
    void hoverMoveEvent(QHoverEvent* event) override { event->accept(); }
};

class OverlayHost;

class OverlayFilter;

struct WindowOverlayState {
    QPointer<OverlayHost> overlay;
    QPointer<ModalDimItem> dimItem;
    QPointer<QObject> filter;
    QVector<QPointer<ZPopupBase>> popups;
    quint64 zCounter{10};
};

QHash<QQuickWindow*, WindowOverlayState>& overlayStates() {
    static QHash<QQuickWindow*, WindowOverlayState> states;
    return states;
}

class OverlayFilter : public QObject {
public:
    explicit OverlayFilter(QQuickWindow* window) : QObject(window), m_window(window) {}

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched != m_window || !m_window) return false;
        auto it = overlayStates().find(m_window);
        if (it == overlayStates().end() || it->popups.isEmpty()) return false;

        if (event->type() == QEvent::ShortcutOverride) {
            auto* key = static_cast<QKeyEvent*>(event);
            if (key->key() != Qt::Key_Escape) return false;
            for (qsizetype i = it->popups.size() - 1; i >= 0; --i) {
                QPointer<ZPopupBase> popup = it->popups.at(i);
                if (!popup || !popup->isOpened()) continue;
                if ((popup->closePolicy() & ZPopupBase::CloseOnEscape) != 0 || popup->isModal()) {
                    event->accept();
                    return true;
                }
            }
            return false;
        }

        if (event->type() == QEvent::KeyPress) {
            auto* key = static_cast<QKeyEvent*>(event);
            if (key->key() != Qt::Key_Escape) return false;
            for (qsizetype i = it->popups.size() - 1; i >= 0; --i) {
                QPointer<ZPopupBase> popup = it->popups.at(i);
                if (!popup || !popup->isOpened()) continue;
                const int policy = popup->closePolicy();
                if ((policy & ZPopupBase::CloseOnEscape) != 0) {
                    popup->close();
                    return true;
                }
                if (popup->isModal()) return true;
            }
            return false;
        }

        if (event->type() == QEvent::MouseButtonPress) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            const QPointF scenePos = mouse->scenePosition();
            QVector<QPointer<ZPopupBase>> snapshot = it->popups;
            bool consumed = false;
            for (qsizetype i = snapshot.size() - 1; i >= 0; --i) {
                QPointer<ZPopupBase> popup = snapshot.at(i);
                if (!popup || !popup->isOpened()) continue;
                if (popup->containsScenePoint(scenePos)) break;
                const int policy = popup->closePolicy();
                const bool ignoreParent = (policy & ZPopupBase::CloseOnPressOutsideParent) != 0
                                          && popup->containsParentScenePoint(scenePos);
                if (!ignoreParent && ((policy & (ZPopupBase::CloseOnPressOutside | ZPopupBase::CloseOnPressOutsideParent)) != 0)) {
                    popup->close();
                    if (popup && popup->isModal()) {
                        consumed = true;
                        break;
                    }
                } else if (popup->isModal()) {
                    consumed = true;
                    break;
                }
            }
            return consumed;
        }

        return false;
    }

private:
    QPointer<QQuickWindow> m_window;
};

class OverlayHost : public QQuickItem {
public:
    explicit OverlayHost(QQuickWindow* window) : QQuickItem(window->contentItem()), m_window(window) {
        setZ(100000.0);
        setSize(QSizeF(window->width(), window->height()));
        connect(window, &QQuickWindow::widthChanged, this, [this](int w) { setWidth(w); });
        connect(window, &QQuickWindow::heightChanged, this, [this](int h) { setHeight(h); });
        connect(window, &QObject::destroyed, [window]() { overlayStates().remove(window); });
    }

private:
    QPointer<QQuickWindow> m_window;
};

void ensureDimSize(WindowOverlayState& state) {
    if (!state.overlay || !state.dimItem) return;
    state.dimItem->setSize(QSizeF(state.overlay->width(), state.overlay->height()));
}

}

ZOverlayAttached::ZOverlayAttached(QObject* parent) : QObject(parent) {
    if (auto* item = qobject_cast<QQuickItem*>(parent)) {
        m_item = item;
        attachToWindow(item->window());
        connect(item, &QQuickItem::windowChanged, this, [this](QQuickWindow* win) { attachToWindow(win); });
    } else if (auto* win = qobject_cast<QQuickWindow*>(parent)) {
        attachToWindow(win);
    }
}

ZOverlayAttached::~ZOverlayAttached() {
    disconnectItem();
}

void ZOverlayAttached::disconnectItem() {
    if (m_item) disconnect(m_item, nullptr, this, nullptr);
}

void ZOverlayAttached::attachToWindow(QQuickWindow* window) {
    if (m_window == window) return;
    m_window = window;
    emit overlayChanged();
}

QQuickItem* ZOverlayAttached::overlay() const {
    return ZOverlay::overlayFor(m_window);
}

ZOverlayAttached* ZOverlay::qmlAttachedProperties(QObject* object) {
    return new ZOverlayAttached(object);
}

QQuickItem* ZOverlay::overlayFor(QQuickWindow* window) {
    if (!window || !window->contentItem()) return nullptr;
    WindowOverlayState& state = overlayStates()[window];
    if (!state.overlay) {
        state.overlay = new OverlayHost(window);
        state.dimItem = new ModalDimItem(state.overlay);
        ensureDimSize(state);
        QObject::connect(state.overlay, &QQuickItem::widthChanged, state.dimItem,
                         [dim = state.dimItem, ov = state.overlay]() { if (dim && ov) dim->setWidth(ov->width()); });
        QObject::connect(state.overlay, &QQuickItem::heightChanged, state.dimItem,
                         [dim = state.dimItem, ov = state.overlay]() { if (dim && ov) dim->setHeight(ov->height()); });
    }
    return state.overlay;
}

void ZOverlay::registerOpenPopup(ZPopupBase* popup) {
    if (!popup || !popup->window()) return;
    QQuickWindow* win = popup->window();
    overlayFor(win);
    WindowOverlayState& state = overlayStates()[win];
    if (!state.filter) {
        auto* filter = new OverlayFilter(win);
        state.filter = filter;
        win->installEventFilter(filter);
    }
    state.popups.removeAll(popup);
    state.popups.append(popup);
    popup->setZ(static_cast<qreal>(++state.zCounter));
    updateModalDim(win);
}

void ZOverlay::unregisterOpenPopup(ZPopupBase* popup) {
    if (!popup) return;
    for (auto it = overlayStates().begin(); it != overlayStates().end(); ++it) {
        const qsizetype before = it->popups.size();
        it->popups.removeAll(popup);
        it->popups.removeAll(nullptr);
        if (it->popups.size() != before) updateModalDim(it.key());
    }
}

void ZOverlay::closeMenusAround(const QQuickItem* row) {
    if (!row || !row->window()) return;
    const auto state = overlayStates().constFind(row->window());
    if (state == overlayStates().cend()) return;
    QPointer<ZPopupBase> menu;
    for (const auto& popup : state->popups) {
        if (popup && popup->contentItem() && popup->contentItem()->isAncestorOf(row)) menu = popup;
    }
    while (menu) {
        QPointer<ZPopupBase> owner = qobject_cast<ZPopupBase*>(menu->property("owner").value<QObject*>());
        menu->close();
        menu = owner;
    }
}

void ZOverlay::updateModalDim(QQuickWindow* window) {
    if (!window) return;
    auto it = overlayStates().find(window);
    if (it == overlayStates().end() || !it->dimItem) return;
    ZPopupBase* topModal = nullptr;
    for (qsizetype i = it->popups.size() - 1; i >= 0; --i) {
        ZPopupBase* p = it->popups.at(i);
        if (p && p->isOpened() && p->dim()) {
            topModal = p;
            break;
        }
    }
    if (!topModal) {
        it->dimItem->setVisible(false);
        return;
    }
    ensureDimSize(*it);
    it->dimItem->setZ(topModal->z() - 0.5);
    it->dimItem->setVisible(true);
}

ZPopupBase::ZPopupBase(QQuickItem* parent) : QQuickItem(parent) {
    setVisible(false);
    setFlag(ItemIsFocusScope, true);
}

ZPopupBase::~ZPopupBase() {
    disconnectHostAncestors();
    ZOverlay::unregisterOpenPopup(this);
    if (m_popupHost) {
        if (m_background && m_background->parentItem() == m_popupHost) m_background->setParentItem(nullptr);
        if (m_contentItem && m_contentItem->parentItem() == m_popupHost) m_contentItem->setParentItem(nullptr);
        delete m_popupHost;
    }
}

QQuickItem* ZPopupBase::visualParent() const {
    return (m_opened && m_popupHost) ? m_popupHost.data() : const_cast<ZPopupBase*>(this);
}

void ZPopupBase::connectHostAncestors(QQuickItem* overlay) {
    disconnectHostAncestors();
    if (!m_popupHost || !overlay) return;
    QQuickItem* stop = overlay->parentItem();
    for (QQuickItem* item = this; item && item != stop; item = item->parentItem()) {
        m_hostConnections.append(connect(item, &QQuickItem::xChanged, this, [this]() { syncHostGeometry(); }));
        m_hostConnections.append(connect(item, &QQuickItem::yChanged, this, [this]() { syncHostGeometry(); }));
        m_hostConnections.append(connect(item, &QQuickItem::widthChanged, this, [this]() { syncHostGeometry(); }));
        m_hostConnections.append(connect(item, &QQuickItem::heightChanged, this, [this]() { syncHostGeometry(); }));
        m_hostConnections.append(connect(item, &QQuickItem::visibleChanged, this, [this]() { syncHostGeometry(); }));
    }
    m_hostConnections.append(connect(this, &QQuickItem::zChanged, this, [this]() { syncHostGeometry(); }));
}

void ZPopupBase::disconnectHostAncestors() {
    for (const auto& conn : std::as_const(m_hostConnections)) disconnect(conn);
    m_hostConnections.clear();
}

void ZPopupBase::attachHostIfNeeded(QQuickItem* overlay) {
    const bool needsHost = overlay && parentItem() && parentItem() != overlay;
    if (!needsHost) {
        detachHost();
        return;
    }
    if (!m_popupHost) {
        m_popupHost = new QQuickItem(overlay);
        m_popupHost->setVisible(false);
    } else if (m_popupHost->parentItem() != overlay) {
        m_popupHost->setParentItem(overlay);
    }
    if (m_background) {
        m_background->setParentItem(m_popupHost);
        m_background->setZ(-1.0);
    }
    if (m_contentItem) {
        m_contentItem->setParentItem(m_popupHost);
        m_contentItem->setZ(0.0);
    }
    connectHostAncestors(overlay);
    syncHostGeometry();
}

void ZPopupBase::detachHost() {
    disconnectHostAncestors();
    if (!m_popupHost) return;
    m_popupHost->setVisible(false);
}

void ZPopupBase::syncHostGeometry() {
    if (!m_popupHost) return;
    QQuickItem* overlay = ZOverlay::overlayFor(window());
    if (!overlay || !m_opened) {
        m_popupHost->setVisible(false);
        return;
    }
    QPointF pos = mapToItem(overlay, QPointF(0.0, 0.0));
    if (m_margins >= 0.0 || m_hasLeftMargin || m_hasRightMargin || m_hasTopMargin || m_hasBottomMargin) {
        const qreal lm = leftMargin() >= 0.0 ? leftMargin() : 0.0;
        const qreal rm = rightMargin() >= 0.0 ? rightMargin() : 0.0;
        const qreal tm = topMargin() >= 0.0 ? topMargin() : 0.0;
        const qreal bm = bottomMargin() >= 0.0 ? bottomMargin() : 0.0;
        const qreal maxX = qMax(lm, overlay->width() - width() - rm);
        const qreal maxY = qMax(tm, overlay->height() - height() - bm);
        pos.setX(qBound(lm, pos.x(), maxX));
        pos.setY(qBound(tm, pos.y(), maxY));
    }
    m_popupHost->setPosition(pos);
    m_popupHost->setSize(size());
    m_popupHost->setZ(z());
    m_popupHost->setVisible(isVisible());
}

void ZPopupBase::componentComplete() {
    QQuickItem::componentComplete();
    if (!m_contentItem) {
        const auto children = childItems();
        for (QQuickItem* child : children) {
            if (!child || child == m_background || child == m_popupHost) continue;
            setContentItem(child);
            break;
        }
    }
}

void ZPopupBase::setModal(bool modal) {
    if (m_modal == modal) return;
    const bool oldDim = dim();
    m_modal = modal;
    emit modalChanged();
    if (oldDim != dim()) {
        emit dimChanged();
        if (m_opened) ZOverlay::updateModalDim(window());
    }
}

void ZPopupBase::setDim(bool dimValue) {
    const bool oldDim = dim();
    m_dimExplicit = true;
    m_dim = dimValue;
    if (oldDim != dim()) {
        emit dimChanged();
        if (m_opened) ZOverlay::updateModalDim(window());
    }
}

void ZPopupBase::setClosePolicy(int policy) {
    if (m_closePolicy == policy) return;
    m_closePolicy = policy;
    emit closePolicyChanged();
}

void ZPopupBase::setContentItem(QQuickItem* item) {
    if (m_contentItem == item) return;
    if (m_contentItem) disconnect(m_contentItem, nullptr, this, nullptr);
    m_contentItem = item;
    if (m_contentItem) {
        m_contentItem->setParentItem(visualParent());
        m_contentItem->setZ(0.0);
        connect(m_contentItem, &QQuickItem::implicitWidthChanged, this, [this]() {
            emit implicitContentWidthChanged();
            syncImplicitSize();
            polish();
        });
        connect(m_contentItem, &QQuickItem::implicitHeightChanged, this, [this]() {
            emit implicitContentHeightChanged();
            syncImplicitSize();
            polish();
        });
    }
    emit contentItemChanged();
    emit implicitContentWidthChanged();
    emit implicitContentHeightChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::setBackground(QQuickItem* item) {
    if (m_background == item) return;
    if (m_background) disconnect(m_background, nullptr, this, nullptr);
    m_background = item;
    if (m_background) {
        m_background->setParentItem(visualParent());
        m_background->setZ(-1.0);
        connect(m_background, &QQuickItem::implicitWidthChanged, this, [this]() {
            emit implicitBackgroundWidthChanged();
            syncImplicitSize();
            polish();
        });
        connect(m_background, &QQuickItem::implicitHeightChanged, this, [this]() {
            emit implicitBackgroundHeightChanged();
            syncImplicitSize();
            polish();
        });
    }
    emit backgroundChanged();
    emit implicitBackgroundWidthChanged();
    emit implicitBackgroundHeightChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::setPadding(qreal value) {
    if (qFuzzyCompare(1.0 + m_padding, 1.0 + value)) return;
    m_padding = value;
    emit paddingChanged();
    if (!m_hasLeftPadding) emit leftPaddingChanged();
    if (!m_hasRightPadding) emit rightPaddingChanged();
    if (!m_hasTopPadding) emit topPaddingChanged();
    if (!m_hasBottomPadding) emit bottomPaddingChanged();
    emit availableSizeChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::resetPadding() { setPadding(0.0); }

void ZPopupBase::setLeftPadding(qreal value) {
    if (m_hasLeftPadding && qFuzzyCompare(1.0 + m_leftPadding, 1.0 + value)) return;
    m_hasLeftPadding = true;
    m_leftPadding = value;
    emit leftPaddingChanged();
    emit availableSizeChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::resetLeftPadding() {
    if (!m_hasLeftPadding) return;
    m_hasLeftPadding = false;
    m_leftPadding = 0.0;
    emit leftPaddingChanged();
    emit availableSizeChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::setRightPadding(qreal value) {
    if (m_hasRightPadding && qFuzzyCompare(1.0 + m_rightPadding, 1.0 + value)) return;
    m_hasRightPadding = true;
    m_rightPadding = value;
    emit rightPaddingChanged();
    emit availableSizeChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::resetRightPadding() {
    if (!m_hasRightPadding) return;
    m_hasRightPadding = false;
    m_rightPadding = 0.0;
    emit rightPaddingChanged();
    emit availableSizeChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::setTopPadding(qreal value) {
    if (m_hasTopPadding && qFuzzyCompare(1.0 + m_topPadding, 1.0 + value)) return;
    m_hasTopPadding = true;
    m_topPadding = value;
    emit topPaddingChanged();
    emit availableSizeChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::resetTopPadding() {
    if (!m_hasTopPadding) return;
    m_hasTopPadding = false;
    m_topPadding = 0.0;
    emit topPaddingChanged();
    emit availableSizeChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::setBottomPadding(qreal value) {
    if (m_hasBottomPadding && qFuzzyCompare(1.0 + m_bottomPadding, 1.0 + value)) return;
    m_hasBottomPadding = true;
    m_bottomPadding = value;
    emit bottomPaddingChanged();
    emit availableSizeChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::resetBottomPadding() {
    if (!m_hasBottomPadding) return;
    m_hasBottomPadding = false;
    m_bottomPadding = 0.0;
    emit bottomPaddingChanged();
    emit availableSizeChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::setLeftInset(qreal value) {
    if (qFuzzyCompare(1.0 + m_leftInset, 1.0 + value)) return;
    m_leftInset = value;
    emit leftInsetChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::setRightInset(qreal value) {
    if (qFuzzyCompare(1.0 + m_rightInset, 1.0 + value)) return;
    m_rightInset = value;
    emit rightInsetChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::setTopInset(qreal value) {
    if (qFuzzyCompare(1.0 + m_topInset, 1.0 + value)) return;
    m_topInset = value;
    emit topInsetChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::setBottomInset(qreal value) {
    if (qFuzzyCompare(1.0 + m_bottomInset, 1.0 + value)) return;
    m_bottomInset = value;
    emit bottomInsetChanged();
    syncImplicitSize();
    polish();
}

void ZPopupBase::setMargins(qreal value) {
    if (qFuzzyCompare(1.0 + m_margins, 1.0 + value)) return;
    m_margins = value;
    emit marginsChanged();
    if (!m_hasLeftMargin) emit leftMarginChanged();
    if (!m_hasRightMargin) emit rightMarginChanged();
    if (!m_hasTopMargin) emit topMarginChanged();
    if (!m_hasBottomMargin) emit bottomMarginChanged();
}

void ZPopupBase::setLeftMargin(qreal value) {
    m_hasLeftMargin = true;
    m_leftMargin = value;
    emit leftMarginChanged();
}

void ZPopupBase::setRightMargin(qreal value) {
    m_hasRightMargin = true;
    m_rightMargin = value;
    emit rightMarginChanged();
}

void ZPopupBase::setTopMargin(qreal value) {
    m_hasTopMargin = true;
    m_topMargin = value;
    emit topMarginChanged();
}

void ZPopupBase::setBottomMargin(qreal value) {
    m_hasBottomMargin = true;
    m_bottomMargin = value;
    emit bottomMarginChanged();
}

void ZPopupBase::setPopupParent(QQuickItem* item) {
    if (m_popupParent == item) return;
    m_popupParent = item;
    emit popupParentChanged();
}

void ZPopupBase::syncImplicitSize() {
    const qreal iw = qMax(implicitBackgroundWidth() + m_leftInset + m_rightInset,
                          implicitContentWidth() + leftPadding() + rightPadding());
    const qreal ih = qMax(implicitBackgroundHeight() + m_topInset + m_bottomInset,
                          implicitContentHeight() + topPadding() + bottomPadding());
    setImplicitSize(iw, ih);
}

void ZPopupBase::layoutChildren() {
    if (m_background) {
        m_background->setX(m_leftInset);
        m_background->setY(m_topInset);
        m_background->setWidth(qMax<qreal>(0.0, width() - m_leftInset - m_rightInset));
        m_background->setHeight(qMax<qreal>(0.0, height() - m_topInset - m_bottomInset));
    }
    if (m_contentItem) {
        m_contentItem->setX(leftPadding());
        m_contentItem->setY(topPadding());
        m_contentItem->setWidth(availableWidth());
        m_contentItem->setHeight(availableHeight());
    }
}

void ZPopupBase::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        emit availableSizeChanged();
        layoutChildren();
    }
    if (m_opened && m_popupHost) syncHostGeometry();
}

void ZPopupBase::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged) {
        if (m_popupHost) m_popupHost->setVisible(value.boolValue && m_opened);
        if (!value.boolValue && m_opened && !m_closing) {
            notifyHiddenByOverlay();
        }
    } else if (change == ItemSceneChange && m_opened) {
        ZOverlay::unregisterOpenPopup(this);
        if (value.window) {
            ZOverlay::registerOpenPopup(this);
            attachHostIfNeeded(ZOverlay::overlayFor(value.window));
        } else {
            detachHost();
        }
    }
}

void ZPopupBase::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape && (m_closePolicy & CloseOnEscape) != 0) {
        event->accept();
        close();
        return;
    }
    QQuickItem::keyPressEvent(event);
}

void ZPopupBase::updatePolish() {
    layoutChildren();
    if (m_opened && m_popupHost) syncHostGeometry();
}

void ZPopupBase::open() {
    if (m_opened || m_opening) return;
    m_opening = true;
    emit aboutToShow();
    if (window()) m_savedFocus = window()->activeFocusItem();
    syncImplicitSize();
    layoutChildren();
    m_opened = true;
    setVisible(true);
    ZOverlay::registerOpenPopup(this);
    if (window()) attachHostIfNeeded(ZOverlay::overlayFor(window()));
    if (hasFocus() || m_modal) {
        QQuickItem::forceActiveFocus(Qt::PopupFocusReason);
    }
    emit openedChanged();
    emit opened();
    m_opening = false;
}

void ZPopupBase::close() {
    if (!m_opened || m_closing) return;
    m_closing = true;
    emit aboutToHide();
    m_opened = false;
    setVisible(false);
    detachHost();
    ZOverlay::unregisterOpenPopup(this);
    if (m_savedFocus && (hasFocus() || m_modal) && m_savedFocus->isVisible()) {
        m_savedFocus->forceActiveFocus(Qt::PopupFocusReason);
    }
    m_savedFocus = nullptr;
    emit openedChanged();
    emit closed();
    m_closing = false;
}

void ZPopupBase::notifyHiddenByOverlay() {
    if (!m_opened) return;
    m_closing = true;
    emit aboutToHide();
    m_opened = false;
    detachHost();
    ZOverlay::unregisterOpenPopup(this);
    emit openedChanged();
    emit closed();
    m_closing = false;
}

bool ZPopupBase::containsScenePoint(const QPointF& scenePos) const {
    const QQuickItem* hit = (m_opened && m_popupHost) ? m_popupHost.data() : static_cast<const QQuickItem*>(this);
    return hit->boundingRect().contains(hit->mapFromScene(scenePos));
}

bool ZPopupBase::containsParentScenePoint(const QPointF& scenePos) const {
    if (!m_popupParent) return false;
    return m_popupParent->boundingRect().contains(m_popupParent->mapFromScene(scenePos));
}

}
