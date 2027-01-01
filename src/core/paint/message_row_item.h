#pragma once

#include "message_footer_item.h"
#include "message_row_scope.h"
#include "text_block.h"
#include "base/message_row_data.h"

#include <QColor>
#include <QPointer>
#include <QRectF>
#include <QString>

#include <array>

namespace Zalos::Core::Paint {

class AvatarItem;

class MessageRowItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(MessageRowItem)
    Q_PROPERTY(Zalos::Core::Models::MessageRowData rowData READ rowData WRITE setRowData NOTIFY rowChanged FINAL)
    Q_PROPERTY(Zalos::Core::Paint::MessageRowScope* scope READ scope WRITE setScope NOTIFY scopeChanged FINAL)
    Q_PROPERTY(QString msgId READ msgId NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString senderId READ senderId NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString senderName READ senderName NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString senderAvatar READ senderAvatar NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString text READ text NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString richText READ richText NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString linkifiedText READ linkifiedText NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString linkifiedDesc READ linkifiedDesc NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString messageType READ messageType NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString time READ time NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString href READ href NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString mediaUrl READ mediaUrl NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString reaction READ reaction NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString quoteMsgId READ quoteMsgId NOTIFY rowChanged FINAL)
    Q_PROPERTY(double ts READ ts NOTIFY rowChanged FINAL)
    Q_PROPERTY(double fileSize READ fileSize NOTIFY rowChanged FINAL)
    Q_PROPERTY(int rowKind READ rowKind NOTIFY rowChanged FINAL)
    Q_PROPERTY(int cardKind READ cardKind NOTIFY rowChanged FINAL)
    Q_PROPERTY(int jumboEmojiSize READ jumboEmojiSize NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool isMine READ isMine NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool isRecalled READ isRecalled NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool hasRichMarkup READ hasRichMarkup NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool dateSeparator READ dateSeparator NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool firstInGroup READ firstInGroup NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool lastInGroup READ lastInGroup NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool runHead READ runHead NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool unreadMarker READ unreadMarker NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool pollCard READ pollCard NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool canReply READ canReply NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool canForward READ canForward NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool mediaTooLarge READ mediaTooLarge NOTIFY rowChanged FINAL)
    Q_PROPERTY(QVariant extra READ extra NOTIFY payloadChanged FINAL)
    Q_PROPERTY(QVariant pollData READ pollData NOTIFY payloadChanged FINAL)
    Q_PROPERTY(QVariant mediaRun READ mediaRun NOTIFY payloadChanged FINAL)
    Q_PROPERTY(QStringList seenUids READ seenUids NOTIFY payloadChanged FINAL)
    Q_PROPERTY(QStringList seenAvatars READ seenAvatars NOTIFY payloadChanged FINAL)
    Q_PROPERTY(bool drawn READ drawn NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool framed READ framed NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool isPhoto READ isPhoto NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool isSticker READ isSticker NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool isSystem READ isSystem NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool isCall READ isCall NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool hasCard READ hasCard NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool bubbleHidden READ bubbleHidden NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool bankNoted READ bankNoted NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool textShown READ textShown NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool actionsAllowed READ actionsAllowed NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool authorRight READ authorRight NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool flashing READ flashing NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool uploading READ uploading NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool resendShown READ resendShown NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool cancelShown READ cancelShown NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool footerHosted READ footerHosted NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString statusLabel READ statusLabel NOTIFY statusTextChanged FINAL)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged FINAL)
    Q_PROPERTY(QColor statusColor READ statusColor NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString timeText READ timeText NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool seenSlot READ seenSlot NOTIFY rowChanged FINAL)
    Q_PROPERTY(int seenCount READ seenCount NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString senderLabel READ senderLabel NOTIFY rowChanged FINAL)
    Q_PROPERTY(QString dateText READ dateText NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool awaitsUpload READ awaitsUpload NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool cardShown READ cardShown NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool longBody READ longBody NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool translatable READ translatable NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool noted READ noted NOTIFY hostingChanged FINAL)
    Q_PROPERTY(bool headed READ headed NOTIFY rowChanged FINAL)
    Q_PROPERTY(bool hostsRareParts READ hostsRareParts NOTIFY hostingChanged FINAL)
    Q_PROPERTY(bool hostsParts READ hostsParts NOTIFY hostingChanged FINAL)
    Q_PROPERTY(bool plainHosted READ plainHosted NOTIFY hostingChanged FINAL)
    Q_PROPERTY(QString translationState READ translationState WRITE setTranslationState NOTIFY hostingChanged FINAL)
    Q_PROPERTY(QString transcriptState READ transcriptState WRITE setTranscriptState NOTIFY hostingChanged FINAL)
    Q_PROPERTY(qreal uploadProgress READ uploadProgress WRITE setUploadProgress NOTIFY statusTextChanged FINAL)
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY selectedChanged FINAL)
    Q_PROPERTY(bool selectingText READ selectingText WRITE setSelectingText NOTIFY selectingTextChanged FINAL)
    Q_PROPERTY(bool selectionMode READ selectionMode NOTIFY rowChanged FINAL)
    Q_PROPERTY(QQuickItem* selectedBody READ selectedBody WRITE setSelectedBody NOTIFY selectedBodyChanged FINAL)
    Q_PROPERTY(bool quickReactBarOpen READ quickReactBarOpen WRITE setQuickReactBarOpen NOTIFY actionsChanged FINAL)
    Q_PROPERTY(bool quickReactShown READ quickReactShown NOTIFY actionsChanged FINAL)
    Q_PROPERTY(bool actionBarShown READ actionBarShown NOTIFY actionsChanged FINAL)
    Q_PROPERTY(bool touchActionsShown READ touchActionsShown NOTIFY actionsChanged FINAL)
    Q_PROPERTY(bool inViewport READ inViewport NOTIFY inViewportChanged FINAL)
    Q_PROPERTY(bool bodyHidden READ bodyHidden WRITE setBodyHidden NOTIFY bodyHiddenChanged FINAL)
    Q_PROPERTY(qreal swipeOffset READ swipeOffset WRITE setSwipeOffset NOTIFY swipeOffsetChanged FINAL)
    Q_PROPERTY(bool swipeReturning READ swipeReturning WRITE setSwipeReturning NOTIFY swipeReturningChanged FINAL)
    Q_PROPERTY(qreal sendRise READ sendRise NOTIFY motionChanged FINAL)
    Q_PROPERTY(qreal sendOpacity READ sendOpacity NOTIFY motionChanged FINAL)
    Q_PROPERTY(qreal maxBubble READ maxBubble NOTIFY maxBubbleChanged FINAL)
    Q_PROPERTY(qreal innerMax READ innerMax NOTIFY maxBubbleChanged FINAL)
    Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY contentHeightChanged FINAL)
    Q_PROPERTY(QRectF bubbleBox READ bubbleBox NOTIFY layoutChanged FINAL)
    Q_PROPERTY(QRectF textBox READ textBox NOTIFY layoutChanged FINAL)
    Q_PROPERTY(QRectF footerBox READ footerBox NOTIFY layoutChanged FINAL)
    Q_PROPERTY(QRectF contentBox READ contentBox NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal actionsTop READ actionsTop NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal timeWidth READ timeWidth NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal partOpacity READ partOpacity NOTIFY partOpacityChanged FINAL)
    Q_PROPERTY(bool timeHovered READ timeHovered NOTIFY timeHoveredChanged FINAL)
    Q_PROPERTY(bool hovered READ hovered NOTIFY hoveredChanged FINAL)
    Q_PROPERTY(QQuickItem* unreadPart READ unreadPart WRITE setUnreadPart NOTIFY partsChanged FINAL)
    Q_PROPERTY(QQuickItem* headPart READ headPart WRITE setHeadPart NOTIFY partsChanged FINAL)
    Q_PROPERTY(QQuickItem* mediaPart READ mediaPart WRITE setMediaPart NOTIFY partsChanged FINAL)
    Q_PROPERTY(QQuickItem* bodyPart READ bodyPart WRITE setBodyPart NOTIFY partsChanged FINAL)
    Q_PROPERTY(QQuickItem* notePart READ notePart WRITE setNotePart NOTIFY partsChanged FINAL)
    Q_PROPERTY(QQuickItem* plainPart READ plainPart WRITE setPlainPart NOTIFY partsChanged FINAL)

public:
    enum class Zone : quint8 { None, Avatar, Sender, Quote, Body, Link, Time, Reminder };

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
        QRectF unread;
        QRectF head;
        QRectF media;
        QRectF body;
        QRectF note;
        QRectF plain;
        QRectF noticeTime;
        QRectF content;
        qreal actionsTop{0.0};
        qreal height{0.0};
    };

    struct Look {
        QString recallText;
        QString authorAvatar;
        QString authorName;
        QString senderLabel;
        QString dateText;
        QString statusLabel;
        QString reminderId;
        MessageFooterItem::Content footer;
        bool authorRight{false};
        bool searchHit{false};
        bool flashing{false};
        bool selectionMode{false};
        bool resendShown{false};
        bool cancelShown{false};
        bool footerHosted{false};
        bool waveOffered{false};

        friend bool operator==(const Look&, const Look&) = default;
    };

    explicit MessageRowItem(QQuickItem* parent = nullptr);
    ~MessageRowItem() override = default;

    const Parts& layoutParts() const { return m_parts; }
    AvatarItem* avatar() const { return m_avatar; }
    Zone zoneAt(const QPointF& position) const;
    QString linkAt(const QPointF& position) const;
    Q_INVOKABLE bool isSelectableAt(qreal x, qreal y) const;

    const Models::MessageRowData& rowData() const { return m_data; }
    void setRowData(const Models::MessageRowData& data);
    MessageRowScope* scope() const { return m_scope.data(); }
    void setScope(MessageRowScope* scope);

    QString msgId() const { return m_data.id; }
    QString senderId() const { return m_data.senderId; }
    QString senderName() const { return m_data.senderName; }
    QString senderAvatar() const { return m_data.senderAvatar; }
    QString text() const { return m_data.text; }
    QString richText() const { return m_data.richText; }
    QString linkifiedText() const { return m_data.linkifiedText; }
    QString linkifiedDesc() const { return m_data.linkifiedDesc; }
    QString messageType() const { return m_data.messageType; }
    QString time() const { return m_data.time; }
    QString href() const { return m_data.href; }
    QString mediaUrl() const { return m_data.mediaUrl; }
    QString reaction() const { return m_data.reaction; }
    QString quoteMsgId() const { return m_data.quoteMsgId; }
    double ts() const { return m_data.ts; }
    double fileSize() const { return m_data.fileSize; }
    int rowKind() const { return m_data.rowKind; }
    int cardKind() const { return m_data.cardKind; }
    int jumboEmojiSize() const { return m_data.jumboEmojiSize; }
    bool isMine() const { return m_data.isMine; }
    bool isRecalled() const { return m_data.isRecalled; }
    bool hasRichMarkup() const { return m_data.hasRichMarkup; }
    bool dateSeparator() const { return m_data.dateSeparator; }
    bool firstInGroup() const { return m_data.firstInGroup; }
    bool lastInGroup() const { return m_data.lastInGroup; }
    bool runHead() const { return m_data.runHead; }
    bool unreadMarker() const { return m_data.unreadMarker; }
    bool pollCard() const { return m_data.pollCard; }
    bool canReply() const { return m_data.canReply; }
    bool canForward() const { return m_data.canForward; }
    bool mediaTooLarge() const { return m_data.mediaTooLarge; }
    QVariant extra() const { return m_data.extra; }
    QVariant pollData() const { return m_data.pollData; }
    QVariant mediaRun() const { return m_data.mediaRun; }
    QStringList seenUids() const { return m_data.seenUids; }
    QStringList seenAvatars() const { return m_data.seenAvatars; }
    bool drawn() const { return !m_data.inMediaRun; }
    bool framed() const { return m_data.rowKind == Models::MessageKinds::RowBubble; }
    bool isPhoto() const { return m_data.has(Models::MessageKinds::FlagPhoto); }
    bool isSticker() const { return m_data.has(Models::MessageKinds::FlagSticker); }
    bool isSystem() const { return m_data.rowKind == Models::MessageKinds::RowSystem; }
    bool isCall() const { return m_data.cardKind == Models::MessageKinds::CardCall; }
    bool hasCard() const { return m_data.has(Models::MessageKinds::FlagHasCard); }
    bool bubbleHidden() const { return m_data.has(Models::MessageKinds::FlagBubbleless); }
    bool bankNoted() const { return m_data.has(Models::MessageKinds::FlagBankNote); }
    bool textShown() const { return framed() && ((!hasCard() && !m_data.text.isEmpty()) || m_data.isRecalled); }
    bool actionsAllowed() const { return m_data.hasMenu && !isSystem() && (!m_data.isLocal || isCall()); }
    bool authorRight() const { return m_look.authorRight; }
    bool flashing() const { return m_look.flashing; }
    bool uploading() const { return m_uploadProgress >= 0.0; }
    bool resendShown() const { return m_look.resendShown; }
    bool cancelShown() const { return m_look.cancelShown; }
    bool footerHosted() const { return m_look.footerHosted; }
    QString statusLabel() const { return m_look.statusLabel; }
    QString statusText() const { return m_look.footer.statusText; }
    QColor statusColor() const { return m_look.footer.statusColor; }
    QColor quoteAccentColor() const;
    QString timeText() const { return m_look.footer.timeText; }
    bool seenSlot() const { return m_look.footer.seenSlot; }
    int seenCount() const { return m_look.footer.seenCount; }
    QString recallText() const { return m_look.recallText; }
    QString senderLabel() const { return m_look.senderLabel; }
    QString dateText() const { return m_look.dateText; }
    bool awaitsUpload() const;
    bool hasMedia() const;
    bool cardShown() const;
    bool longBody() const;
    bool translatable() const;
    bool noted() const;
    bool headed() const;
    bool hostsRareParts() const;
    bool hostsParts() const;
    bool plainHosted() const;
    bool quoteShown() const { return !m_data.quoteMsgId.isEmpty() || !m_data.quoteText.isEmpty(); }

    QString translationState() const { return m_translationState; }
    void setTranslationState(const QString& state);
    QString transcriptState() const { return m_transcriptState; }
    void setTranscriptState(const QString& state);
    qreal uploadProgress() const { return m_uploadProgress; }
    void setUploadProgress(qreal progress);
    bool selected() const { return m_selected; }
    void setSelected(bool selected);
    bool selectingText() const { return m_selectingText; }
    void setSelectingText(bool selecting);
    bool quickReactBarOpen() const { return m_quickReactBarOpen; }
    void setQuickReactBarOpen(bool open);
    bool quickReactShown() const { return m_actions.quickReact; }
    bool actionBarShown() const { return m_actions.bar; }
    bool touchActionsShown() const { return m_actions.touch; }
    bool inViewport() const { return m_inViewport; }
    bool bodyHidden() const { return m_bodyHidden; }
    void setBodyHidden(bool hidden);
    qreal swipeOffset() const { return m_shiftX; }
    void setSwipeOffset(qreal offset);
    bool swipeReturning() const { return m_swipeReturning; }
    void setSwipeReturning(bool returning);
    qreal sendRise() const { return m_shiftY; }
    qreal sendOpacity() const { return m_contentOpacity; }
    QQuickItem* selectedBody() const { return m_selectedBody.data(); }
    void setSelectedBody(QQuickItem* body);
    bool selectionMode() const { return m_scope && m_scope->selectionMode; }
    Q_INVOKABLE QVariant menuInfo() const;

    QQuickItem* unreadPart() const { return m_hosted[UnreadPart].data(); }
    void setUnreadPart(QQuickItem* item) { host(UnreadPart, item); }
    QQuickItem* headPart() const { return m_hosted[HeadPart].data(); }
    void setHeadPart(QQuickItem* item) { host(HeadPart, item); }
    QQuickItem* mediaPart() const { return m_hosted[MediaPart].data(); }
    void setMediaPart(QQuickItem* item) { host(MediaPart, item); }
    QQuickItem* bodyPart() const { return m_hosted[BodyPart].data(); }
    void setBodyPart(QQuickItem* item) { host(BodyPart, item); }
    QQuickItem* notePart() const { return m_hosted[NotePart].data(); }
    void setNotePart(QQuickItem* item) { host(NotePart, item); }
    QQuickItem* plainPart() const { return m_hosted[PlainPart].data(); }
    void setPlainPart(QQuickItem* item) { host(PlainPart, item); }

    qreal contentHeight() const { return m_parts.height; }
    QRectF contentBox() const { return m_parts.content; }
    qreal partOpacity() const { return m_contentOpacity * m_dim.value(); }
    QRectF bubbleBox() const { return m_parts.bubble; }
    QRectF textBox() const { return m_parts.text; }
    QRectF footerBox() const { return m_parts.footer; }
    qreal actionsTop() const { return m_parts.actionsTop; }
    qreal timeWidth() const { return m_footerMetrics.timeWidth; }
    qreal maxBubble() const;
    qreal innerMax() const;
    bool timeHovered() const { return m_zone == Zone::Time; }
    bool hovered() const { return m_hovered; }

signals:
    void rowChanged();
    void statusTextChanged();
    void hostingChanged();
    void payloadChanged();
    void scopeChanged();
    void selectedChanged();
    void selectingTextChanged();
    void selectedBodyChanged();
    void actionsChanged();
    void inViewportChanged();
    void bodyHiddenChanged();
    void swipeOffsetChanged();
    void swipeReturningChanged();
    void motionChanged();
    void maxBubbleChanged();
    void contentHeightChanged();
    void layoutChanged();
    void partOpacityChanged();
    void partsChanged();
    void timeHoveredChanged();
    void hoveredChanged();
    void reactionSeen();
    void authorClicked();
    void quoteClicked();
    void linkClicked(const QString& link);
    void reminderClicked(const QString& eventId);
    void menuClicked(qreal x, qreal y);
    void textClicked();
    void textDoubleClicked(qreal x, qreal y);
    void textDragged(qreal fromX, qreal fromY, qreal toX, qreal toY);
    void selectionToggled(const QString& msgId);

protected:
    bool ready() const override { return isComponentComplete() && (drawn() || m_wasDrawn); }
    void componentComplete() override;
    void markThemeDirty() override;
    Access access() const override;
    void measure() override;
    void repaint() override;
    bool animating() const override { return m_dim.running() || m_rise.running() || m_appear.running() || (m_swipeReturning && m_swipe.running()); }
    void frame() override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    struct Actions {
        bool quickReact{false};
        bool bar{false};
        bool touch{false};

        friend bool operator==(const Actions&, const Actions&) = default;
    };

    Look look() const;
    QString statusLabelNow() const;
    bool relabelUpload();
    void sync();
    void syncContext();
    void syncActivity();
    void syncHeight();
    bool selectable() const { return m_data.hasMenu && (!m_data.isLocal || isCall()); }
    bool bareBody() const { return cardKind() == Models::MessageKinds::CardContact && !isRecalled(); }
    QString bodyText() const { return isRecalled() ? recallText() : text(); }
    void syncActions();
    void syncDim();
    void syncViewport();
    void syncSeen();
    void applyMotion();
    void enter();
    void shift();

    enum HostedPart : quint8 { UnreadPart, HeadPart, MediaPart, BodyPart, NotePart, PlainPart, HostedCount };

    void host(HostedPart part, QQuickItem* item);
    void hostedChanged();
    QQuickItem* loaded(HostedPart part) const;
    QSizeF hostedSize(HostedPart part) const;
    void settle();
    void widenHosted();
    void placeHosted();
    bool drawsText() const { return textShown() && !longBody(); }
    qreal avatarLeft() const;
    void prepareText();
    Parts arrange();
    void arrangeBubble(Parts& parts, qreal top);
    void arrangeNotice(Parts& parts, qreal top);
    void placeAvatar();
    void setHovered(bool hovered);
    void trackHover(const QPointF& position);
    void endTextPress();
    void setZone(Zone zone);
    void paintContent(QSGNode* parent, qreal dpr) const;
    void paintDate(QSGNode* parent, qreal dpr) const;
    void paintNotice(QSGNode* parent) const;
    void paintNoticeTime(QSGNode* parent) const;
    void paintReplyHint(QSGNode* parent, qreal dpr) const;
    void paintSelectionOverlay(QSGNode* parent, qreal dpr) const;

    AvatarItem* m_avatar{nullptr};
    TextBlock m_body;
    TextBlock m_quote;
    Parts m_parts;
    MessageFooterItem::Metrics m_footerMetrics;
    Models::MessageRowData m_data;
    Look m_look;
    Actions m_actions;
    QPointer<MessageRowScope> m_scope;
    QString m_translationState;
    QString m_transcriptState;
    qreal m_uploadProgress{-1.0};
    std::array<QPointer<QQuickItem>, HostedCount> m_hosted;
    Tween m_dim{Tween::Curve::Linear, 1.0};
    Tween m_rise{Tween::Curve::OutCubic};
    Tween m_appear{Tween::Curve::OutQuad, 1.0};
    Tween m_swipe{Tween::Curve::OutCubic};
    bool m_swipeReturning{false};
    bool m_selectingText{false};
    bool m_quickReactBarOpen{false};
    bool m_inViewport{true};
    bool m_reactionShown{false};
    QPointer<QQuickItem> m_selectedBody;
    bool m_dimmed{false};
    bool m_settling{false};
    bool m_settleAgain{false};
    bool m_bodyHidden{false};
    QString m_pressedLink;
    qreal m_shiftX{0.0};
    qreal m_shiftY{0.0};
    qreal m_contentOpacity{1.0};
    Zone m_zone{Zone::None};
    Zone m_pressedZone{Zone::None};
    QPointF m_textPressPoint;
    bool m_menuPressed{false};
    bool m_textPressed{false};
    bool m_textDragging{false};
    bool m_textPressedTwice{false};
    bool m_wasDrawn{false};
    bool m_hovered{false};
    bool m_contentDirty{true};
    bool m_textDirty{true};
    bool m_layoutDirty{true};
    bool m_selected{false};
    bool m_selectionPressed{false};
};

}
