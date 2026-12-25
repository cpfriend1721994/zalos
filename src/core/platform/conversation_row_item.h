#pragma once

#include <QBasicTimer>
#include <QElapsedTimer>
#include <QQuickItem>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <array>

namespace Zalos::Core::Platform {

class AvatarItem;

class ConversationRowItem : public QQuickItem {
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
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged FINAL)
    Q_PROPERTY(QString subtitle READ subtitle WRITE setSubtitle NOTIFY subtitleChanged FINAL)
    Q_PROPERTY(QColor subtitleColor READ subtitleColor WRITE setSubtitleColor NOTIFY subtitleColorChanged FINAL)
    Q_PROPERTY(bool isTyping READ isTyping WRITE setIsTyping NOTIFY isTypingChanged FINAL)
    Q_PROPERTY(QString timeText READ timeText WRITE setTimeText NOTIFY timeTextChanged FINAL)
    Q_PROPERTY(bool shortWindow READ shortWindow WRITE setShortWindow NOTIFY shortWindowChanged FINAL)
    Q_PROPERTY(bool selectionMode READ selectionMode WRITE setSelectionMode NOTIFY selectionModeChanged FINAL)
    Q_PROPERTY(bool picked READ picked WRITE setPicked NOTIFY pickedChanged FINAL)
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY selectedChanged FINAL)
    Q_PROPERTY(bool hovered READ hovered WRITE setHovered NOTIFY hoveredChanged FINAL)
    Q_PROPERTY(bool reusing READ reusing WRITE setReusing NOTIFY reusingChanged FINAL)
    Q_PROPERTY(qreal swipeX READ swipeX WRITE setSwipeX NOTIFY swipeXChanged FINAL)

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
    void setName(const QString& name);
    QString avatarUrl() const { return m_avatarUrl; }
    void setAvatarUrl(const QString& url);
    QVariantList memberAvatars() const { return m_memberAvatars; }
    void setMemberAvatars(const QVariantList& members);
    int memberCount() const { return m_memberCount; }
    void setMemberCount(int count);
    bool isOnline() const { return m_online; }
    void setIsOnline(bool online);
    bool isGroup() const { return m_group; }
    void setIsGroup(bool group);
    bool isOfficial() const { return m_official; }
    void setIsOfficial(bool official);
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
    void setTitle(const QString& title) { assign(m_title, title, &ConversationRowItem::titleChanged); }
    QString subtitle() const { return m_subtitle; }
    void setSubtitle(const QString& subtitle) { assign(m_subtitle, subtitle, &ConversationRowItem::subtitleChanged); }
    QColor subtitleColor() const { return m_subtitleColor; }
    void setSubtitleColor(const QColor& color) { assign(m_subtitleColor, color, &ConversationRowItem::subtitleColorChanged); }
    bool isTyping() const { return m_typing; }
    void setIsTyping(bool typing) { assign(m_typing, typing, &ConversationRowItem::isTypingChanged); }
    QString timeText() const { return m_timeText; }
    void setTimeText(const QString& text) { assign(m_timeText, text, &ConversationRowItem::timeTextChanged); }
    bool shortWindow() const { return m_shortWindow; }
    void setShortWindow(bool shortWindow);
    bool selectionMode() const { return m_selectionMode; }
    void setSelectionMode(bool selectionMode);
    bool picked() const { return m_picked; }
    void setPicked(bool picked) { assign(m_picked, picked, &ConversationRowItem::pickedChanged); }
    bool selected() const { return m_selected; }
    void setSelected(bool selected);
    bool hovered() const { return m_hovered; }
    void setHovered(bool hovered);
    bool reusing() const { return m_reusing; }
    void setReusing(bool reusing);
    qreal swipeX() const { return m_swipeX; }
    void setSwipeX(qreal x);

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
    void titleChanged();
    void subtitleChanged();
    void subtitleColorChanged();
    void isTypingChanged();
    void timeTextChanged();
    void shortWindowChanged();
    void selectionModeChanged();
    void pickedChanged();
    void selectedChanged();
    void hoveredChanged();
    void reusingChanged();
    void swipeXChanged();

protected:
    void componentComplete() override;
    void timerEvent(QTimerEvent* event) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    enum Layer : quint8 { PinnedLayer, HoverLayer, SelectedLayer, LayerCount };

    template <typename T>
    bool assign(T& field, const T& value, void (ConversationRowItem::*changed)()) {
        if (field == value) return false;
        field = value;
        refreshContent();
        emit (this->*changed)();
        return true;
    }

    void refreshContent();
    void refreshAvatar();
    void placeAvatar();
    void retargetLayers();
    void settleLayers();
    bool layerWanted(Layer layer) const;
    QColor layerColor(Layer layer) const;
    QFont titleFont() const;
    QFont timeFont() const;
    QFont subtitleFont() const;
    QColor tagFill() const;
    void paintContent(QSGNode* root, qreal dpr) const;

    AvatarItem* m_avatar{nullptr};
    QString m_name;
    QString m_avatarUrl;
    QString m_tag;
    QString m_tagColor;
    QString m_labelStyle;
    QString m_title;
    QString m_subtitle;
    QString m_timeText;
    QVariantList m_memberAvatars;
    QColor m_subtitleColor;
    qreal m_swipeX{0.0};
    std::array<qreal, LayerCount> m_layerFrom{};
    std::array<qreal, LayerCount> m_layerOpacity{};
    QBasicTimer m_layerTimer;
    QBasicTimer m_badgeTimer;
    QElapsedTimer m_layerClock;
    QElapsedTimer m_badgeClock;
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
    bool m_contentDirty{true};
};

}
