#include "message_row_item.h"

#include "avatar_item.h"
#include "scene_paint.h"
#include "toggle_item.h"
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

using Platform::ThemeManager;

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
constexpr int kReactionHeight = 12;
constexpr int kDimMs = 150;
constexpr qreal kDimmed = 0.08;
constexpr int kSettleRounds = 4;

struct RowNode : QSGTransformNode {
    QSGTransformNode* shift{nullptr};
    QSGOpacityNode* fade{nullptr};
};

QFont smallFont(QFont::Weight weight = QFont::Normal) {
    return ScenePaint::uiFont(ScenePaint::fontPx(12, 9), weight);
}

QMatrix4x4 offset(qreal x, qreal y) {
    QMatrix4x4 matrix;
    matrix.translate(float(x), float(y));
    return matrix;
}

}

MessageRowItem::MessageRowItem(QQuickItem* parent) : DrawnItem(parent) {
    if (auto* theme = ThemeManager::s_instance) {
        connect(theme, &ThemeManager::uiScaleChanged, this, [this]() {
            if (m_maxBubble <= 0.0) emit maxBubbleChanged();
        });
    }
}

qreal MessageRowItem::maxBubble() const {
    if (m_maxBubble > 0.0) return m_maxBubble;
    const qreal w = width();
    const qreal cap = ScenePaint::dp(560);
    const qreal minSpan = qMax<qreal>(ScenePaint::dp(120), w - ScenePaint::dp(72));
    const qreal share = qMax<qreal>(w * 0.7, qMin<qreal>(w - ScenePaint::dp(112), ScenePaint::dp(420)));
    return qMin(cap, qMin(minSpan, share));
}

bool MessageRowItem::longBody() const {
    return !m_isRecalled && m_text.size() > kLongBody;
}

void MessageRowItem::repaint() {
    m_contentDirty = true;
    update();
}

void MessageRowItem::move(qreal& field, qreal value, void (MessageRowItem::*changed)()) {
    if (qFuzzyCompare(1.0 + field, 1.0 + value)) return;
    field = value;
    placeAvatar();
    placeHosted();
    update();
    emit (this->*changed)();
    if (&field == &m_contentOpacity) emit partOpacityChanged();
}

void MessageRowItem::markThemeDirty() {
    m_textDirty = true;
    m_layoutDirty = true;
}

void MessageRowItem::measure() {
    m_wasDrawn = m_drawn;
    setAcceptHoverEvents(m_drawn);
    setAcceptedMouseButtons(m_drawn ? Qt::LeftButton | Qt::RightButton : Qt::NoButton);
    if (m_drawn) {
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
        m_parts = m_drawn ? arrange() : Parts();
        widenHosted();
        if (!m_settleAgain) break;
    }
    m_settling = false;
    placeAvatar();
    placeHosted();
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

void MessageRowItem::setDimmed(bool value) {
    if (m_dimmed == value) return;
    m_dimmed = value;
    run(m_dim, value ? kDimmed : 1.0, kDimMs);
    frame();
    emit dimmedChanged();
}

void MessageRowItem::frame() {
    placeHosted();
    update();
    emit partOpacityChanged();
}

void MessageRowItem::prepareText() {
    const int bodyPx = !m_isRecalled && m_jumboEmojiSize > 0 ? m_jumboEmojiSize : ScenePaint::fontPx(14, 11);
    QFont font = ScenePaint::uiFont(bodyPx);
    font.setItalic(m_isRecalled);
    if (!drawsText()) {
        m_body.clear();
    } else if (!m_isRecalled && m_hasRichMarkup) {
        const auto* theme = ThemeManager::s_instance;
        const QString link = theme ? theme->uiLinkColorHex() : QStringLiteral("#0068ff");
        const QColor linkColor = theme ? theme->uiLinkColor() : QColor(QStringLiteral("#0068ff"));
        m_body.setRich(QStringLiteral("<style>a{color:%1;text-decoration:none}</style>").arg(link) + m_richText, font, linkColor);
    } else {
        m_body.setPlain(m_isRecalled ? m_recallText : m_text, font);
    }
    if (m_framed && m_quoteShown) m_quote.setPlain(m_quoteDisplayText, smallFont(), kQuoteLines);
    else m_quote.clear();
}

MessageRowItem::Parts MessageRowItem::arrange() {
    Parts parts;
    const int avatarSide = ScenePaint::dp(kAvatarSize);
    const qreal columnLeft = ScenePaint::dp(16) + avatarSide + kColumnSpacing;
    const qreal columnRight = width() - kMineMargin;
    const auto place = [&](qreal partWidth) { return m_authorRight ? columnRight - partWidth : columnLeft; };

    qreal y = 0.0;
    if (!m_dateText.isEmpty()) {
        const ScenePaint::TextLine line(m_dateText, smallFont());
        const QRectF area(0.0, kDateTopMargin, width(), ScenePaint::dp(30));
        const QSizeF pill(line.width() + kDatePadding, ScenePaint::dp(22));
        parts.datePill = QRectF(ScenePaint::centered(area, pill), pill);
        y = area.bottom() + kPartSpacing;
    }
    if (const QSizeF unread = hostedSize(UnreadPart); unread.height() > 0.0) {
        parts.unread = QRectF(0.0, y + kUnreadTopMargin, width(), unread.height());
        y = parts.unread.bottom() + kPartSpacing;
    }
    if (!m_framed) {
        const qreal plain = hostedSize(PlainPart).height();
        if (plain > 0.0) parts.plain = QRectF(0.0, y, width(), plain);
        parts.height = plain > 0.0 ? parts.plain.bottom() : qMax(0.0, y - kPartSpacing);
        return parts;
    }

    const qreal top = y;
    if (!m_authorRight && m_firstInGroup) parts.avatar = QRectF(ScenePaint::dp(16), top, avatarSide, avatarSide);
    const qreal headHeight = hostedSize(HeadPart).height();
    y += headHeight;
    qreal senderHeight = 0.0;
    const qreal bubbleCap = maxBubble();
    if (!m_senderLabel.isEmpty()) {
        const qreal widest = qMin(bubbleCap, qMax<qreal>(ScenePaint::dp(120), width() * 0.7));
        const ScenePaint::TextLine line(m_senderLabel, smallFont(), widest);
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
    if (!m_bubbleHidden) {
        arrangeBubble(parts, y);
        parts.content = parts.media.isEmpty() ? parts.bubble : parts.media.united(parts.bubble);
        y = parts.bubble.bottom();
    }
    if (!m_reaction.isEmpty()) y += kReactionHeight;
    m_footerMetrics = {};
    if (m_lastInGroup || m_showStatus) {
        m_footerMetrics = MessageFooterItem::metricsOf(m_footer);
        const QSizeF size = m_footerMetrics.size;
        parts.footer = QRectF(place(size.width()), y + kPartSpacing, size.width(), size.height());
        y = parts.footer.bottom();
    }
    if (headHeight > 0.0) parts.head = QRectF(place(qFloor(bubbleCap)), top, qFloor(bubbleCap), headHeight);
    parts.height = m_authorRight ? y : qMax(y, top + avatarSide);
    return parts;
}

void MessageRowItem::arrangeBubble(Parts& parts, qreal top) {
    const bool jumbo = m_jumboEmojiSize > 0;
    const int padX = m_bareBody ? 0 : ScenePaint::dp(jumbo ? 4 : 12);
    const int padY = m_bareBody ? 0 : ScenePaint::dp(m_underMedia ? 7 : (jumbo ? 2 : 8));
    const int spareX = m_bareBody ? 0 : ScenePaint::dp(jumbo ? 8 : 24);
    const int spareY = m_bareBody ? 0 : ScenePaint::dp(m_underMedia ? 17 : (jumbo ? 4 : 16));
    const qreal bubbleCap = maxBubble();
    const qreal innerMax = bubbleCap - ScenePaint::dp(24);
    const int gap = ScenePaint::dp(4);
    const QSizeF body = hostedSize(BodyPart);
    const qreal noteHeight = hostedSize(NotePart).height();

    qreal textNatural = drawsText() ? qMin(m_body.naturalWidth(), innerMax) : 0.0;
    qreal quoteSenderHeight = 0.0;
    qreal inner = 0.0;
    if (m_underMedia) {
        inner = qMax<qreal>(0.0, parts.media.width() - spareX);
        textNatural = qMin(textNatural, inner);
    } else {
        inner = qMax(textNatural, body.width());
        if (noteHeight > 0.0) inner = qMax(inner, qMin(m_hosted[NotePart]->implicitWidth(), innerMax));
    }
    if (m_quoteShown) {
        const ScenePaint::TextLine sender(m_quoteSender, smallFont(QFont::DemiBold));
        quoteSenderHeight = sender.height();
        const qreal wanted = qMin(qMax(sender.naturalWidth(), m_quote.naturalWidth()) + 18.0, innerMax);
        if (!m_underMedia) inner = qMax(inner, qMax(wanted, qMin<qreal>(kQuoteMinWidth, innerMax)));
    }
    const qreal bubbleWidth = m_underMedia ? parts.media.width() : qRound(qMin(inner + spareX, bubbleCap));
    inner = qMax<qreal>(0.0, bubbleWidth - spareX);
    const qreal bubbleLeft = m_authorRight ? width() - kMineMargin - bubbleWidth : ScenePaint::dp(16) + ScenePaint::dp(kAvatarSize) + kColumnSpacing;
    const qreal left = bubbleLeft + padX;

    const qreal first = top + padY;
    qreal y = first;
    const auto stack = [&](const QSizeF& size) {
        if (y > first) y += gap;
        const QRectF rect(QPointF(left, y), size);
        y = rect.bottom();
        return rect;
    };
    if (m_quoteShown) {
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
    m_avatar->setName(m_authorName);
    m_avatar->setAvatarUrl(m_authorAvatar);
    m_avatar->setPosition(m_parts.avatar.topLeft() + QPointF(m_shiftX, m_shiftY));
    m_avatar->setOpacity(m_contentOpacity);
}

QString MessageRowItem::linkAt(const QPointF& position) const {
    return m_parts.text.contains(position) ? m_body.anchorAt(position - m_parts.text.topLeft()) : QString();
}

MessageRowItem::Zone MessageRowItem::zoneAt(const QPointF& position) const {
    if (!m_drawn) return Zone::None;
    if (!m_senderId.isEmpty() && m_parts.avatar.contains(position)) return Zone::Avatar;
    if (m_parts.sender.contains(position)) return Zone::Sender;
    if (m_parts.quote.contains(position)) return Zone::Quote;
    if (m_parts.text.contains(position)) return linkAt(position).isEmpty() ? Zone::Body : Zone::Link;
    if (!m_footerHosted && QRectF(m_parts.footer.topLeft(), QSizeF(m_footerMetrics.timeWidth, m_parts.footer.height())).contains(position))
        return Zone::Time;
    return Zone::None;
}

bool MessageRowItem::isSelectableAt(qreal x, qreal y) const {
    return !m_isRecalled && zoneAt(QPointF(x, y)) == Zone::Body;
}

void MessageRowItem::setZone(Zone zone) {
    if (m_zone == zone) return;
    const Zone previous = m_zone;
    m_zone = zone;
    switch (zone) {
    case Zone::Avatar:
    case Zone::Sender:
    case Zone::Quote:
    case Zone::Link: setCursor(Qt::PointingHandCursor); break;
    case Zone::Body: setCursor(m_isRecalled ? Qt::ArrowCursor : Qt::IBeamCursor); break;
    default: unsetCursor(); break;
    }
    const auto highlights = [](Zone part) { return part == Zone::Sender || part == Zone::Quote; };
    if (highlights(previous) || highlights(zone)) repaint();
    if (previous == Zone::Time || zone == Zone::Time) emit timeHoveredChanged();
}

void MessageRowItem::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    emit hoveredChanged();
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
    if (m_selectionMode && m_selectionSelectable && event->button() == Qt::LeftButton) {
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
        m_textPressed = fromMouse && !m_isRecalled && (zone == Zone::Body || zone == Zone::Link);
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
        if (boundingRect().contains(event->position())) emit rowSelectionToggled();
        return;
    }
    const bool textClick = m_textPressed && !m_textDragging && !m_textPressedTwice;
    endTextPress();
    if (textClick) emit textClicked();
    const QPointF position = event->position();
    const Zone zone = std::exchange(m_pressedZone, Zone::None);
    const QString link = std::exchange(m_pressedLink, QString());
    if (std::exchange(m_menuPressed, false)) {
        if (!m_isRecalled && m_parts.bubble.contains(position)) emit menuClicked(position.x(), position.y());
        return;
    }
    if (zone == Zone::None || zoneAt(position) != zone) return;
    if (zone == Zone::Avatar || zone == Zone::Sender) emit authorClicked();
    else if (zone == Zone::Quote && m_quoteOpens) emit quoteClicked();
    else if (zone == Zone::Link && link == linkAt(position)) emit linkClicked(link);
}

void MessageRowItem::mouseUngrabEvent() {
    endTextPress();
    m_pressedZone = Zone::None;
    m_menuPressed = false;
    m_selectionPressed = false;
}

void MessageRowItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (!qFuzzyCompare(1.0 + newGeometry.width(), 1.0 + oldGeometry.width())) {
        if (m_maxBubble <= 0.0) emit maxBubbleChanged();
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
}

void MessageRowItem::paintDate(QSGNode* parent, qreal dpr) const {
    if (m_dateText.isEmpty()) return;
    ScenePaint::addBox(parent, window(), m_parts.datePill,
                       {.fill = ThemeManager::s_instance->timestampColor(), .radius = qreal(ScenePaint::dp(10))}, dpr);
    const ScenePaint::TextLine line(m_dateText, smallFont());
    ScenePaint::addText(parent, window(), line, ScenePaint::centered(m_parts.datePill, QSizeF(line.width(), line.height())), Qt::white);
}

void MessageRowItem::paintContent(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (!m_senderLabel.isEmpty()) {
        ScenePaint::addText(parent, window(), ScenePaint::TextLine(m_senderLabel, smallFont(), m_parts.sender.width()),
                            m_parts.sender.topLeft(), m_zone == Zone::Sender ? theme->accentColor() : theme->secondaryTextColor());
    }
    const bool jumbo = m_jumboEmojiSize > 0;
    const bool clear = jumbo || m_bareBody;
    if (!m_bubbleHidden && (!clear || m_searchHit)) {
        const QColor fill = clear ? QColor(Qt::transparent) : (m_isMine ? theme->chatBubbleMine() : theme->chatBubbleTheir());
        ScenePaint::addBox(parent, window(), m_parts.bubble,
                           {.fill = fill, .radius = qreal(ScenePaint::dp(8)), .border = theme->accentColor(),
                            .borderWidth = m_searchHit ? 2.0 : 0.0, .squareTop = m_underMedia, .sliceSmall = true}, dpr);
    }
    if (!m_parts.quote.isEmpty()) {
        const QRectF& card = m_parts.quote;
        ScenePaint::addBox(parent, window(), card,
                           {.fill = m_zone == Zone::Quote ? theme->selectedColor() : theme->hoverColor(), .radius = 4.0}, dpr);
        ScenePaint::addBox(parent, window(), QRectF(card.x(), card.y(), 3.0, card.height()),
                           {.fill = theme->accentColor(), .radius = 1.5}, dpr);
        ScenePaint::addText(parent, window(),
                            ScenePaint::TextLine(m_quoteSender, smallFont(QFont::DemiBold), m_parts.quoteSender.width()),
                            m_parts.quoteSender.topLeft(), theme->textColor());
        m_quote.paint(parent, window(), m_parts.quoteText.topLeft(), theme->secondaryTextColor(), theme->uiLinkColor());
    }
    if (!m_bodyHidden && drawsText()) {
        m_body.paint(parent, window(), m_parts.text.topLeft(), m_isRecalled ? theme->secondaryTextColor() : theme->textColor(),
                     theme->uiLinkColor());
    }
    if (!m_footerHosted && !m_parts.footer.isEmpty())
        MessageFooterItem::paint(parent, window(), m_footer, m_footerMetrics, m_parts.footer);
}

void MessageRowItem::paintSelectionOverlay(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return;
    if (m_selectionMode && m_selected) {
        ScenePaint::addBox(parent, window(), boundingRect(), {.fill = theme->selectedColor()}, dpr);
    }
    if (m_selectionMode && m_selectionSelectable) {
        const int side = ScenePaint::dp(18);
        const qreal y = !m_parts.bubble.isEmpty() ? m_parts.bubble.center().y() - side / 2.0 : qRound((height() - side) / 2.0);
        ToggleItem::paintCheck(parent, window(), QRectF(ScenePaint::dp(6), y, side, side),
                               {.checked = m_selected, .enabled = true, .round = true}, dpr);
    }
}

QSGNode* MessageRowItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    auto* root = static_cast<RowNode*>(oldNode);
    if (!m_drawn || !window() || !ThemeManager::s_instance || width() <= 0.0) {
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
        root->fade = new QSGOpacityNode;
        if (m_framed) paintContent(root->fade, dpr);
        root->shift = new QSGTransformNode;
        root->shift->appendChildNode(root->fade);
        root->appendChildNode(root->shift);
        m_contentDirty = false;
    }
    const QMatrix4x4 moved = offset(m_shiftX, m_shiftY);
    if (root->shift->matrix() != moved) root->shift->setMatrix(moved);
    root->fade->setOpacity(partOpacity());
    return root;
}

}
