#include "tile_row_item.h"

#include "icon_item.h"
#include "scene_paint.h"
#include "platform/input_activity.h"
#include "platform/text_utils.h"
#include "platform/theme_manager.h"

#include <QFontMetricsF>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QStyleHints>
#include <QTimerEvent>
#include <QtMath>

namespace Zalos::Core::Paint {

using Platform::InputActivity;
using Platform::ThemeManager;

namespace {

constexpr int kTileRowRadius = 10;
constexpr int kTileGap = 12;
constexpr int kCardInset = 10;
constexpr int kCardTile = 42;
constexpr int kCardLineGap = 3;
constexpr int kCardDetailGap = 8;
constexpr int kFileWidth = 40;
constexpr int kFileHeight = 48;
constexpr int kCompactRadius = 6;
constexpr int kCompactInset = 4;
constexpr int kTileCompactGap = 8;
constexpr int kCompactTile = 32;
constexpr int kCompactIcon = 16;
constexpr int kCompactLinkBand = 44;
constexpr int kInset = 12;
constexpr int kTile = 48;
constexpr int kLineGap = 2;
constexpr int kTextRight = 26;
constexpr int kTimeGap = 8;
constexpr int kTimeTop = 14;
constexpr int kDot = 8;
constexpr int kDotInset = 14;
constexpr int kTileIcon = 20;
constexpr int kBankIcon = 22;
constexpr int kPlayMark = 22;
constexpr int kPlayArrow = 12;

QFont detailFont() {
    return ScenePaint::textFont(TextRole::Caption);
}

QFont tinyFont(QFont::Weight weight = QFont::Normal) {
    return ScenePaint::textFont(TextRole::Badge, weight);
}

QSizeF square(int px) {
    const qreal side = ScenePaint::dp(px);
    return {side, side};
}

}

TileRowItem::TileRowItem(QQuickItem* parent) : PressableItem(parent) {}

QFont TileRowItem::headlineFont() const {
    return ScenePaint::textFont(m_compact ? TextRole::Compact : TextRole::Body, m_card || !m_seen ? QFont::DemiBold : QFont::Normal);
}

QString TileRowItem::tileIcon() const {
    if (!m_card) return m_icon;
    if (isFile() || m_pictureShown) return {};
    if (m_itemType == QLatin1String("map")) return QStringLiteral("map_google");
    if (m_itemType == QLatin1String("voice")) return QStringLiteral("mic");
    if (m_itemType == QLatin1String("link") || m_itemType == QLatin1String("video") || isBank()) return m_itemType;
    return QStringLiteral("image");
}

QColor TileRowItem::fileColor() const {
    const auto* text = Platform::TextUtils::s_instance;
    return text ? QColor(text->fileTypeColor(m_fileExt)) : QColor();
}

QString TileRowItem::tileText() const {
    if (!isFile()) return {};
    return m_fileExt.isEmpty() ? QStringLiteral("FILE") : m_fileExt.toUpper().left(4);
}

void TileRowItem::setCard(bool card) {
    if (m_card == card) return;
    setAcceptedMouseButtons(card ? Qt::LeftButton | Qt::RightButton : Qt::LeftButton);
    assign(m_card, card, &TileRowItem::cardChanged);
}

TileRowItem::Parts TileRowItem::compactParts() const {
    Parts parts;
    const qreal band = isFile() ? height() : qMin<qreal>(height(), ScenePaint::dp(kCompactLinkBand));
    const QRectF area(0.0, height() - band, width(), band);
    const QSizeF tile = square(isFile() ? kCompactTile : kCompactIcon);
    parts.tile = QRectF(QPointF(ScenePaint::dp(kCompactInset), ScenePaint::centered(area, tile).y()), tile);
    const qreal left = parts.tile.right() + ScenePaint::dp(kTileCompactGap);
    const qreal room = qMax(0.0, width() - ScenePaint::dp(kCompactInset) - left);
    const qreal big = ScenePaint::lineHeight(headlineFont());
    const qreal small = m_detail.isEmpty() ? 0.0 : ScenePaint::lineHeight(detailFont());
    const qreal gap = m_detail.isEmpty() ? 0.0 : 1.0;
    const qreal top = ScenePaint::centered(area, QSizeF(0.0, big + gap + small)).y();
    parts.headline = QRectF(left, top, room, big);
    parts.detail = QRectF(left, top + big + gap, room, small);
    return parts;
}

void TileRowItem::measure() {
    if (m_compact) {
        m_parts = compactParts();
        placePlayMark();
        return;
    }
    Parts parts;
    const QSizeF tile = !m_card  ? square(kTile)
                      : isFile() ? QSizeF(ScenePaint::dp(kFileWidth), ScenePaint::dp(kFileHeight))
                                 : square(kCardTile);
    parts.tile = QRectF(QPointF(ScenePaint::dp(m_card ? kCardInset : kInset), ScenePaint::centered(boundingRect(), tile).y()), tile);
    const qreal left = parts.tile.right() + ScenePaint::dp(kTileGap);
    qreal right = width() - ScenePaint::dp(m_card ? kCardInset : kTextRight);
    if (!m_card && !m_timeText.isEmpty()) {
        const ScenePaint::TextLine time(m_timeText, tinyFont());
        parts.time = QRectF(width() - ScenePaint::dp(kInset) - time.width(), ScenePaint::dp(kTimeTop), time.width(), time.height());
        right = parts.time.left() - ScenePaint::dp(kTimeGap);
    }
    right = qMax(left, right);

    const qreal gap = m_card ? kCardLineGap : ScenePaint::dp(kLineGap);
    const qreal small = ScenePaint::lineHeight(detailFont());
    const qreal big = ScenePaint::lineHeight(headlineFont());
    const qreal total = big + gap + small + (m_card ? 0.0 : small + gap);
    qreal top = ScenePaint::centered(boundingRect(), QSizeF(0.0, total)).y();
    if (!m_card) {
        parts.overline = QRectF(left, top, right - left, small);
        top += small + gap;
    }
    parts.headline = QRectF(left, top, right - left, big);
    top += big + gap;
    parts.detail = QRectF(left, top, right - left, small);
    if (m_card && !m_timeText.isEmpty()) {
        parts.time = QRectF(left, top, qMin(right - left, ScenePaint::TextLine(m_timeText, detailFont()).width()), small);
        parts.detail.setLeft(qMin(right, parts.time.right() + kCardDetailGap));
    }
    if (!m_seen) {
        const QSizeF dot = square(kDot);
        const qreal inset = ScenePaint::dp(kDotInset);
        parts.dot = QRectF(QPointF(width() - inset - dot.width(), height() - inset - dot.height()), dot);
    }
    m_parts = parts;
    placePlayMark();
}

void TileRowItem::placePlayMark() {
    const bool wanted = m_card && m_itemType == QLatin1String("video");
    if (wanted && !m_playMark) {
        m_playMark = new IconItem(this);
        m_playMark->setZ(1.0);
        m_playMark->setName(QStringLiteral("dot"));
        m_playMark->setColor(QColor(0, 0, 0, 0x99));
        m_playMark->setIconSize(kPlayMark);
        m_playArrow = new IconItem(m_playMark);
        m_playArrow->setName(QStringLiteral("play"));
        m_playArrow->setColor(Qt::white);
        m_playArrow->setIconSize(kPlayArrow);
    }
    if (!m_playMark) return;
    m_playMark->setVisible(wanted);
    m_playMark->setPosition(ScenePaint::centered(m_parts.tile, square(kPlayMark)));
    m_playArrow->setPosition(ScenePaint::centered(QRectF(QPointF(0.0, 0.0), square(kPlayMark)), square(kPlayArrow)));
}

void TileRowItem::mousePressEvent(QMouseEvent* event) {
    m_held = false;
    m_pointer = event->position();
    if (m_card) m_holdTimer.start(QGuiApplication::styleHints()->mousePressAndHoldInterval(), this);
    PressableItem::mousePressEvent(event);
}

void TileRowItem::mouseMoveEvent(QMouseEvent* event) {
    m_pointer = event->position();
}

void TileRowItem::mouseReleaseEvent(QMouseEvent* event) {
    m_holdTimer.stop();
    const bool menu = event->button() == Qt::RightButton;
    const bool pick = m_card && event->modifiers().testFlag(Qt::ControlModifier);
    if (!m_held && !menu && !pick) {
        PressableItem::mouseReleaseEvent(event);
        return;
    }
    const QPointF position = event->position();
    const bool inside = pressed() && !m_held && contains(position);
    mouseUngrabEvent();
    if (!inside) return;
    if (menu) emit menuRequested(position.x(), position.y());
    else emit pickRequested();
}

void TileRowItem::timerEvent(QTimerEvent* event) {
    if (event->timerId() != m_holdTimer.timerId()) {
        PressableItem::timerEvent(event);
        return;
    }
    m_holdTimer.stop();
    const auto* input = InputActivity::s_instance;
    if (!pressed() || !contains(m_pointer) || !input || !input->touchActive()) return;
    m_held = true;
    emit menuRequested(m_pointer.x(), m_pointer.y());
}

void TileRowItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const bool lit = hovered() || m_highlighted;
    const qreal radius = ScenePaint::dp(m_compact ? kCompactRadius : kTileRowRadius);
    if (m_card) {
        const QColor fill = m_picked ? theme->accentTonalColor() : lit ? theme->hoverColor() : theme->surfaceColor();
        ScenePaint::addBox(parent, window(), boundingRect(),
                           {.fill = fill, .radius = radius, .border = theme->borderColor(), .borderWidth = 1.0}, dpr);
    } else if (lit) {
        ScenePaint::addBox(parent, window(), boundingRect(), {.fill = theme->hoverColor(), .radius = radius}, dpr);
    }
}

void TileRowItem::paintTile(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (isFile()) {
        ScenePaint::addBox(parent, window(), m_parts.tile, {.fill = fileColor(), .radius = qreal(ScenePaint::dp(m_compact ? 4 : 6))}, dpr);
        const ScenePaint::TextLine line(tileText(), tinyFont(QFont::DemiBold), m_parts.tile.width() - ScenePaint::dp(4));
        ScenePaint::addCenteredText(parent, window(), line, m_parts.tile, Qt::white);
        return;
    }
    if (m_compact) {
        ScenePaint::addIcon(parent, window(), tileIcon(), theme->iconColor(), m_parts.tile, dpr);
        return;
    }
    if (!isBank()) {
        const qreal radius = m_card ? ScenePaint::dp(8) : m_parts.tile.width() / 2.0;
        ScenePaint::addBox(parent, window(), m_parts.tile, {.fill = m_card ? theme->hoverColor() : theme->accentTonalColor(), .radius = radius}, dpr);
    }
    const QSizeF icon = square(isBank() ? kBankIcon : kTileIcon);
    ScenePaint::addIcon(parent, window(), tileIcon(), m_card && !isBank() ? theme->uiLinkColor() : theme->accentTonalTextColor(),
                        QRectF(ScenePaint::centered(m_parts.tile, icon), icon), dpr);
}

void TileRowItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const auto write = [this, parent](const QString& text, const QFont& font, const QRectF& area, const QColor& color,
                                      Qt::TextElideMode elide = Qt::ElideRight) {
        if (text.isEmpty() || area.width() <= 0.0) return;
        ScenePaint::addText(parent, window(), ScenePaint::TextLine(text, font, area.width(), elide), area.topLeft(), color);
    };
    paintTile(parent, dpr);
    const QColor muted = theme->secondaryTextColor();
    if (!m_overline.isEmpty()) write(m_overline, detailFont(), m_parts.overline, muted);
    if (!m_headline.isEmpty()) write(m_headline, headlineFont(), m_parts.headline, m_compact && !isFile() ? theme->uiLinkColor() : theme->textColor(),
          m_card || isFile() ? Qt::ElideMiddle : Qt::ElideRight);
    if (!m_detail.isEmpty()) write(m_detail, detailFont(), m_parts.detail, muted);
    if (!m_timeText.isEmpty()) write(m_timeText, m_card ? detailFont() : tinyFont(), m_parts.time, muted);
    if (!m_parts.dot.isEmpty()) {
        ScenePaint::addBox(parent, window(), m_parts.dot, {.fill = theme->accentColor(), .radius = m_parts.dot.width() / 2.0}, dpr);
    }
}

}
