#pragma once

#include "message_footer_item.h"
#include "text_block.h"

#include <QColor>
#include <QQuickItem>
#include <QRectF>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

class AvatarItem;

class MessageRowItem : public QQuickItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(MessageRowItem)
    Q_PROPERTY(bool drawn READ drawn WRITE setDrawn NOTIFY drawnChanged FINAL)
    Q_PROPERTY(bool authorRight READ authorRight WRITE setAuthorRight NOTIFY authorRightChanged FINAL)
    Q_PROPERTY(qreal maxBubble READ maxBubble WRITE setMaxBubble NOTIFY maxBubbleChanged FINAL)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)
    Q_PROPERTY(QString richText READ richText WRITE setRichText NOTIFY richTextChanged FINAL)
    Q_PROPERTY(bool hasRichMarkup READ hasRichMarkup WRITE setHasRichMarkup NOTIFY hasRichMarkupChanged FINAL)
    Q_PROPERTY(int jumboEmojiSize READ jumboEmojiSize WRITE setJumboEmojiSize NOTIFY jumboEmojiSizeChanged FINAL)
    Q_PROPERTY(bool isRecalled READ isRecalled WRITE setIsRecalled NOTIFY isRecalledChanged FINAL)
    Q_PROPERTY(QString recallText READ recallText WRITE setRecallText NOTIFY recallTextChanged FINAL)
    Q_PROPERTY(QString authorAvatar READ authorAvatar WRITE setAuthorAvatar NOTIFY authorAvatarChanged FINAL)
    Q_PROPERTY(QString authorName READ authorName WRITE setAuthorName NOTIFY authorNameChanged FINAL)
    Q_PROPERTY(QString senderId READ senderId WRITE setSenderId NOTIFY senderIdChanged FINAL)
    Q_PROPERTY(QString senderLabel READ senderLabel WRITE setSenderLabel NOTIFY senderLabelChanged FINAL)
    Q_PROPERTY(bool firstInGroup READ firstInGroup WRITE setFirstInGroup NOTIFY firstInGroupChanged FINAL)
    Q_PROPERTY(bool lastInGroup READ lastInGroup WRITE setLastInGroup NOTIFY lastInGroupChanged FINAL)
    Q_PROPERTY(bool showStatus READ showStatus WRITE setShowStatus NOTIFY showStatusChanged FINAL)
    Q_PROPERTY(bool isMine READ isMine WRITE setIsMine NOTIFY isMineChanged FINAL)
    Q_PROPERTY(QString dateText READ dateText WRITE setDateText NOTIFY dateTextChanged FINAL)
    Q_PROPERTY(bool quoteShown READ quoteShown WRITE setQuoteShown NOTIFY quoteShownChanged FINAL)
    Q_PROPERTY(bool quoteOpens READ quoteOpens WRITE setQuoteOpens NOTIFY quoteOpensChanged FINAL)
    Q_PROPERTY(QString quoteSender READ quoteSender WRITE setQuoteSender NOTIFY quoteSenderChanged FINAL)
    Q_PROPERTY(QString quoteDisplayText READ quoteDisplayText WRITE setQuoteDisplayText NOTIFY quoteDisplayTextChanged FINAL)
    Q_PROPERTY(QString reaction READ reaction WRITE setReaction NOTIFY reactionChanged FINAL)
    Q_PROPERTY(bool searchHit READ searchHit WRITE setSearchHit NOTIFY searchHitChanged FINAL)
    Q_PROPERTY(bool bodyHidden READ bodyHidden WRITE setBodyHidden NOTIFY bodyHiddenChanged FINAL)
    Q_PROPERTY(QString timeText READ timeText WRITE setTimeText NOTIFY timeTextChanged FINAL)
    Q_PROPERTY(QString statusText READ statusText WRITE setStatusText NOTIFY statusTextChanged FINAL)
    Q_PROPERTY(QColor statusColor READ statusColor WRITE setStatusColor NOTIFY statusColorChanged FINAL)
    Q_PROPERTY(bool seenSlot READ seenSlot WRITE setSeenSlot NOTIFY seenSlotChanged FINAL)
    Q_PROPERTY(int seenCount READ seenCount WRITE setSeenCount NOTIFY seenCountChanged FINAL)
    Q_PROPERTY(bool footerHosted READ footerHosted WRITE setFooterHosted NOTIFY footerHostedChanged FINAL)
    Q_PROPERTY(qreal shiftX READ shiftX WRITE setShiftX NOTIFY shiftXChanged FINAL)
    Q_PROPERTY(qreal shiftY READ shiftY WRITE setShiftY NOTIFY shiftYChanged FINAL)
    Q_PROPERTY(qreal contentOpacity READ contentOpacity WRITE setContentOpacity NOTIFY contentOpacityChanged FINAL)
    Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY contentHeightChanged FINAL)
    Q_PROPERTY(QRectF bubbleBox READ bubbleBox NOTIFY layoutChanged FINAL)
    Q_PROPERTY(QRectF textBox READ textBox NOTIFY layoutChanged FINAL)
    Q_PROPERTY(QRectF footerBox READ footerBox NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal actionsTop READ actionsTop NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal timeWidth READ timeWidth NOTIFY layoutChanged FINAL)
    Q_PROPERTY(bool longBody READ longBody NOTIFY textChanged FINAL)
    Q_PROPERTY(bool timeHovered READ timeHovered NOTIFY timeHoveredChanged FINAL)

public:
    enum class Zone : quint8 { None, Avatar, Sender, Quote, Body, Link, Time };

    struct Parts {
        QRectF datePill;
        QRectF avatar;
        QRectF sender;
        QRectF bubble;
        QRectF quote;
        QRectF quoteSender;
        QRectF quoteText;
        QRectF text;
        QRectF footer;
        qreal actionsTop{0.0};
        qreal height{0.0};
    };

    explicit MessageRowItem(QQuickItem* parent = nullptr);
    ~MessageRowItem() override = default;

    const Parts& layoutParts() const { return m_parts; }
    AvatarItem* avatar() const { return m_avatar; }
    Zone zoneAt(const QPointF& position) const;
    QString linkAt(const QPointF& position) const;
    Q_INVOKABLE bool isSelectableAt(qreal x, qreal y) const;

    bool drawn() const { return m_drawn; }
    void setDrawn(bool value) { assign(m_drawn, value, &MessageRowItem::drawnChanged); }
    bool authorRight() const { return m_authorRight; }
    void setAuthorRight(bool value) { assign(m_authorRight, value, &MessageRowItem::authorRightChanged); }
    qreal maxBubble() const { return m_maxBubble; }
    void setMaxBubble(qreal value) { assign(m_maxBubble, value, &MessageRowItem::maxBubbleChanged); }
    QString text() const { return m_text; }
    void setText(const QString& value) { assign(m_text, value, &MessageRowItem::textChanged); }
    QString richText() const { return m_richText; }
    void setRichText(const QString& value) { assign(m_richText, value, &MessageRowItem::richTextChanged); }
    bool hasRichMarkup() const { return m_hasRichMarkup; }
    void setHasRichMarkup(bool value) { assign(m_hasRichMarkup, value, &MessageRowItem::hasRichMarkupChanged); }
    int jumboEmojiSize() const { return m_jumboEmojiSize; }
    void setJumboEmojiSize(int value) { assign(m_jumboEmojiSize, value, &MessageRowItem::jumboEmojiSizeChanged); }
    bool isRecalled() const { return m_isRecalled; }
    void setIsRecalled(bool value) { assign(m_isRecalled, value, &MessageRowItem::isRecalledChanged); }
    QString recallText() const { return m_recallText; }
    void setRecallText(const QString& value) { assign(m_recallText, value, &MessageRowItem::recallTextChanged); }
    QString authorAvatar() const { return m_authorAvatar; }
    void setAuthorAvatar(const QString& value) { assign(m_authorAvatar, value, &MessageRowItem::authorAvatarChanged); }
    QString authorName() const { return m_authorName; }
    void setAuthorName(const QString& value) { assign(m_authorName, value, &MessageRowItem::authorNameChanged); }
    QString senderId() const { return m_senderId; }
    void setSenderId(const QString& value) { assign(m_senderId, value, &MessageRowItem::senderIdChanged); }
    QString senderLabel() const { return m_senderLabel; }
    void setSenderLabel(const QString& value) { assign(m_senderLabel, value, &MessageRowItem::senderLabelChanged); }
    bool firstInGroup() const { return m_firstInGroup; }
    void setFirstInGroup(bool value) { assign(m_firstInGroup, value, &MessageRowItem::firstInGroupChanged); }
    bool lastInGroup() const { return m_lastInGroup; }
    void setLastInGroup(bool value) { assign(m_lastInGroup, value, &MessageRowItem::lastInGroupChanged); }
    bool showStatus() const { return m_showStatus; }
    void setShowStatus(bool value) { assign(m_showStatus, value, &MessageRowItem::showStatusChanged); }
    bool isMine() const { return m_isMine; }
    void setIsMine(bool value) { assign(m_isMine, value, &MessageRowItem::isMineChanged); }
    QString dateText() const { return m_dateText; }
    void setDateText(const QString& value) { assign(m_dateText, value, &MessageRowItem::dateTextChanged); }
    bool quoteShown() const { return m_quoteShown; }
    void setQuoteShown(bool value) { assign(m_quoteShown, value, &MessageRowItem::quoteShownChanged); }
    bool quoteOpens() const { return m_quoteOpens; }
    void setQuoteOpens(bool value) { assign(m_quoteOpens, value, &MessageRowItem::quoteOpensChanged); }
    QString quoteSender() const { return m_quoteSender; }
    void setQuoteSender(const QString& value) { assign(m_quoteSender, value, &MessageRowItem::quoteSenderChanged); }
    QString quoteDisplayText() const { return m_quoteDisplayText; }
    void setQuoteDisplayText(const QString& value) { assign(m_quoteDisplayText, value, &MessageRowItem::quoteDisplayTextChanged); }
    QString reaction() const { return m_reaction; }
    void setReaction(const QString& value) { assign(m_reaction, value, &MessageRowItem::reactionChanged); }
    bool searchHit() const { return m_searchHit; }
    void setSearchHit(bool value) { assign(m_searchHit, value, &MessageRowItem::searchHitChanged); }
    bool bodyHidden() const { return m_bodyHidden; }
    void setBodyHidden(bool value) { assign(m_bodyHidden, value, &MessageRowItem::bodyHiddenChanged); }
    QString timeText() const { return m_footer.timeText; }
    void setTimeText(const QString& value) { assign(m_footer.timeText, value, &MessageRowItem::timeTextChanged); }
    QString statusText() const { return m_footer.statusText; }
    void setStatusText(const QString& value) { assign(m_footer.statusText, value, &MessageRowItem::statusTextChanged); }
    QColor statusColor() const { return m_footer.statusColor; }
    void setStatusColor(const QColor& value) { assign(m_footer.statusColor, value, &MessageRowItem::statusColorChanged); }
    bool seenSlot() const { return m_footer.seenSlot; }
    void setSeenSlot(bool value) { assign(m_footer.seenSlot, value, &MessageRowItem::seenSlotChanged); }
    int seenCount() const { return m_footer.seenCount; }
    void setSeenCount(int value) { assign(m_footer.seenCount, value, &MessageRowItem::seenCountChanged); }
    bool footerHosted() const { return m_footerHosted; }
    void setFooterHosted(bool value) { assign(m_footerHosted, value, &MessageRowItem::footerHostedChanged); }
    qreal shiftX() const { return m_shiftX; }
    void setShiftX(qreal value) { move(m_shiftX, value, &MessageRowItem::shiftXChanged); }
    qreal shiftY() const { return m_shiftY; }
    void setShiftY(qreal value) { move(m_shiftY, value, &MessageRowItem::shiftYChanged); }
    qreal contentOpacity() const { return m_contentOpacity; }
    void setContentOpacity(qreal value) { move(m_contentOpacity, value, &MessageRowItem::contentOpacityChanged); }

    qreal contentHeight() const { return m_parts.height; }
    QRectF bubbleBox() const { return m_parts.bubble; }
    QRectF textBox() const { return m_parts.text; }
    QRectF footerBox() const { return m_parts.footer; }
    qreal actionsTop() const { return m_parts.actionsTop; }
    qreal timeWidth() const { return m_footerMetrics.timeWidth; }
    bool longBody() const;
    bool timeHovered() const { return m_zone == Zone::Time; }

signals:
    void drawnChanged();
    void authorRightChanged();
    void maxBubbleChanged();
    void textChanged();
    void richTextChanged();
    void hasRichMarkupChanged();
    void jumboEmojiSizeChanged();
    void isRecalledChanged();
    void recallTextChanged();
    void authorAvatarChanged();
    void authorNameChanged();
    void senderIdChanged();
    void senderLabelChanged();
    void firstInGroupChanged();
    void lastInGroupChanged();
    void showStatusChanged();
    void isMineChanged();
    void dateTextChanged();
    void quoteShownChanged();
    void quoteOpensChanged();
    void quoteSenderChanged();
    void quoteDisplayTextChanged();
    void reactionChanged();
    void searchHitChanged();
    void bodyHiddenChanged();
    void timeTextChanged();
    void statusTextChanged();
    void statusColorChanged();
    void seenSlotChanged();
    void seenCountChanged();
    void footerHostedChanged();
    void shiftXChanged();
    void shiftYChanged();
    void contentOpacityChanged();
    void contentHeightChanged();
    void layoutChanged();
    void timeHoveredChanged();
    void authorClicked();
    void quoteClicked();
    void linkClicked(const QString& link);
    void menuClicked(qreal x, qreal y);

protected:
    void componentComplete() override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    template <typename T>
    void assign(T& field, const T& value, void (MessageRowItem::*changed)()) {
        if (field == value) return;
        field = value;
        refresh();
        emit (this->*changed)();
    }
    void move(qreal& field, qreal value, void (MessageRowItem::*changed)());

    void refresh();
    void repaint();
    void prepareText();
    Parts arrange();
    void placeAvatar();
    void trackHover(const QPointF& position);
    void setZone(Zone zone);
    void paintContent(QSGNode* parent, qreal dpr) const;
    void paintDate(QSGNode* parent, qreal dpr) const;

    AvatarItem* m_avatar{nullptr};
    TextBlock m_body;
    TextBlock m_quote;
    Parts m_parts;
    MessageFooterItem::Content m_footer;
    MessageFooterItem::Metrics m_footerMetrics;
    qreal m_maxBubble{0.0};
    QString m_text;
    QString m_richText;
    QString m_recallText;
    QString m_authorAvatar;
    QString m_authorName;
    QString m_senderId;
    QString m_senderLabel;
    QString m_dateText;
    QString m_quoteSender;
    QString m_quoteDisplayText;
    QString m_reaction;
    int m_jumboEmojiSize{0};
    bool m_drawn{false};
    bool m_authorRight{false};
    bool m_hasRichMarkup{false};
    bool m_isRecalled{false};
    bool m_firstInGroup{false};
    bool m_lastInGroup{false};
    bool m_showStatus{false};
    bool m_isMine{false};
    bool m_quoteShown{false};
    bool m_quoteOpens{false};
    bool m_searchHit{false};
    bool m_bodyHidden{false};
    QString m_pressedLink;
    qreal m_shiftX{0.0};
    qreal m_shiftY{0.0};
    qreal m_contentOpacity{1.0};
    Zone m_zone{Zone::None};
    Zone m_pressedZone{Zone::None};
    bool m_menuPressed{false};
    bool m_footerHosted{false};
    bool m_wasDrawn{false};
    bool m_contentDirty{true};
};

}
