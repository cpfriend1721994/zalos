#include "message_row_item.h"

#include "avatar_item.h"
#include "scene_paint.h"
#include "platform/language.h"
#include "platform/text_utils.h"
#include "platform/theme_manager.h"

#include <QHoverEvent>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QSGNode>
#include <QtMath>

#include <memory>
#include <utility>

namespace Zalos::Core::Paint {

using Platform::L;
using Platform::ThemeManager;
using Kinds = Models::MessageKinds;

namespace {

constexpr int kAvatarSize = 32;
constexpr int kColumnSpacing = 8;
constexpr int kPartSpacing = 4;
constexpr int kDateTopMargin = 6;
constexpr int kDatePadding = 20;
constexpr int kMineMargin = 24;
constexpr int kQuoteMinWidth = 160;
constexpr int kQuoteLines = 2;
constexpr int kLongBody = 8000;
constexpr qreal kTextDragDistance = 4.0;
constexpr int kUnreadTopMargin = 4;
constexpr int kNoticeMargin = 40;
constexpr int kReactionHeight = 12;
constexpr int kDimMs = 150;
constexpr qreal kDimmed = 0.08;
constexpr int kSettleRounds = 4;
constexpr int kRowGap = 14;
constexpr int kReplyIcon = 18;
constexpr int kSwipeReply = 64;
constexpr int kSwipeBackMs = 160;
constexpr int kRise = 12;
constexpr int kRiseMs = 220;
constexpr int kAppearMs = 200;
constexpr qreal kViewportSlack = 120.0;

struct RowNode : QSGTransformNode {
    QSGTransformNode* shift{nullptr};
    QSGOpacityNode* fade{nullptr};
    QSGOpacityNode* reply{nullptr};
    QSGOpacityNode* noticeTime{nullptr};
    QSGOpacityNode* underline{nullptr};
};

QFont smallFont(QFont::Weight weight = QFont::Normal) {
    return ScenePaint::textFont(TextRole::Caption, weight);
}

void setMarkup(TextBlock& block, const QString& html, const QFont& font, const QString& linkDecoration) {
    const auto* theme = ThemeManager::s_instance;
    const QColor color = theme ? theme->uiLinkColor() : QColor(QStringLiteral("#0068ff"));
    block.setRich(QStringLiteral("<style>a{color:%1;text-decoration:%2}</style>").arg(color.name(), linkDecoration) + html, font, color);
}

template <typename Paint>
void reveal(QSGNode* root, QSGOpacityNode*& layer, bool shown, const Paint& paint) {
    if (!layer) {
        if (!shown) return;
        layer = new QSGOpacityNode;
        paint(layer);
        root->appendChildNode(layer);
    }
    layer->setOpacity(shown ? 1.0 : 0.0);
}

QMatrix4x4 offset(qreal x, qreal y) {
    QMatrix4x4 matrix;
    matrix.translate(float(x), float(y));
    return matrix;
}

}

MessageRowItem::MessageRowItem(QQuickItem* parent) : DrawnItem(parent) {
    if (auto* theme = ThemeManager::s_instance) {
        connect(theme, &ThemeManager::uiScaleChanged, this, &MessageRowItem::maxBubbleChanged);
    }
    followLanguage();
}

qreal MessageRowItem::maxBubble() const {
    const qreal w = width();
    const qreal cap = ScenePaint::dp(560);
    const qreal minSpan = qMax<qreal>(ScenePaint::dp(120), w - ScenePaint::dp(72));
    const qreal share = qMax<qreal>(w * 0.7, qMin<qreal>(w - ScenePaint::dp(112), ScenePaint::dp(420)));
    return qMin(cap, qMin(minSpan, share));
}

void MessageRowItem::setRowData(const Models::MessageRowData& data) {
    if (m_data == data) return;
    const bool payload = m_data.extra != data.extra || m_data.pollData != data.pollData || m_data.mediaRun != data.mediaRun
                         || m_data.seenUids != data.seenUids || m_data.seenAvatars != data.seenAvatars;
    m_data = data;
    m_textDirty = true;
    sync();
    if (payload) emit payloadChanged();
}

void MessageRowItem::setScope(MessageRowScope* scope) {
    if (m_scope == scope) return;
    if (m_scope) disconnect(m_scope, nullptr, this, nullptr);
    m_scope = scope;
    if (scope) {
        connect(scope, &MessageRowScope::contextChanged, this, &MessageRowItem::syncContext);
        connect(scope, &MessageRowScope::viewportChanged, this, &MessageRowItem::syncViewport);
        connect(scope, &MessageRowScope::activityChanged, this, &MessageRowItem::syncActivity);
    }
    emit scopeChanged();
    sync();
}

qreal MessageRowItem::innerMax() const {
    return maxBubble() - ScenePaint::dp(24);
}

bool MessageRowItem::hasMedia() const {
    if (runHead() || isSticker()) return true;
    return isPhoto() && (!mediaUrl().isEmpty() || (messageType() == QLatin1String("video") && !href().isEmpty()));
}

bool MessageRowItem::cardShown() const {
    return cardKind() != Kinds::CardNone && (!isRecalled() || cardKind() == Kinds::CardFile || isCall());
}

bool MessageRowItem::longBody() const {
    return !isRecalled() && m_data.text.size() > kLongBody;
}

bool MessageRowItem::translatable() const {
    static const QStringList kinds{QStringLiteral("text"), QStringLiteral("image"), QStringLiteral("video"), QStringLiteral("link")};
    return !isRecalled() && kinds.contains(messageType()) && !m_data.text.trimmed().isEmpty();
}

bool MessageRowItem::awaitsUpload() const {
    return isMine() && !runHead() && m_data.status == QLatin1String("sending")
           && (messageType() == QLatin1String("file") || messageType() == QLatin1String("image"));
}

bool MessageRowItem::headed() const {
    return framed() && m_data.has(Kinds::FlagUrgency | Kinds::FlagSharedHeader);
}

bool MessageRowItem::noted() const {
    return framed() && (textShown() || hasCard()) && (bankNoted() || !m_translationState.isEmpty() || !m_transcriptState.isEmpty());
}

bool MessageRowItem::hostsRareParts() const {
    return unreadMarker() || headed() || noted();
}

bool MessageRowItem::hostsParts() const {
    return drawn() && (plainHosted() || hasMedia() || cardShown() || hostsRareParts() || (longBody() && textShown()));
}

bool MessageRowItem::plainHosted() const {
    if (isSystem()) return m_look.waveOffered;
    return rowKind() == Kinds::RowEcard || (rowKind() == Kinds::RowPoll && !isRecalled());
}

QString MessageRowItem::statusLabelNow() const {
    if (uploading()) return L("Đang gửi %1%", "Sending %1%").arg(qRound(m_uploadProgress * 100.0));
    if (m_data.status == QLatin1String("sending")) return L("Đang gửi", "Sending");
    if (m_data.status == QLatin1String("seen")) return L("Đã xem", "Seen");
    if (m_data.status == QLatin1String("failed")) return L("Gửi lỗi", "Failed");
    return L("Đã gửi", "Sent");
}

MessageRowItem::Look MessageRowItem::look() const {
    Look next;
    const auto* theme = ThemeManager::s_instance;
    const bool group = m_scope && m_scope->group;
    const bool mine = isMine();
    const bool groupSeen = group && !m_data.seenUids.isEmpty();
    next.authorRight = mine && (!m_scope || m_scope->ownRight);
    next.selectionMode = selectionMode();
    next.recallText = m_data.has(Kinds::FlagRecallDelete) ? L("Tin nhắn đã bị xóa", "Message deleted")
                      : m_data.has(Kinds::FlagRecallUndo) ? L("Tin nhắn đã thu hồi", "Message recalled")
                                                          : m_data.displayText;
    if (m_scope) {
        next.authorAvatar = mine ? m_scope->ownAvatar : !senderAvatar().isEmpty() || group ? senderAvatar() : m_scope->peerAvatar;
        next.authorName = mine ? m_scope->ownName : !senderName().isEmpty() || group ? senderName() : m_scope->peerName;
        next.searchHit = !msgId().isEmpty() && msgId() == m_scope->searchFocusId;
        next.flashing = !msgId().isEmpty() && msgId() == m_scope->flashMsgId;
    }
    if (!mine && group && firstInGroup()) {
        next.senderLabel = senderName();
        if (next.senderLabel.isEmpty() && !senderId().isEmpty() && senderId() != QLatin1String("system"))
            next.senderLabel = L("Người dùng Zalo", "Zalo user");
    }
    if (const auto* words = Platform::TextUtils::s_instance; words && dateSeparator())
        next.dateText = words->dateLabel(ts(), Platform::Language::instance().english());
    if (isSystem()) {
        const QVariantMap extra = m_data.extra.toMap();
        const qsizetype waves = extra.value(QStringLiteral("waveIds")).toList().size();
        next.reminderId = extra.value(QStringLiteral("reminderEventId")).toString();
        next.waveOffered = waves > 0 && waves == extra.value(QStringLiteral("waveNames")).toList().size();
    }

    const bool failed = m_data.status == QLatin1String("failed");
    next.statusLabel = statusLabelNow();
    next.cancelShown = uploading() && m_data.showStatus && cardKind() != Kinds::CardFile;
    const bool resendable = (messageType() == QLatin1String("text") && !text().isEmpty())
                            || (isSticker() && !m_data.extra.toMap().value(QStringLiteral("sticker")).toMap().isEmpty());
    next.resendShown = m_data.showStatus && failed && mine && resendable && !groupSeen;
    next.footer.timeText = lastInGroup() ? time() : QString();
    next.footer.seenSlot = mine && group;
    next.footer.seenCount = next.footer.seenSlot ? int(m_data.seenUids.size()) : 0;
    if (m_data.showStatus && !groupSeen) {
        next.footer.statusText = next.statusLabel;
        if (next.resendShown) next.footer.statusText += QLatin1Char(' ') + L("Gửi lại", "Resend");
        else if (next.cancelShown) next.footer.statusText += QLatin1Char(' ') + L("Hủy", "Cancel");
    }
    if (theme) {
        next.footer.statusColor = failed ? theme->dangerTextColor()
                                  : m_data.status == QLatin1String("seen") ? theme->uiLinkColor() : theme->mutedTextColor();
    }
    next.footerHosted = (lastInGroup() || m_data.showStatus) && (next.footer.seenCount > 0 || next.resendShown || next.cancelShown);
    return next;
}

void MessageRowItem::sync() {
    Look next = look();
    if (next.recallText != m_look.recallText) m_textDirty = true;
    m_look = std::move(next);
    m_layoutDirty = true;
    setVisible(drawn());
    refresh();
    syncHeight();
    emit rowChanged();
    emit statusTextChanged();
    emit hostingChanged();
    syncDim();
    syncActions();
    syncViewport();
}

void MessageRowItem::syncContext() {
    if (look() != m_look) {
        sync();
        return;
    }
    syncDim();
    syncActions();
    syncViewport();
}

void MessageRowItem::syncActivity() {
    if (m_scope && m_scope->scrolling) setSelectingText(false);
    syncActions();
}

void MessageRowItem::syncHeight() {
    if (!isComponentComplete()) return;
    setHeight(drawn() ? m_parts.height + ScenePaint::dp(lastInGroup() ? 10 : 2) + ScenePaint::dp(kRowGap) : 0.0);
}

void MessageRowItem::syncActions() {
    const bool still = m_scope && !m_scope->scrolling;
    Actions next;
    next.touch = actionsAllowed() && m_scope && !msgId().isEmpty() && m_scope->touchActionMsgId == msgId();
    next.bar = still && actionsAllowed() && (m_hovered || next.touch);
    next.quickReact = still && m_data.canReact && m_scope->loggedIn && (m_hovered || m_quickReactBarOpen);
    if (next == m_actions) return;
    m_actions = next;
    emit actionsChanged();
}

void MessageRowItem::syncDim() {
    const bool dimmed = m_scope && m_scope->antiPeeking && !m_hovered;
    if (m_dimmed == dimmed) return;
    m_dimmed = dimmed;
    run(m_dim, dimmed ? kDimmed : 1.0, kDimMs);
    frame();
}

void MessageRowItem::syncViewport() {
    const bool tracked = isSticker() || runHead() || m_data.has(Kinds::FlagAnimatedMedia) || (isMine() && m_scope && m_scope->unreadReactions > 0);
    bool inside = true;
    if (tracked && m_scope && m_scope->viewportHeight > 0.0) {
        const qreal top = m_scope->viewportY;
        inside = y() + height() >= top - kViewportSlack && y() <= top + m_scope->viewportHeight + kViewportSlack;
    }
    if (std::exchange(m_inViewport, inside) != inside) emit inViewportChanged();
    syncSeen();
}

void MessageRowItem::syncSeen() {
    const bool shown = isComponentComplete() && m_scope && isMine() && m_data.hasUnreadReaction && m_scope->unreadReactions > 0
                       && m_scope->windowActive && isVisible() && m_inViewport;
    if (std::exchange(m_reactionShown, shown) != shown && shown) emit reactionSeen();
}

void MessageRowItem::componentComplete() {
    DrawnItem::componentComplete();
    syncHeight();
    syncViewport();
    if (m_data.status == QLatin1String("sending")) enter();
}

void MessageRowItem::enter() {
    m_rise.jump(ScenePaint::dp(kRise));
    m_appear.jump(0.0);
    run(m_rise, 0.0, kRiseMs);
    run(m_appear, 1.0, kAppearMs);
    frame();
}

void MessageRowItem::applyMotion() {
    const qreal rise = m_rise.value();
    const qreal appear = m_appear.value();
    if (rise != m_shiftY || appear != m_contentOpacity) {
        m_shiftY = rise;
        m_contentOpacity = appear;
        placeAvatar();
        emit motionChanged();
    }
    if (const qreal back = m_swipe.value(); m_swipeReturning && back != m_shiftX) {
        m_shiftX = back;
        placeAvatar();
        emit swipeOffsetChanged();
    }
}

void MessageRowItem::shift() {
    placeAvatar();
    placeHosted();
    update();
    emit swipeOffsetChanged();
}

void MessageRowItem::setSwipeOffset(qreal offset) {
    m_swipe.jump(offset);
    if (m_shiftX == offset) return;
    m_shiftX = offset;
    shift();
}

void MessageRowItem::setSwipeReturning(bool returning) {
    if (m_swipeReturning == returning) return;
    m_swipeReturning = returning;
    emit swipeReturningChanged();
    if (!returning) return;
    m_swipe.jump(m_shiftX);
    run(m_swipe, 0.0, kSwipeBackMs);
    frame();
}

void MessageRowItem::setTranslationState(const QString& state) {
    if (m_translationState == state) return;
    m_translationState = state;
    emit hostingChanged();
}

void MessageRowItem::setTranscriptState(const QString& state) {
    if (m_transcriptState == state) return;
    m_transcriptState = state;
    emit hostingChanged();
}

void MessageRowItem::setUploadProgress(qreal progress) {
    if (m_uploadProgress == progress) return;
    const bool moving = uploading() && progress >= 0.0;
    m_uploadProgress = progress;
    if (moving && relabelUpload()) emit statusTextChanged();
    else sync();
}

bool MessageRowItem::relabelUpload() {
    if (statusLabelNow() == m_look.statusLabel) return true;
    Look next = look();
    Look relabelled = m_look;
    relabelled.statusLabel = next.statusLabel;
    relabelled.footer.statusText = next.footer.statusText;
    if (next != relabelled) return false;
    if (drawn() && next.footer != m_look.footer) {
        if (MessageFooterItem::metricsOf(next.footer).size != m_footerMetrics.size) return false;
        if (!next.footerHosted) repaint();
    }
    m_look = std::move(next);
    return true;
}

void MessageRowItem::setSelected(bool selected) {
    if (m_selected == selected) return;
    m_selected = selected;
    repaint();
    emit selectedChanged();
}

void MessageRowItem::setSelectingText(bool selecting) {
    if (m_selectingText == selecting) return;
    m_selectingText = selecting;
    if (!selecting) setBodyHidden(false);
    emit selectingTextChanged();
}

void MessageRowItem::setBodyHidden(bool hidden) {
    if (m_bodyHidden == hidden) return;
    m_bodyHidden = hidden;
    repaint();
    emit bodyHiddenChanged();
}

void MessageRowItem::setSelectedBody(QQuickItem* body) {
    if (m_selectedBody == body) return;
    m_selectedBody = body;
    emit selectedBodyChanged();
}

void MessageRowItem::setQuickReactBarOpen(bool open) {
    if (m_quickReactBarOpen == open) return;
    m_quickReactBarOpen = open;
    syncActions();
    emit actionsChanged();
}

QVariant MessageRowItem::menuInfo() const {
    const auto* words = Platform::TextUtils::s_instance;
    const QString selection = m_selectedBody && words ? words->selectionText(m_selectedBody->property("selectedText").toString()) : QString();
    return QVariantMap{{QStringLiteral("id"), msgId()}, {QStringLiteral("text"), text()}, {QStringLiteral("isMine"), isMine()},
                       {QStringLiteral("selection"), selection}, {QStringLiteral("messageType"), messageType()},
                       {QStringLiteral("url"), href().isEmpty() ? mediaUrl() : href()}};
}

void MessageRowItem::repaint() {
    m_contentDirty = true;
    update();
}

void MessageRowItem::markThemeDirty() {
    m_look = look();
    m_textDirty = true;
    m_layoutDirty = true;
    emit rowChanged();
    emit statusTextChanged();
}

DrawnItem::Access MessageRowItem::access() const {
    if (!drawn() || !(textShown() || isSystem())) return {};
    return {.role = QAccessible::StaticText, .name = bodyText()};
}

void MessageRowItem::measure() {
    m_wasDrawn = drawn();
    setAcceptHoverEvents(drawn());
    setAcceptedMouseButtons(drawn() ? Qt::LeftButton | Qt::RightButton : Qt::NoButton);
    if (drawn()) {
        if (m_textDirty) {
            prepareText();
            m_textDirty = false;
        }
    } else {
        setHovered(false);
        setZone(Zone::None);
        m_body.clear();
        m_quote.clear();
        m_textDirty = true;
    }
    if (m_layoutDirty) {
        settle();
        m_layoutDirty = false;
    }
}

void MessageRowItem::settle() {
    if (m_settling) {
        m_settleAgain = true;
        return;
    }
    const qreal oldHeight = m_parts.height;
    m_settling = true;
    for (int round = 0; round < kSettleRounds; ++round) {
        m_settleAgain = false;
        m_parts = drawn() ? arrange() : Parts();
        widenHosted();
        if (!m_settleAgain) break;
    }
    m_settling = false;
    placeAvatar();
    placeHosted();
    syncHeight();
    emit layoutChanged();
    if (!qFuzzyCompare(1.0 + oldHeight, 1.0 + m_parts.height)) emit contentHeightChanged();
}

void MessageRowItem::host(HostedPart part, QQuickItem* item) {
    QPointer<QQuickItem>& slot = m_hosted[part];
    if (slot == item) return;
    if (slot) disconnect(slot, nullptr, this, nullptr);
    slot = item;
    if (item) {
        connect(item, &QQuickItem::widthChanged, this, &MessageRowItem::hostedChanged);
        connect(item, &QQuickItem::heightChanged, this, &MessageRowItem::hostedChanged);
        connect(item, &QQuickItem::implicitWidthChanged, this, &MessageRowItem::hostedChanged);
        connect(item, &QQuickItem::childrenChanged, this, &MessageRowItem::hostedChanged);
        connect(item, &QObject::destroyed, this, &MessageRowItem::hostedChanged);
    }
    hostedChanged();
    emit partsChanged();
}

void MessageRowItem::hostedChanged() {
    if (!ready()) return;
    settle();
    repaint();
}

QQuickItem* MessageRowItem::loaded(HostedPart part) const {
    QQuickItem* item = m_hosted[part];
    return item && !item->childItems().isEmpty() && item->height() > 0.0 ? item : nullptr;
}

QSizeF MessageRowItem::hostedSize(HostedPart part) const {
    const QQuickItem* item = loaded(part);
    return item ? QSizeF(qCeil(item->width()), qCeil(item->height())) : QSizeF(0.0, 0.0);
}

void MessageRowItem::widenHosted() {
    const auto widen = [this](HostedPart part, qreal wanted) {
        if (QQuickItem* item = m_hosted[part]; item && wanted > 0.0) item->setWidth(wanted);
    };
    widen(UnreadPart, width());
    widen(PlainPart, width());
    widen(HeadPart, m_parts.head.width());
    widen(NotePart, m_parts.note.width());
}

void MessageRowItem::placeHosted() {
    const QPointF shift(m_shiftX, m_shiftY);
    const auto put = [this](HostedPart part, const QPointF& position, qreal opacity) {
        QQuickItem* item = loaded(part);
        if (!item) return;
        item->setPosition(position);
        item->setOpacity(opacity);
    };
    put(UnreadPart, m_parts.unread.topLeft(), 1.0);
    put(PlainPart, m_parts.plain.topLeft(), 1.0);
    put(HeadPart, m_parts.head.topLeft() + shift, partOpacity());
    put(MediaPart, m_parts.media.topLeft() + shift, partOpacity());
    put(BodyPart, m_parts.body.topLeft() + shift, partOpacity());
    put(NotePart, m_parts.note.topLeft() + shift, partOpacity());
}

void MessageRowItem::frame() {
    applyMotion();
    placeHosted();
    update();
    emit partOpacityChanged();
}

void MessageRowItem::prepareText() {
    m_body.setCentered(isSystem());
    if (isSystem()) {
        m_body.setLineSpacingRatio(1.0);
        if (m_look.reminderId.isEmpty()) setMarkup(m_body, m_data.linkifiedText.simplified(), smallFont(), QStringLiteral("underline"));
        else m_body.setPlain(m_data.text, smallFont());
        m_quote.clear();
        return;
    }
    const int bodyPx = !m_data.isRecalled && m_data.jumboEmojiSize > 0 ? m_data.jumboEmojiSize : ScenePaint::textPx(TextRole::Body);
    QFont font = ScenePaint::uiFont(bodyPx);
    font.setItalic(m_data.isRecalled);
    m_body.setLineSpacingRatio(!m_data.isRecalled && m_data.jumboEmojiSize > 0 ? 1.0 : 1.08);
    if (!drawsText()) {
        m_body.clear();
    } else if (!m_data.isRecalled && m_data.hasRichMarkup) {
        setMarkup(m_body, m_data.richText, font, QStringLiteral("none"));
    } else {
        m_body.setPlain(m_data.isRecalled ? m_look.recallText : m_data.text, font);
    }
    if (framed() && quoteShown()) m_quote.setPlain(m_data.quoteDisplayText, smallFont(), kQuoteLines);
    else m_quote.clear();
}

qreal MessageRowItem::avatarLeft() const {
    return selectionMode() ? ScenePaint::dp(12) + ScenePaint::dp(20) + ScenePaint::dp(8) : ScenePaint::dp(16);
}

MessageRowItem::Parts MessageRowItem::arrange() {
    Parts parts;
    const int avatarSide = ScenePaint::dp(kAvatarSize);
    const qreal left = avatarLeft();
    const qreal columnLeft = left + avatarSide + kColumnSpacing;
    const qreal columnRight = width() - kMineMargin;
    const auto place = [&](qreal partWidth) { return m_look.authorRight ? columnRight - partWidth : columnLeft; };

    qreal y = 0.0;
    if (!m_look.dateText.isEmpty()) {
        const ScenePaint::TextLine line(m_look.dateText, smallFont());
        const QRectF area(0.0, kDateTopMargin, width(), ScenePaint::dp(30));
        const QSizeF pill(line.width() + kDatePadding, ScenePaint::dp(22));
        parts.datePill = QRectF(ScenePaint::centered(area, pill), pill);
        y = area.bottom() + kPartSpacing;
    }
    if (const QSizeF unread = hostedSize(UnreadPart); unread.height() > 0.0) {
        parts.unread = QRectF(0.0, y + kUnreadTopMargin, width(), unread.height());
        y = parts.unread.bottom() + kPartSpacing;
    }
    if (!framed()) {
        m_footerMetrics = {};
        if (isSystem()) {
            arrangeNotice(parts, y);
            y = parts.noticeTime.bottom() + kPartSpacing;
        }
        const qreal plain = hostedSize(PlainPart).height();
        if (plain > 0.0) parts.plain = QRectF(0.0, y, width(), plain);
        parts.height = plain > 0.0 ? parts.plain.bottom() : qMax(0.0, y - kPartSpacing);
        return parts;
    }

    const qreal top = y;
    if (!m_look.authorRight && m_data.firstInGroup) parts.avatar = QRectF(left, top, avatarSide, avatarSide);
    const qreal headHeight = hostedSize(HeadPart).height();
    y += headHeight;
    qreal senderHeight = 0.0;
    const qreal bubbleCap = maxBubble();
    if (!m_look.senderLabel.isEmpty()) {
        const qreal widest = qMin(bubbleCap, qMax<qreal>(ScenePaint::dp(120), width() * 0.7));
        const ScenePaint::TextLine line(m_look.senderLabel, smallFont(QFont::DemiBold), widest);
        parts.sender = QRectF(columnLeft, y, line.width(), line.height());
        senderHeight = line.height() + kPartSpacing;
        y += senderHeight;
    }
    parts.actionsTop = top + senderHeight + 2.0;
    if (const QSizeF media = hostedSize(MediaPart); !media.isEmpty()) {
        parts.media = QRectF(QPointF(place(media.width()), y), media);
        parts.content = parts.media;
        y = parts.media.bottom();
    }
    if (!bubbleHidden()) {
        arrangeBubble(parts, y);
        parts.content = parts.media.isEmpty() ? parts.bubble : parts.media.united(parts.bubble);
        y = parts.bubble.bottom();
    }
    if (!m_data.reaction.isEmpty()) y += kReactionHeight;
    m_footerMetrics = {};
    if (m_data.lastInGroup || m_data.showStatus) {
        m_footerMetrics = MessageFooterItem::metricsOf(m_look.footer);
        const QSizeF size = m_footerMetrics.size;
        parts.footer = QRectF(place(size.width()), y + kPartSpacing, size.width(), size.height());
        y = parts.footer.bottom();
    }
    if (headHeight > 0.0) parts.head = QRectF(place(qFloor(bubbleCap)), top, qFloor(bubbleCap), headHeight);
    parts.height = m_look.authorRight ? y : qMax(y, top + avatarSide);
    return parts;
}

void MessageRowItem::arrangeNotice(Parts& parts, qreal top) {
    const qreal room = qMax<qreal>(0.0, width() - 2.0 * kNoticeMargin);
    m_body.fit(room);
    parts.text = QRectF(kNoticeMargin, top, room, m_body.height());
    parts.noticeTime = QRectF(kNoticeMargin, parts.text.bottom() + kPartSpacing, room, ScenePaint::lineHeight(smallFont()));
}

void MessageRowItem::arrangeBubble(Parts& parts, qreal top) {
    const bool jumbo = m_data.jumboEmojiSize > 0;
    const int padX = bareBody() ? 0 : ScenePaint::dp(jumbo ? 4 : 12);
    const int padY = bareBody() ? 0 : ScenePaint::dp(isPhoto() ? 7 : (jumbo ? 2 : 8));
    const int spareX = bareBody() ? 0 : ScenePaint::dp(jumbo ? 8 : 24);
    const int spareY = bareBody() ? 0 : ScenePaint::dp(isPhoto() ? 17 : (jumbo ? 4 : 16));
    const qreal bubbleCap = maxBubble();
    const qreal innerMax = bubbleCap - ScenePaint::dp(24);
    const int gap = ScenePaint::dp(4);
    const QSizeF body = hostedSize(BodyPart);
    const qreal noteHeight = hostedSize(NotePart).height();

    qreal textNatural = drawsText() ? qMin(m_body.naturalWidth(), innerMax) : 0.0;
    qreal quoteSenderHeight = 0.0;
    qreal inner = 0.0;
    if (isPhoto()) {
        inner = qMax<qreal>(0.0, parts.media.width() - spareX);
        textNatural = qMin(textNatural, inner);
    } else {
        inner = qMax(textNatural, body.width());
        if (noteHeight > 0.0) inner = qMax(inner, qMin(m_hosted[NotePart]->implicitWidth(), innerMax));
    }
    if (quoteShown()) {
        const ScenePaint::TextLine sender(m_data.quoteSender, smallFont(QFont::DemiBold));
        quoteSenderHeight = sender.height();
        const qreal wanted = qMin(qMax(sender.naturalWidth(), m_quote.naturalWidth()) + 18.0, innerMax);
        if (!isPhoto()) inner = qMax(inner, qMax(wanted, qMin<qreal>(kQuoteMinWidth, innerMax)));
    }
    const qreal bubbleWidth = isPhoto() ? parts.media.width() : qRound(qMin(inner + spareX, bubbleCap));
    inner = qMax<qreal>(0.0, bubbleWidth - spareX);
    const qreal bubbleLeft = m_look.authorRight ? width() - kMineMargin - bubbleWidth : avatarLeft() + ScenePaint::dp(kAvatarSize) + kColumnSpacing;
    const qreal left = bubbleLeft + padX;

    const qreal first = top + padY;
    qreal y = first;
    const auto stack = [&](const QSizeF& size) {
        if (y > first) y += gap;
        const QRectF rect(QPointF(left, y), size);
        y = rect.bottom();
        return rect;
    };
    if (quoteShown()) {
        m_quote.fit(qMax<qreal>(0.0, inner - 18.0));
        parts.quote = stack(QSizeF(inner, quoteSenderHeight + 1.0 + m_quote.height() + 10.0));
        parts.quoteSender = QRectF(parts.quote.x() + 10.0, parts.quote.y() + 5.0, qMax<qreal>(0.0, inner - 18.0), quoteSenderHeight);
        parts.quoteText = QRectF(parts.quoteSender.x(), parts.quoteSender.bottom() + 1.0, parts.quoteSender.width(), m_quote.height());
    }
    if (body.height() > 0.0) {
        parts.body = stack(body);
        if (longBody()) parts.text = parts.body;
    }
    if (drawsText()) {
        m_body.fit(qMin(textNatural, inner));
        parts.text = stack(QSizeF(qMin(textNatural, inner), m_body.height()));
    }
    if (noteHeight > 0.0) parts.note = stack(QSizeF(inner, noteHeight));
    parts.bubble = QRectF(bubbleLeft, top, bubbleWidth, y - first + spareY);
}

void MessageRowItem::placeAvatar() {
    if (m_parts.avatar.isEmpty()) {
        if (m_avatar) m_avatar->setVisible(false);
        return;
    }
    if (!m_avatar) {
        m_avatar = new AvatarItem(this);
        m_avatar->setAvatarSize(kAvatarSize);
        m_avatar->setShowStatusDot(false);
    }
    m_avatar->setVisible(true);
    m_avatar->setName(m_look.authorName);
    m_avatar->setColorKey(senderId());
    m_avatar->setAvatarUrl(m_look.authorAvatar);
    m_avatar->setPosition(m_parts.avatar.topLeft() + QPointF(m_shiftX, m_shiftY));
    m_avatar->setOpacity(m_contentOpacity);
}

QString MessageRowItem::linkAt(const QPointF& position) const {
    return m_parts.text.contains(position) ? m_body.anchorAt(position - m_parts.text.topLeft()) : QString();
}

MessageRowItem::Zone MessageRowItem::zoneAt(const QPointF& position) const {
    if (!drawn()) return Zone::None;
    if (!m_data.senderId.isEmpty() && m_parts.avatar.contains(position)) return Zone::Avatar;
    if (m_parts.sender.contains(position)) return Zone::Sender;
    if (m_parts.quote.contains(position)) return Zone::Quote;
    if (m_parts.text.contains(position)) {
        if (!m_look.reminderId.isEmpty()) return Zone::Reminder;
        if (!linkAt(position).isEmpty()) return Zone::Link;
        return isSystem() ? Zone::None : Zone::Body;
    }
    if (!m_look.footerHosted && QRectF(m_parts.footer.topLeft(), QSizeF(m_footerMetrics.timeWidth, m_parts.footer.height())).contains(position))
        return Zone::Time;
    return Zone::None;
}

bool MessageRowItem::isSelectableAt(qreal x, qreal y) const {
    return !m_data.isRecalled && zoneAt(QPointF(x, y)) == Zone::Body;
}

void MessageRowItem::setZone(Zone zone) {
    if (m_zone == zone) return;
    const Zone previous = m_zone;
    m_zone = zone;
    switch (zone) {
    case Zone::Avatar:
    case Zone::Sender:
    case Zone::Quote:
    case Zone::Reminder:
    case Zone::Link: setCursor(Qt::PointingHandCursor); break;
    case Zone::Body: setCursor(m_data.isRecalled ? Qt::ArrowCursor : Qt::IBeamCursor); break;
    default: unsetCursor(); break;
    }
    const auto highlights = [](Zone part) { return part == Zone::Sender || part == Zone::Quote; };
    if (highlights(previous) || highlights(zone)) repaint();
    if (previous == Zone::Reminder || zone == Zone::Reminder) update();
    if (previous == Zone::Time || zone == Zone::Time) emit timeHoveredChanged();
}

void MessageRowItem::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    if (isSystem()) update();
    emit hoveredChanged();
    syncDim();
    syncActions();
}

void MessageRowItem::trackHover(const QPointF& position) {
    setZone(zoneAt(position - QPointF(m_shiftX, m_shiftY)));
}

void MessageRowItem::hoverEnterEvent(QHoverEvent* event) {
    setHovered(true);
    trackHover(event->position());
    event->ignore();
}

void MessageRowItem::hoverMoveEvent(QHoverEvent* event) {
    trackHover(event->position());
    event->ignore();
}

void MessageRowItem::hoverLeaveEvent(QHoverEvent* event) {
    setHovered(false);
    setZone(Zone::None);
    event->ignore();
}

void MessageRowItem::mousePressEvent(QMouseEvent* event) {
    m_pressedZone = Zone::None;
    m_selectionPressed = false;
    if (selectionMode() && selectable() && event->button() == Qt::LeftButton) {
        m_selectionPressed = true;
        event->accept();
        return;
    }
    m_menuPressed = event->button() == Qt::RightButton && m_parts.bubble.contains(event->position());
    if (event->button() == Qt::LeftButton) {
        const Zone zone = zoneAt(event->position());
        if (zone != Zone::Body && zone != Zone::Time) m_pressedZone = zone;
        m_pressedLink = zone == Zone::Link ? linkAt(event->position()) : QString();
        const bool fromMouse = event->deviceType() != QInputDevice::DeviceType::TouchScreen
                               && event->source() == Qt::MouseEventNotSynthesized;
        m_textDragging = false;
        m_textPressedTwice = false;
        m_textPressed = fromMouse && framed() && !m_data.isRecalled && (zone == Zone::Body || zone == Zone::Link);
        m_textPressPoint = event->position();
        if (m_textPressed) setKeepMouseGrab(true);
    }
    event->setAccepted(m_menuPressed || m_textPressed || m_pressedZone != Zone::None);
}

void MessageRowItem::mouseMoveEvent(QMouseEvent* event) {
    if (!m_textPressed) {
        event->ignore();
        return;
    }
    const QPointF position = event->position();
    if (!m_textDragging && (position - m_textPressPoint).manhattanLength() < kTextDragDistance) return;
    m_textDragging = true;
    m_pressedZone = Zone::None;
    emit textDragged(m_textPressPoint.x(), m_textPressPoint.y(), position.x(), position.y());
}

void MessageRowItem::mouseDoubleClickEvent(QMouseEvent* event) {
    if (!m_textPressed) {
        QQuickItem::mouseDoubleClickEvent(event);
        return;
    }
    m_textPressedTwice = true;
    emit textDoubleClicked(event->position().x(), event->position().y());
}

void MessageRowItem::endTextPress() {
    if (!m_textPressed) return;
    m_textPressed = false;
    m_textDragging = false;
    setKeepMouseGrab(false);
}

void MessageRowItem::mouseReleaseEvent(QMouseEvent* event) {
    if (std::exchange(m_selectionPressed, false)) {
        if (boundingRect().contains(event->position())) emit selectionToggled(msgId());
        return;
    }
    const bool textClick = m_textPressed && !m_textDragging && !m_textPressedTwice;
    endTextPress();
    if (textClick) emit textClicked();
    const QPointF position = event->position();
    const Zone zone = std::exchange(m_pressedZone, Zone::None);
    const QString link = std::exchange(m_pressedLink, QString());
    if (std::exchange(m_menuPressed, false)) {
        if (!m_data.isRecalled && m_parts.bubble.contains(position)) emit menuClicked(position.x(), position.y());
        return;
    }
    if (zone == Zone::None || zoneAt(position) != zone) return;
    if (zone == Zone::Avatar || zone == Zone::Sender) emit authorClicked();
    else if (zone == Zone::Quote && !quoteMsgId().isEmpty()) emit quoteClicked();
    else if (zone == Zone::Link && link == linkAt(position)) emit linkClicked(link);
    else if (zone == Zone::Reminder) emit reminderClicked(m_look.reminderId);
}

void MessageRowItem::mouseUngrabEvent() {
    endTextPress();
    m_pressedZone = Zone::None;
    m_menuPressed = false;
    m_selectionPressed = false;
}

void MessageRowItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.y() != oldGeometry.y() || newGeometry.height() != oldGeometry.height()) syncViewport();
    if (!qFuzzyCompare(1.0 + newGeometry.width(), 1.0 + oldGeometry.width())) {
        emit maxBubbleChanged();
        m_layoutDirty = true;
        refresh();
    }
}

void MessageRowItem::itemChange(ItemChange change, const ItemChangeData& value) {
    DrawnItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged && !value.boolValue) {
        setHovered(false);
        setZone(Zone::None);
    }
    if (change == ItemVisibleHasChanged) syncSeen();
}

void MessageRowItem::paintDate(QSGNode* parent, qreal dpr) const {
    if (m_look.dateText.isEmpty()) return;
    ScenePaint::addBox(parent, window(), m_parts.datePill,
                       {.fill = ThemeManager::s_instance->timestampColor(), .radius = qreal(ScenePaint::dp(10))}, dpr);
    const ScenePaint::TextLine line(m_look.dateText, smallFont());
    ScenePaint::addCenteredText(parent, window(), line, m_parts.datePill, Qt::white);
}

void MessageRowItem::paintNotice(QSGNode* parent) const {
    const auto* theme = ThemeManager::s_instance;
    m_body.paint(parent, window(), m_parts.text.topLeft(), m_look.reminderId.isEmpty() ? theme->secondaryTextColor() : theme->uiLinkColor(),
                 theme->uiLinkColor());
}

void MessageRowItem::paintNoticeTime(QSGNode* parent) const {
    const auto* words = Platform::TextUtils::s_instance;
    TextBlock line;
    line.setCentered(true);
    line.setPlain(words ? words->fullTimestamp(ts(), time()) : time(), smallFont());
    line.fit(m_parts.noticeTime.width());
    const QColor ink = ThemeManager::s_instance->secondaryTextColor();
    line.paint(parent, window(), m_parts.noticeTime.topLeft(), ink, ink);
}

QColor MessageRowItem::quoteAccentColor() const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return {};
    const QString key = m_data.quoteSenderId.isEmpty() ? m_data.quoteSender : m_data.quoteSenderId;
    return key.isEmpty() ? theme->accentColor() : theme->senderNameColor(key);
}

void MessageRowItem::paintContent(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (!m_look.senderLabel.isEmpty()) {
        const QString key = senderId().isEmpty() ? m_look.senderLabel : senderId();
        ScenePaint::addText(parent, window(), ScenePaint::TextLine(m_look.senderLabel, smallFont(QFont::DemiBold), m_parts.sender.width()),
                            m_parts.sender.topLeft(), m_zone == Zone::Sender ? theme->uiLinkColor() : theme->senderNameColor(key));
    }
    const bool jumbo = m_data.jumboEmojiSize > 0;
    const bool clear = jumbo || bareBody();
    const bool picked = selectionMode() && m_selected;
    const QColor highlight = theme->focusRingColor();
    const qreal corner = ScenePaint::dp(8);
    const qreal contentCorner = bareBody() ? ScenePaint::dp(16) : corner;
    if (picked && !m_parts.content.isEmpty()) {
        QColor glow = highlight;
        glow.setAlphaF(theme->isDarkMode() ? 0.24f : 0.16f);
        const qreal halo = ScenePaint::dp(4);
        ScenePaint::addBox(parent, window(), m_parts.content.adjusted(-halo, -halo, halo, halo),
                           {.fill = glow, .radius = contentCorner + halo, .sliceSmall = true}, dpr);
        const qreal ring = 2.0;
        ScenePaint::addBox(parent, window(), m_parts.content.adjusted(-ring, -ring, ring, ring),
                           {.fill = Qt::transparent, .radius = contentCorner + ring, .border = highlight, .borderWidth = ring, .sliceSmall = true}, dpr);
    }
    if (!bubbleHidden() && (!clear || m_look.searchHit)) {
        QColor fill = clear ? QColor(Qt::transparent) : (m_data.isMine ? theme->chatBubbleMine() : theme->chatBubbleTheir());
        if (picked && !clear) fill = ScenePaint::blend(fill, highlight, theme->isDarkMode() ? 0.22 : 0.16);
        ScenePaint::addBox(parent, window(), m_parts.bubble,
                           {.fill = fill, .radius = corner, .border = theme->accentColor(),
                            .borderWidth = (m_look.searchHit && !picked) ? 2.0 : 0.0, .squareTop = isPhoto(), .sliceSmall = true}, dpr);
    }
    if (!m_parts.quote.isEmpty()) {
        const QRectF& card = m_parts.quote;
        const QColor quoteAccent = quoteAccentColor();
        ScenePaint::addBox(parent, window(), card,
                           {.fill = m_zone == Zone::Quote ? theme->selectedColor() : theme->hoverColor(), .radius = 4.0}, dpr);
        ScenePaint::addBox(parent, window(), QRectF(card.x(), card.y(), 3.0, card.height()),
                           {.fill = quoteAccent, .radius = 1.5}, dpr);
        ScenePaint::addText(parent, window(),
                            ScenePaint::TextLine(m_data.quoteSender, smallFont(QFont::DemiBold), m_parts.quoteSender.width()),
                            m_parts.quoteSender.topLeft(), quoteAccent);
        m_quote.paint(parent, window(), m_parts.quoteText.topLeft(), theme->secondaryTextColor(), theme->uiLinkColor());
    }
    if (!m_bodyHidden && drawsText()) {
        m_body.paint(parent, window(), m_parts.text.topLeft(), m_data.isRecalled ? theme->mutedTextColor() : theme->textColor(),
                     theme->uiLinkColor());
    }
    if (!m_look.footerHosted && !m_parts.footer.isEmpty())
        MessageFooterItem::paint(parent, window(), m_look.footer, m_footerMetrics, m_parts.footer);
}

void MessageRowItem::paintReplyHint(QSGNode* parent, qreal dpr) const {
    const int side = ScenePaint::dp(kReplyIcon);
    const QRectF icon(ScenePaint::dp(12), (height() - ScenePaint::dp(kRowGap) - side) / 2.0, side, side);
    ScenePaint::addIcon(parent, window(), QStringLiteral("reply"), ThemeManager::s_instance->uiLinkColor(), icon, dpr);
}

void MessageRowItem::paintSelectionOverlay(QSGNode* parent, qreal dpr) const {
    if (!selectionMode() || !selectable()) return;
    const int side = ScenePaint::dp(20);
    const QRectF target = !m_parts.content.isEmpty() ? m_parts.content : m_parts.plain;
    const qreal y = !target.isEmpty() ? target.center().y() - side / 2.0 : qRound((height() - side) / 2.0);
    ScenePaint::addPickMark(parent, window(), QRectF(ScenePaint::dp(12), y, side, side), m_selected, dpr);
}

QSGNode* MessageRowItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    auto* root = static_cast<RowNode*>(oldNode);
    if (!drawn() || !window() || !ThemeManager::s_instance || width() <= 0.0) {
        delete root;
        m_contentDirty = true;
        return nullptr;
    }
    if (!root || m_contentDirty) {
        const std::unique_ptr<QSGNode> replaced(root);
        root = new RowNode;
        const qreal dpr = ScenePaint::pixelRatio(this);
        paintSelectionOverlay(root, dpr);
        paintDate(root, dpr);
        if (isSystem()) paintNotice(root);
        root->fade = new QSGOpacityNode;
        if (framed()) paintContent(root->fade, dpr);
        root->shift = new QSGTransformNode;
        root->shift->appendChildNode(root->fade);
        root->appendChildNode(root->shift);
        m_contentDirty = false;
    }
    const QMatrix4x4 moved = offset(m_shiftX, m_shiftY);
    if (root->shift->matrix() != moved) root->shift->setMatrix(moved);
    root->fade->setOpacity(partOpacity());
    if (m_shiftX > 0.0 && !root->reply) {
        root->reply = new QSGOpacityNode;
        paintReplyHint(root->reply, ScenePaint::pixelRatio(this));
        root->appendChildNode(root->reply);
    }
    if (root->reply) root->reply->setOpacity(qBound(0.0, m_shiftX / ScenePaint::dp(kSwipeReply), 1.0));
    if (isSystem()) {
        reveal(root, root->noticeTime, m_hovered, [this](QSGNode* layer) { paintNoticeTime(layer); });
        reveal(root, root->underline, m_zone == Zone::Reminder, [this](QSGNode* layer) {
            m_body.paintUnderline(layer, window(), m_parts.text.topLeft(), ThemeManager::s_instance->uiLinkColor());
        });
    }
    return root;
}

}
