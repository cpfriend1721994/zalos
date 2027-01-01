#pragma once

#include <QPointer>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

class ZPopupBase;

class ZOverlayAttached : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QQuickItem* overlay READ overlay NOTIFY overlayChanged FINAL)

public:
    explicit ZOverlayAttached(QObject* parent = nullptr);
    ~ZOverlayAttached() override;

    QQuickItem* overlay() const;

signals:
    void overlayChanged();

private:
    void attachToWindow(QQuickWindow* window);
    void disconnectItem();

    QPointer<QQuickItem> m_item;
    QPointer<QQuickWindow> m_window;
};

class ZOverlay : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZOverlay)
    QML_UNCREATABLE("ZOverlay is only available via attached properties.")
    QML_ATTACHED(ZOverlayAttached)

public:
    static ZOverlayAttached* qmlAttachedProperties(QObject* object);
    static QQuickItem* overlayFor(QQuickWindow* window);
    static void registerOpenPopup(ZPopupBase* popup);
    static void unregisterOpenPopup(ZPopupBase* popup);
    static void updateModalDim(QQuickWindow* window);
    static void closeMenusAround(const QQuickItem* row);
};

class ZPopupBase : public QQuickItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZPopupBase)
    Q_PROPERTY(bool opened READ isOpened NOTIFY openedChanged FINAL)
    Q_PROPERTY(bool modal READ isModal WRITE setModal NOTIFY modalChanged FINAL)
    Q_PROPERTY(bool dim READ dim WRITE setDim NOTIFY dimChanged FINAL)
    Q_PROPERTY(int closePolicy READ closePolicy WRITE setClosePolicy NOTIFY closePolicyChanged FINAL)
    Q_PROPERTY(QQuickItem* contentItem READ contentItem WRITE setContentItem NOTIFY contentItemChanged FINAL)
    Q_PROPERTY(QQuickItem* background READ background WRITE setBackground NOTIFY backgroundChanged FINAL)
    Q_PROPERTY(qreal padding READ padding WRITE setPadding RESET resetPadding NOTIFY paddingChanged FINAL)
    Q_PROPERTY(qreal leftPadding READ leftPadding WRITE setLeftPadding RESET resetLeftPadding NOTIFY leftPaddingChanged FINAL)
    Q_PROPERTY(qreal rightPadding READ rightPadding WRITE setRightPadding RESET resetRightPadding NOTIFY rightPaddingChanged FINAL)
    Q_PROPERTY(qreal topPadding READ topPadding WRITE setTopPadding RESET resetTopPadding NOTIFY topPaddingChanged FINAL)
    Q_PROPERTY(qreal bottomPadding READ bottomPadding WRITE setBottomPadding RESET resetBottomPadding NOTIFY bottomPaddingChanged FINAL)
    Q_PROPERTY(qreal leftInset READ leftInset WRITE setLeftInset NOTIFY leftInsetChanged FINAL)
    Q_PROPERTY(qreal rightInset READ rightInset WRITE setRightInset NOTIFY rightInsetChanged FINAL)
    Q_PROPERTY(qreal topInset READ topInset WRITE setTopInset NOTIFY topInsetChanged FINAL)
    Q_PROPERTY(qreal bottomInset READ bottomInset WRITE setBottomInset NOTIFY bottomInsetChanged FINAL)
    Q_PROPERTY(qreal margins READ margins WRITE setMargins NOTIFY marginsChanged FINAL)
    Q_PROPERTY(qreal leftMargin READ leftMargin WRITE setLeftMargin NOTIFY leftMarginChanged FINAL)
    Q_PROPERTY(qreal rightMargin READ rightMargin WRITE setRightMargin NOTIFY rightMarginChanged FINAL)
    Q_PROPERTY(qreal topMargin READ topMargin WRITE setTopMargin NOTIFY topMarginChanged FINAL)
    Q_PROPERTY(qreal bottomMargin READ bottomMargin WRITE setBottomMargin NOTIFY bottomMarginChanged FINAL)
    Q_PROPERTY(bool docked READ isDocked WRITE setDocked NOTIFY dockedChanged FINAL)
    Q_PROPERTY(qreal availableWidth READ availableWidth NOTIFY availableSizeChanged FINAL)
    Q_PROPERTY(qreal availableHeight READ availableHeight NOTIFY availableSizeChanged FINAL)
    Q_PROPERTY(qreal implicitContentWidth READ implicitContentWidth NOTIFY implicitContentWidthChanged FINAL)
    Q_PROPERTY(qreal implicitContentHeight READ implicitContentHeight NOTIFY implicitContentHeightChanged FINAL)
    Q_PROPERTY(qreal implicitBackgroundWidth READ implicitBackgroundWidth NOTIFY implicitBackgroundWidthChanged FINAL)
    Q_PROPERTY(qreal implicitBackgroundHeight READ implicitBackgroundHeight NOTIFY implicitBackgroundHeightChanged FINAL)
    Q_PROPERTY(QQuickItem* popupParent READ popupParent WRITE setPopupParent NOTIFY popupParentChanged FINAL)

public:
    enum ClosePolicyFlag {
        NoAutoClose = 0x00,
        CloseOnPressOutside = 0x01,
        CloseOnPressOutsideParent = 0x02,
        CloseOnEscape = 0x04,
        CloseOnReleaseOutside = 0x08,
    };
    Q_ENUM(ClosePolicyFlag)
    Q_DECLARE_FLAGS(ClosePolicy, ClosePolicyFlag)

    explicit ZPopupBase(QQuickItem* parent = nullptr);
    ~ZPopupBase() override;

    bool isOpened() const { return m_opened; }
    bool isModal() const { return m_modal; }
    void setModal(bool modal);
    bool dim() const { return m_dimExplicit ? m_dim : m_modal; }
    void setDim(bool dim);
    int closePolicy() const { return m_closePolicy; }
    void setClosePolicy(int policy);

    QQuickItem* contentItem() const { return m_contentItem.data(); }
    void setContentItem(QQuickItem* item);
    QQuickItem* background() const { return m_background.data(); }
    void setBackground(QQuickItem* item);

    qreal padding() const { return m_padding; }
    void setPadding(qreal value);
    void resetPadding();
    qreal leftPadding() const { return m_hasLeftPadding ? m_leftPadding : m_padding; }
    void setLeftPadding(qreal value);
    void resetLeftPadding();
    qreal rightPadding() const { return m_hasRightPadding ? m_rightPadding : m_padding; }
    void setRightPadding(qreal value);
    void resetRightPadding();
    qreal topPadding() const { return m_hasTopPadding ? m_topPadding : m_padding; }
    void setTopPadding(qreal value);
    void resetTopPadding();
    qreal bottomPadding() const { return m_hasBottomPadding ? m_bottomPadding : m_padding; }
    void setBottomPadding(qreal value);
    void resetBottomPadding();

    qreal leftInset() const { return m_leftInset; }
    void setLeftInset(qreal value);
    qreal rightInset() const { return m_rightInset; }
    void setRightInset(qreal value);
    qreal topInset() const { return m_topInset; }
    void setTopInset(qreal value);
    qreal bottomInset() const { return m_bottomInset; }
    void setBottomInset(qreal value);

    qreal margins() const { return m_margins; }
    void setMargins(qreal value);
    qreal leftMargin() const { return m_hasLeftMargin ? m_leftMargin : m_margins; }
    void setLeftMargin(qreal value);
    qreal rightMargin() const { return m_hasRightMargin ? m_rightMargin : m_margins; }
    void setRightMargin(qreal value);
    qreal topMargin() const { return m_hasTopMargin ? m_topMargin : m_margins; }
    void setTopMargin(qreal value);
    qreal bottomMargin() const { return m_hasBottomMargin ? m_bottomMargin : m_margins; }
    void setBottomMargin(qreal value);
    bool isDocked() const { return m_docked; }
    void setDocked(bool docked);

    qreal availableWidth() const { return qMax<qreal>(0.0, width() - leftPadding() - rightPadding()); }
    qreal availableHeight() const { return qMax<qreal>(0.0, height() - topPadding() - bottomPadding()); }
    qreal implicitContentWidth() const { return m_contentItem ? m_contentItem->implicitWidth() : 0.0; }
    qreal implicitContentHeight() const { return m_contentItem ? m_contentItem->implicitHeight() : 0.0; }
    qreal implicitBackgroundWidth() const { return m_background ? m_background->implicitWidth() : 0.0; }
    qreal implicitBackgroundHeight() const { return m_background ? m_background->implicitHeight() : 0.0; }

    QQuickItem* popupParent() const { return m_popupParent.data(); }
    void setPopupParent(QQuickItem* item);

    Q_INVOKABLE void open();
    Q_INVOKABLE void close();

    bool containsScenePoint(const QPointF& scenePos) const;
    bool containsParentScenePoint(const QPointF& scenePos) const;
    void notifyHiddenByOverlay();

signals:
    void aboutToShow();
    void aboutToHide();
    void opened();
    void closed();
    void openedChanged();
    void modalChanged();
    void dimChanged();
    void closePolicyChanged();
    void contentItemChanged();
    void backgroundChanged();
    void paddingChanged();
    void leftPaddingChanged();
    void rightPaddingChanged();
    void topPaddingChanged();
    void bottomPaddingChanged();
    void leftInsetChanged();
    void rightInsetChanged();
    void topInsetChanged();
    void bottomInsetChanged();
    void marginsChanged();
    void leftMarginChanged();
    void rightMarginChanged();
    void topMarginChanged();
    void bottomMarginChanged();
    void dockedChanged();
    void availableSizeChanged();
    void implicitContentWidthChanged();
    void implicitContentHeightChanged();
    void implicitBackgroundWidthChanged();
    void implicitBackgroundHeightChanged();
    void popupParentChanged();

protected:
    void componentComplete() override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    void keyPressEvent(QKeyEvent* event) override;
    void updatePolish() override;

private:
    void changePadding(qreal& side, bool& own, bool wanted, qreal value, void (ZPopupBase::*changed)());
    void changeInset(qreal& side, qreal value, void (ZPopupBase::*changed)());
    void syncImplicitSize();
    void layoutChildren();
    QQuickItem* visualParent() const;
    void attachHostIfNeeded(QQuickItem* overlay);
    void detachHost();
    void syncHostGeometry();
    void connectHostAncestors(QQuickItem* overlay);
    void disconnectHostAncestors();

    bool m_opened{false};
    bool m_modal{false};
    bool m_dim{false};
    bool m_dimExplicit{false};
    int m_closePolicy{CloseOnEscape | CloseOnPressOutside};

    QPointer<QQuickItem> m_contentItem;
    QPointer<QQuickItem> m_background;
    QPointer<QQuickItem> m_popupParent;
    QPointer<QQuickItem> m_savedFocus;
    QPointer<QQuickItem> m_popupHost;
    QVector<QMetaObject::Connection> m_hostConnections;

    qreal m_padding{0.0};
    qreal m_leftPadding{0.0};
    qreal m_rightPadding{0.0};
    qreal m_topPadding{0.0};
    qreal m_bottomPadding{0.0};
    bool m_hasLeftPadding{false};
    bool m_hasRightPadding{false};
    bool m_hasTopPadding{false};
    bool m_hasBottomPadding{false};

    qreal m_leftInset{0.0};
    qreal m_rightInset{0.0};
    qreal m_topInset{0.0};
    qreal m_bottomInset{0.0};

    qreal m_margins{-1.0};
    qreal m_leftMargin{0.0};
    qreal m_rightMargin{0.0};
    qreal m_topMargin{0.0};
    qreal m_bottomMargin{0.0};
    bool m_hasLeftMargin{false};
    bool m_hasRightMargin{false};
    bool m_hasTopMargin{false};
    bool m_hasBottomMargin{false};
    bool m_docked{false};
    bool m_openedDocked{false};

    bool m_opening{false};
    bool m_closing{false};
};

Q_DECLARE_OPERATORS_FOR_FLAGS(ZPopupBase::ClosePolicy)

}
