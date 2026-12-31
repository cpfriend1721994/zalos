#pragma once

#include "drawn_item.h"
#include "base/conversation_row_data.h"

#include <QColor>

#include <array>

namespace Zalos::Core::Paint {

class AvatarItem;

class ConversationRowItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ConversationRowItem)
    Q_PROPERTY(Zalos::Core::Models::ConversationRowData rowData READ rowData WRITE setRowData NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString convId READ convId NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString name READ name NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString avatarUrl READ avatarUrl NOTIFY rowChanged FINAL)
    Q_PROPERTY(int unreadCount READ unreadCount NOTIFY rowChanged FINAL)
    Q_PROPERTY(int labelId READ labelId NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool isMuted READ isMuted NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool isPinned READ isPinned NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool isArchived READ isArchived NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString labelStyle READ labelStyle WRITE setLabelStyle NOTIFY labelStyleChanged FINAL)
    Q_PROPERTY(QString title READ title NOTIFY textsChanged FINAL)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY textsChanged FINAL)
    Q_PROPERTY(QColor subtitleColor READ subtitleColor NOTIFY textsChanged FINAL)
    Q_PROPERTY(QString timeText READ timeText NOTIFY textsChanged FINAL)
    Q_PROPERTY(bool shortWindow READ shortWindow WRITE setShortWindow NOTIFY shortWindowChanged FINAL)
    Q_PROPERTY(bool selectionMode READ selectionMode WRITE setSelectionMode NOTIFY selectionModeChanged FINAL)
    Q_PROPERTY(bool picked READ picked WRITE setPicked NOTIFY pickedChanged FINAL)
    Q_PROPERTY(bool selected READ selected NOTIFY selectedChanged FINAL)
    Q_PROPERTY(bool hovered READ hovered NOTIFY hoveredChanged FINAL)
    Q_PROPERTY(bool reusing READ reusing WRITE setReusing NOTIFY reusingChanged FINAL)
    Q_PROPERTY(qreal swipeX READ swipeX WRITE setSwipeX NOTIFY swipeXChanged FINAL)
    Q_PROPERTY(qreal swipeRevealWidth READ swipeRevealWidth WRITE setSwipeRevealWidth NOTIFY swipeRevealWidthChanged FINAL)
    Q_PROPERTY(bool isCurrent READ isCurrent WRITE setIsCurrent NOTIFY isCurrentChanged FINAL)
    Q_PROPERTY(bool contentHidden READ contentHidden WRITE setContentHidden NOTIFY contentHiddenChanged FINAL)
    Q_PROPERTY(double now READ now WRITE setNow NOTIFY nowChanged FINAL)
    Q_PROPERTY(double initialNow READ initialNow WRITE setInitialNow NOTIFY initialNowChanged FINAL)

public:
    struct Parts {
        QRectF pickMark;
        QRectF avatar;
        QRectF title;
        QRectF time;
        QRectF subtitle;
        QRectF tagPill;
        QRectF mutedIcon;
        QRectF pinnedIcon;
        QRectF labelIcon;
        QRectF mentionBadge;
        QRectF unreadBadge;
        qreal tagNaturalWidth{0.0};
        bool tagElided{false};
    };

    explicit ConversationRowItem(QQuickItem* parent = nullptr);
    ~ConversationRowItem() override = default;

    Parts layoutParts() const;
    AvatarItem* avatar() const { return m_avatar; }
    qreal badgeScale() const;

    const Models::ConversationRowData& rowData() const { return m_data; }
    void setRowData(const Models::ConversationRowData& data);
    QString convId() const { return m_data.id; }
    QString name() const { return m_data.name; }
    QString avatarUrl() const { return m_data.avatarUrl; }
    int unreadCount() const { return m_data.unreadCount; }
    int labelId() const { return m_data.labelId; }
    bool isMuted() const { return m_data.isMuted; }
    bool isPinned() const { return m_data.isPinned; }
    bool isArchived() const { return m_data.isArchived; }
    QString labelStyle() const { return m_labelStyle; }
    void setLabelStyle(const QString& style) { assign(m_labelStyle, style, &ConversationRowItem::labelStyleChanged); }
    QString title() const { return m_title; }
    QString subtitle() const { return m_subtitle; }
    QColor subtitleColor() const { return m_subtitleColor; }
    QString timeText() const { return m_timeText; }
    bool isCurrent() const { return m_current; }
    void setIsCurrent(bool value) { assign(m_current, value, &ConversationRowItem::isCurrentChanged); }
    bool contentHidden() const { return m_contentHidden; }
    void setContentHidden(bool value) { assign(m_contentHidden, value, &ConversationRowItem::contentHiddenChanged); }
    double now() const { return m_now; }
    void setNow(double now);
    double initialNow() const { return m_initialNow; }
    void setInitialNow(double value) { assign(m_initialNow, value, &ConversationRowItem::initialNowChanged); }
    bool shortWindow() const { return m_shortWindow; }
    void setShortWindow(bool shortWindow) { assign(m_shortWindow, shortWindow, &ConversationRowItem::shortWindowChanged); }
    bool selectionMode() const { return m_selectionMode; }
    void setSelectionMode(bool selectionMode) { assign(m_selectionMode, selectionMode, &ConversationRowItem::selectionModeChanged); }
    bool picked() const { return m_picked; }
    void setPicked(bool picked) { assign(m_picked, picked, &ConversationRowItem::pickedChanged); }
    bool selected() const { return m_selected; }
    bool hovered() const { return m_hovered; }
    bool reusing() const { return m_reusing; }
    void setReusing(bool reusing);
    qreal swipeX() const { return m_swipeX; }
    void setSwipeX(qreal x);
    qreal swipeRevealWidth() const { return m_swipeReveal; }
    void setSwipeRevealWidth(qreal width);
    bool contains(const QPointF& point) const override;

signals:
    void rowChanged();
    void labelStyleChanged();
    void textsChanged();
    void isCurrentChanged();
    void contentHiddenChanged();
    void nowChanged();
    void initialNowChanged();
    void shortWindowChanged();
    void selectionModeChanged();
    void pickedChanged();
    void selectedChanged();
    void hoveredChanged();
    void reusingChanged();
    void swipeXChanged();
    void swipeRevealWidthChanged();
    void primaryClicked(int modifiers);
    void contextMenuRequested(qreal x, qreal y);

protected:
    void measure() override;
    void repaint() override;
    bool animating() const override;
    void frame() override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    enum Layer : quint8 { PinnedLayer, HoverLayer, SelectedLayer, LayerCount };

    void describe();
    QString subtitleNow() const;
    QColor subtitleInk() const;
    void placeAvatar();
    void setHovered(bool hovered);
    void applySwipe(qreal x);
    void settleSwipe();
    void cancelPointer();
    void retargetLayers();
    bool layerWanted(Layer layer) const;
    QColor layerColor(Layer layer) const;
    QFont titleFont() const;
    QFont timeFont() const;
    QFont subtitleFont() const;
    QColor tagFill() const;
    void paintContent(QSGNode* root, const Parts& parts, qreal dpr) const;

    AvatarItem* m_avatar{nullptr};
    Models::ConversationRowData m_data;
    QString m_labelStyle;
    QString m_title;
    QString m_subtitle;
    QString m_timeText;
    bool m_current{false};
    bool m_contentHidden{false};
    double m_now{0.0};
    double m_initialNow{0.0};
    QColor m_subtitleColor;
    qreal m_swipeX{0.0};
    qreal m_swipeReveal{0.0};
    qreal m_swipeBase{0.0};
    QPointF m_pressPoint;
    Tween m_swipe{Tween::Curve::OutCubic};
    std::array<Tween, LayerCount> m_layers;
    Tween m_badgePop{Tween::Curve::OutBack, 1.0};
    bool m_shortWindow{false};
    bool m_selectionMode{false};
    bool m_picked{false};
    bool m_selected{false};
    bool m_hovered{false};
    bool m_reusing{false};
    bool m_pointerDown{false};
    bool m_touchPress{false};
    bool m_dragging{false};
    bool m_contentDirty{true};
};

}
