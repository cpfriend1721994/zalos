#pragma once

#include "drawn_item.h"

#include <QColor>
#include <QVariantList>

#include <array>

namespace Zalos::Core::Paint {

class AvatarItem;

class ConversationRowItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ConversationRowItem)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged FINAL)
    Q_PROPERTY(QString avatarUrl READ avatarUrl WRITE setAvatarUrl NOTIFY avatarUrlChanged FINAL)
    Q_PROPERTY(QVariantList memberAvatars READ memberAvatars WRITE setMemberAvatars NOTIFY memberAvatarsChanged FINAL)
    Q_PROPERTY(int memberCount READ memberCount WRITE setMemberCount NOTIFY memberCountChanged FINAL)
    Q_PROPERTY(bool isOnline READ isOnline WRITE setIsOnline NOTIFY isOnlineChanged FINAL)
    Q_PROPERTY(bool isGroup READ isGroup WRITE setIsGroup NOTIFY isGroupChanged FINAL)
    Q_PROPERTY(bool isOfficial READ isOfficial WRITE setIsOfficial NOTIFY isOfficialChanged FINAL)
    Q_PROPERTY(bool isMuted READ isMuted WRITE setIsMuted NOTIFY isMutedChanged FINAL)
    Q_PROPERTY(bool isPinned READ isPinned WRITE setIsPinned NOTIFY isPinnedChanged FINAL)
    Q_PROPERTY(int unreadCount READ unreadCount WRITE setUnreadCount NOTIFY unreadCountChanged FINAL)
    Q_PROPERTY(bool hasUnreadMention READ hasUnreadMention WRITE setHasUnreadMention NOTIFY hasUnreadMentionChanged FINAL)
    Q_PROPERTY(QString tag READ tag WRITE setTag NOTIFY tagChanged FINAL)
    Q_PROPERTY(QString tagColor READ tagColor WRITE setTagColor NOTIFY tagColorChanged FINAL)
    Q_PROPERTY(QString labelStyle READ labelStyle WRITE setLabelStyle NOTIFY labelStyleChanged FINAL)
    Q_PROPERTY(QString title READ title NOTIFY textsChanged FINAL)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY textsChanged FINAL)
    Q_PROPERTY(QColor subtitleColor READ subtitleColor NOTIFY textsChanged FINAL)
    Q_PROPERTY(bool isTyping READ isTyping WRITE setIsTyping NOTIFY isTypingChanged FINAL)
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
    Q_PROPERTY(bool isHidden READ isHidden WRITE setIsHidden NOTIFY isHiddenChanged FINAL)
    Q_PROPERTY(bool contentHidden READ contentHidden WRITE setContentHidden NOTIFY contentHiddenChanged FINAL)
    Q_PROPERTY(QString previewText READ previewText WRITE setPreviewText NOTIFY previewTextChanged FINAL)
    Q_PROPERTY(QString typingName READ typingName WRITE setTypingName NOTIFY typingNameChanged FINAL)
    Q_PROPERTY(QString draft READ draft WRITE setDraft NOTIFY draftChanged FINAL)
    Q_PROPERTY(QString lastMessage READ lastMessage WRITE setLastMessage NOTIFY lastMessageChanged FINAL)
    Q_PROPERTY(double lastTs READ lastTs WRITE setLastTs NOTIFY lastTsChanged FINAL)
    Q_PROPERTY(QString timestamp READ timestamp WRITE setTimestamp NOTIFY timestampChanged FINAL)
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

    QString name() const { return m_name; }
    void setName(const QString& name) { assign(m_name, name, &ConversationRowItem::nameChanged); }
    QString avatarUrl() const { return m_avatarUrl; }
    void setAvatarUrl(const QString& url) { assign(m_avatarUrl, url, &ConversationRowItem::avatarUrlChanged); }
    QVariantList memberAvatars() const { return m_memberAvatars; }
    void setMemberAvatars(const QVariantList& members) { assign(m_memberAvatars, members, &ConversationRowItem::memberAvatarsChanged); }
    int memberCount() const { return m_memberCount; }
    void setMemberCount(int count) { assign(m_memberCount, count, &ConversationRowItem::memberCountChanged); }
    bool isOnline() const { return m_online; }
    void setIsOnline(bool online) { assign(m_online, online, &ConversationRowItem::isOnlineChanged); }
    bool isGroup() const { return m_group; }
    void setIsGroup(bool group) { assign(m_group, group, &ConversationRowItem::isGroupChanged); }
    bool isOfficial() const { return m_official; }
    void setIsOfficial(bool official) { assign(m_official, official, &ConversationRowItem::isOfficialChanged); }
    bool isMuted() const { return m_muted; }
    void setIsMuted(bool muted) { assign(m_muted, muted, &ConversationRowItem::isMutedChanged); }
    bool isPinned() const { return m_pinned; }
    void setIsPinned(bool pinned);
    int unreadCount() const { return m_unread; }
    void setUnreadCount(int count);
    bool hasUnreadMention() const { return m_mention; }
    void setHasUnreadMention(bool mention) { assign(m_mention, mention, &ConversationRowItem::hasUnreadMentionChanged); }
    QString tag() const { return m_tag; }
    void setTag(const QString& tag) { assign(m_tag, tag, &ConversationRowItem::tagChanged); }
    QString tagColor() const { return m_tagColor; }
    void setTagColor(const QString& color) { assign(m_tagColor, color, &ConversationRowItem::tagColorChanged); }
    QString labelStyle() const { return m_labelStyle; }
    void setLabelStyle(const QString& style) { assign(m_labelStyle, style, &ConversationRowItem::labelStyleChanged); }
    QString title() const { return m_title; }
    QString subtitle() const { return m_subtitle; }
    QColor subtitleColor() const { return m_subtitleColor; }
    bool isTyping() const { return m_typing; }
    void setIsTyping(bool typing) { assign(m_typing, typing, &ConversationRowItem::isTypingChanged); }
    QString timeText() const { return m_timeText; }
    bool isCurrent() const { return m_current; }
    void setIsCurrent(bool value) { assign(m_current, value, &ConversationRowItem::isCurrentChanged); }
    bool isHidden() const { return m_hidden; }
    void setIsHidden(bool value) { assign(m_hidden, value, &ConversationRowItem::isHiddenChanged); }
    bool contentHidden() const { return m_contentHidden; }
    void setContentHidden(bool value) { assign(m_contentHidden, value, &ConversationRowItem::contentHiddenChanged); }
    QString previewText() const { return m_previewText; }
    void setPreviewText(const QString& value) { assign(m_previewText, value, &ConversationRowItem::previewTextChanged); }
    QString typingName() const { return m_typingName; }
    void setTypingName(const QString& value) { assign(m_typingName, value, &ConversationRowItem::typingNameChanged); }
    QString draft() const { return m_draft; }
    void setDraft(const QString& value) { assign(m_draft, value, &ConversationRowItem::draftChanged); }
    QString lastMessage() const { return m_lastMessage; }
    void setLastMessage(const QString& value) { assign(m_lastMessage, value, &ConversationRowItem::lastMessageChanged); }
    double lastTs() const { return m_lastTs; }
    void setLastTs(double value) { assign(m_lastTs, value, &ConversationRowItem::lastTsChanged); }
    QString timestamp() const { return m_timestamp; }
    void setTimestamp(const QString& value) { assign(m_timestamp, value, &ConversationRowItem::timestampChanged); }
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
    void nameChanged();
    void avatarUrlChanged();
    void memberAvatarsChanged();
    void memberCountChanged();
    void isOnlineChanged();
    void isGroupChanged();
    void isOfficialChanged();
    void isMutedChanged();
    void isPinnedChanged();
    void unreadCountChanged();
    void hasUnreadMentionChanged();
    void tagChanged();
    void tagColorChanged();
    void labelStyleChanged();
    void textsChanged();
    void isTypingChanged();
    void isCurrentChanged();
    void isHiddenChanged();
    void contentHiddenChanged();
    void previewTextChanged();
    void typingNameChanged();
    void draftChanged();
    void lastMessageChanged();
    void lastTsChanged();
    void timestampChanged();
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
    QString m_name;
    QString m_avatarUrl;
    QString m_tag;
    QString m_tagColor;
    QString m_labelStyle;
    QString m_title;
    QString m_subtitle;
    QString m_timeText;
    bool m_current{false};
    bool m_hidden{false};
    bool m_contentHidden{false};
    QString m_previewText;
    QString m_typingName;
    QString m_draft;
    QString m_lastMessage;
    double m_lastTs{0.0};
    QString m_timestamp;
    double m_now{0.0};
    double m_initialNow{0.0};
    QVariantList m_memberAvatars;
    QColor m_subtitleColor;
    qreal m_swipeX{0.0};
    qreal m_swipeReveal{0.0};
    qreal m_swipeBase{0.0};
    QPointF m_pressPoint;
    Tween m_swipe{Tween::Curve::OutCubic};
    std::array<Tween, LayerCount> m_layers;
    Tween m_badgePop{Tween::Curve::OutBack, 1.0};
    int m_memberCount{0};
    int m_unread{0};
    bool m_online{false};
    bool m_group{false};
    bool m_official{false};
    bool m_muted{false};
    bool m_pinned{false};
    bool m_mention{false};
    bool m_typing{false};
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
