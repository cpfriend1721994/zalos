#include "message_row_item.h"

#include "avatar_item.h"
#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QHoverEvent>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QSGNode>
#include <QtMath>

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

MessageRowItem::MessageRowItem(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    if (auto* theme = ThemeManager::s_instance) {
        connect(theme, &ThemeManager::uiScaleChanged, this, &MessageRowItem::refresh);
        connect(theme, &ThemeManager::systemFontFamilyChanged, this, &MessageRowItem::refresh);
        connect(theme, &ThemeManager::themeColorsChanged, this, &MessageRowItem::refresh);
    }
}

bool MessageRowItem::longBody() const {
    return m_text.size() > kLongBody;
}

void MessageRowItem::componentComplete() {
    QQuickItem::componentComplete();
    refresh();
}

void MessageRowItem::repaint() {
    m_contentDirty = true;
    update();
}

void MessageRowItem::move(qreal& field, qreal value, void (MessageRowItem::*changed)()) {
    if (qFuzzyCompare(1.0 + field, 1.0 + value)) return;
    field = value;
    placeAvatar();
    update();
    emit (this->*changed)();
}

void MessageRowItem::refresh() {
    if (!isComponentComplete() || (!m_drawn && !m_wasDrawn)) return;
    m_wasDrawn = m_drawn;
    setAcceptHoverEvents(m_drawn);
    setAcceptedMouseButtons(m_drawn ? Qt::LeftButton | Qt::RightButton : Qt::NoButton);
    const qreal oldHeight = m_parts.height;
    if (m_drawn) {
        prepareText();
        m_parts = arrange();
    } else {
        setZone(Zone::None);
        m_body.clear();
        m_quote.clear();
        m_parts = Parts();
    }
    placeAvatar();
    repaint();
    emit layoutChanged();
    if (!qFuzzyCompare(1.0 + oldHeight, 1.0 + m_parts.height)) emit contentHeightChanged();
}

void MessageRowItem::prepareText() {
    const int bodyPx = !m_isRecalled && m_jumboEmojiSize > 0 ? m_jumboEmojiSize : ScenePaint::fontPx(14, 11);
    QFont font = ScenePaint::uiFont(bodyPx);
    font.setItalic(m_isRecalled);
    if (!m_isRecalled && m_hasRichMarkup) {
        const auto* theme = ThemeManager::s_instance;
        const QString link = theme ? theme->uiLinkColorHex() : QStringLiteral("#0068ff");
        m_body.setRich(QStringLiteral("<style>a{color:%1;text-decoration:none}</style>").arg(link) + m_richText, font);
    } else {
        m_body.setPlain(m_isRecalled ? m_recallText : m_text, font);
    }
    if (m_quoteShown) m_quote.setPlain(m_quoteDisplayText, smallFont(), kQuoteLines);
    else m_quote.clear();
}

MessageRowItem::Parts MessageRowItem::arrange() {
    Parts parts;
    const bool jumbo = m_jumboEmojiSize > 0;
    const int padX = ScenePaint::dp(jumbo ? 4 : 12);
    const int padY = ScenePaint::dp(jumbo ? 2 : 8);
    const int spareX = ScenePaint::dp(jumbo ? 8 : 24);
    const int spareY = ScenePaint::dp(jumbo ? 4 : 16);
    const qreal innerMax = m_maxBubble - ScenePaint::dp(24);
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
    const qreal top = y;
    if (!m_authorRight && m_firstInGroup) parts.avatar = QRectF(ScenePaint::dp(16), top, avatarSide, avatarSide);
    if (!m_senderLabel.isEmpty()) {
        const qreal widest = qMin(m_maxBubble, qMax<qreal>(ScenePaint::dp(120), width() * 0.7));
        const ScenePaint::TextLine line(m_senderLabel, smallFont(), widest);
        parts.sender = QRectF(columnLeft, y, line.width(), line.height());
        y += line.height() + kPartSpacing;
    }
    parts.actionsTop = y + 2.0;

    const qreal textNatural = qMin(m_body.naturalWidth(), innerMax);
    qreal inner = textNatural;
    qreal quoteSenderHeight = 0.0;
    if (m_quoteShown) {
        const ScenePaint::TextLine sender(m_quoteSender, smallFont(QFont::DemiBold));
        quoteSenderHeight = sender.height();
        const qreal wanted = qMin(qMax(sender.naturalWidth(), m_quote.naturalWidth()) + 18.0, innerMax);
        inner = qMax(inner, qMax(wanted, qMin<qreal>(kQuoteMinWidth, innerMax)));
    }
    const qreal bubbleWidth = qRound(qMin(inner + spareX, m_maxBubble));
    inner = bubbleWidth - spareX;
    m_body.fit(qMin(textNatural, inner));
    const qreal bubbleLeft = place(bubbleWidth);
    qreal bodyTop = y + padY;
    if (m_quoteShown) {
        m_quote.fit(qMax<qreal>(0.0, inner - 18.0));
        const qreal quoteHeight = quoteSenderHeight + 1.0 + m_quote.height() + 10.0;
        parts.quote = QRectF(bubbleLeft + padX, bodyTop, inner, quoteHeight);
        parts.quoteSender = QRectF(parts.quote.x() + 10.0, parts.quote.y() + 5.0, qMax<qreal>(0.0, inner - 18.0), quoteSenderHeight);
        parts.quoteText = QRectF(parts.quoteSender.x(), parts.quoteSender.bottom() + 1.0, parts.quoteSender.width(), m_quote.height());
        bodyTop += quoteHeight + ScenePaint::dp(4);
    }
    parts.text = QRectF(bubbleLeft + padX, bodyTop, qMin(textNatural, inner), m_body.height());
    parts.bubble = QRectF(bubbleLeft, y, bubbleWidth, bodyTop - y - padY + m_body.height() + spareY);
    y = parts.bubble.bottom();
    if (!m_reaction.isEmpty()) y += 12.0;
    m_footerMetrics = {};
    if (m_lastInGroup || m_showStatus) {
        m_footerMetrics = MessageFooterItem::measure(m_footer);
        const QSizeF size = m_footerMetrics.size;
        parts.footer = QRectF(place(size.width()), y + kPartSpacing, size.width(), size.height());
        y = parts.footer.bottom();
    }
    parts.height = m_authorRight ? y : qMax(y, top + avatarSide);
    return parts;
}

void MessageRowItem::placeAvatar() {
    if (m_parts.avatar.isEmpty()) {
        delete m_avatar;
        m_avatar = nullptr;
        return;
    }
    if (!m_avatar) {
        m_avatar = new AvatarItem(this);
        m_avatar->setAvatarSize(kAvatarSize);
        m_avatar->setShowStatusDot(false);
    }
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

void MessageRowItem::trackHover(const QPointF& position) {
    setZone(zoneAt(position - QPointF(m_shiftX, m_shiftY)));
}

void MessageRowItem::hoverEnterEvent(QHoverEvent* event) {
    trackHover(event->position());
    event->ignore();
}

void MessageRowItem::hoverMoveEvent(QHoverEvent* event) {
    trackHover(event->position());
    event->ignore();
}

void MessageRowItem::hoverLeaveEvent(QHoverEvent* event) {
    setZone(Zone::None);
    event->ignore();
}

void MessageRowItem::mousePressEvent(QMouseEvent* event) {
    m_pressedZone = Zone::None;
    m_menuPressed = event->button() == Qt::RightButton && m_parts.bubble.contains(event->position());
    if (event->button() == Qt::LeftButton) {
        const Zone zone = zoneAt(event->position());
        if (zone != Zone::Body && zone != Zone::Time) m_pressedZone = zone;
        m_pressedLink = zone == Zone::Link ? linkAt(event->position()) : QString();
    }
    event->setAccepted(m_menuPressed || m_pressedZone != Zone::None);
}

void MessageRowItem::mouseReleaseEvent(QMouseEvent* event) {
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
    m_pressedZone = Zone::None;
    m_menuPressed = false;
}

void MessageRowItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (!qFuzzyCompare(1.0 + newGeometry.width(), 1.0 + oldGeometry.width())) refresh();
}

void MessageRowItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged && !value.boolValue) setZone(Zone::None);
    if (change == ItemDevicePixelRatioHasChanged || change == ItemSceneChange) repaint();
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
    if (!jumbo || m_searchHit) {
        const QColor fill = jumbo ? QColor(Qt::transparent) : (m_isMine ? theme->chatBubbleMine() : theme->chatBubbleTheir());
        ScenePaint::addBox(parent, window(), m_parts.bubble,
                           {.fill = fill, .radius = qreal(ScenePaint::dp(8)), .border = theme->accentColor(),
                            .borderWidth = m_searchHit ? 2.0 : 0.0}, dpr);
    }
    if (m_quoteShown) {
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
    if (!m_bodyHidden) {
        m_body.paint(parent, window(), m_parts.text.topLeft(), m_isRecalled ? theme->secondaryTextColor() : theme->textColor(),
                     theme->uiLinkColor());
    }
    if (!m_footerHosted && !m_parts.footer.isEmpty())
        MessageFooterItem::paint(parent, window(), m_footer, m_footerMetrics, m_parts.footer);
}

QSGNode* MessageRowItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    auto* root = static_cast<RowNode*>(oldNode);
    if (!m_drawn || !window() || !ThemeManager::s_instance || width() <= 0.0) {
        delete root;
        m_contentDirty = true;
        return nullptr;
    }
    if (!root || m_contentDirty) {
        delete root;
        root = new RowNode;
        const qreal dpr = ScenePaint::pixelRatio(this);
        paintDate(root, dpr);
        root->fade = new QSGOpacityNode;
        paintContent(root->fade, dpr);
        root->shift = new QSGTransformNode;
        root->shift->appendChildNode(root->fade);
        root->appendChildNode(root->shift);
        m_contentDirty = false;
    }
    const QMatrix4x4 moved = offset(m_shiftX, m_shiftY);
    if (root->shift->matrix() != moved) root->shift->setMatrix(moved);
    root->fade->setOpacity(m_contentOpacity);
    return root;
}

}
