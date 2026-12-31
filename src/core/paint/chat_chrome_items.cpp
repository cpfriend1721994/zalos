#include "chat_chrome_items.h"

#include "button_item.h"
#include "scene_paint.h"
#include "typing_dots_item.h"
#include "platform/language.h"
#include "platform/theme_manager.h"

#include <QQuickWindow>
#include <QSGNode>
#include <QTimerEvent>

namespace Zalos::Core::Paint {

using Platform::L;
using Platform::ThemeManager;

namespace {

constexpr int kPillHeight = 22;
constexpr int kPillPadding = 14;
constexpr int kPillPopMs = 260;
constexpr int kPillDwellMs = 350;
constexpr qreal kPillPopFrom = 0.6;
constexpr int kTypingFadeMs = 180;
constexpr int kTypingLeft = 9;
constexpr int kTypingPadding = 20;
constexpr int kTypingGap = 5;
constexpr int kUnreadBarHeight = 28;
constexpr int kReplyBarHeight = 48;
constexpr int kReplyClose = 24;
constexpr int kReplyGap = 10;

QFont chromeSmall(QFont::Weight weight = QFont::Normal) {
    return ScenePaint::uiFont(ScenePaint::fontPx(12, 9), weight);
}

QFont chromeCaption() {
    return ScenePaint::uiFont(ScenePaint::fontPx(11, 8));
}

QFont typingFont() {
    QFont font = chromeCaption();
    font.setItalic(true);
    return font;
}

void addCentered(QSGNode* parent, QQuickWindow* window, const ScenePaint::TextLine& line, const QRectF& area, const QColor& ink) {
    ScenePaint::addText(parent, window, line, ScenePaint::centered(area, QSizeF(line.width(), line.height())), ink);
}

}

ReactionPillItem::ReactionPillItem(QQuickItem* parent) : PressableItem(parent) {
    setObjectName(QStringLiteral("reactionPill"));
}

void ReactionPillItem::componentComplete() {
    PressableItem::componentComplete();
    m_pop.jump(kPillPopFrom);
    run(m_pop, 1.0, kPillPopMs);
    setScale(m_pop.value());
}

void ReactionPillItem::setDetailsOpen(bool open) {
    if (m_detailsOpen == open) return;
    m_detailsOpen = open;
    stateChanged();
    emit detailsOpenChanged();
}

void ReactionPillItem::measure() {
    setImplicitSize(ScenePaint::TextLine(m_reaction, chromeSmall()).width() + kPillPadding, kPillHeight);
}

void ReactionPillItem::stateChanged() {
    if (!hovered() || m_detailsOpen) m_dwell.stop();
    else if (!m_dwell.isActive()) m_dwell.start(kPillDwellMs, this);
    repaintBack();
}

void ReactionPillItem::frame() {
    setScale(m_pop.value());
}

void ReactionPillItem::timerEvent(QTimerEvent* event) {
    if (event->timerId() != m_dwell.timerId()) {
        PressableItem::timerEvent(event);
        return;
    }
    m_dwell.stop();
    emit detailsRequested();
}

void ReactionPillItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    ScenePaint::addBox(parent, window(), boundingRect(),
                       {.fill = hovered() || m_detailsOpen ? theme->inputFillHoverColor() : theme->reactionSurfaceColor(),
                        .radius = kPillHeight / 2.0, .border = theme->borderColor(), .borderWidth = 1.0}, dpr);
}

void ReactionPillItem::paintFront(QSGNode* parent, qreal) const {
    addCentered(parent, window(), ScenePaint::TextLine(m_reaction, chromeSmall()), boundingRect(), ThemeManager::s_instance->textColor());
}

UnreadBarItem::UnreadBarItem(QQuickItem* parent) : PressableItem(parent) {
    setInert();
    followLanguage();
}

void UnreadBarItem::measure() {
    setImplicitHeight(ScenePaint::dp(kUnreadBarHeight));
}

void UnreadBarItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    QColor rule = theme->accentColor();
    rule.setAlphaF(rule.alphaF() * 0.35F);
    const QRectF area = boundingRect();
    ScenePaint::addBox(parent, window(), QRectF(0.0, ScenePaint::centered(area, QSizeF(0.0, 1.0)).y(), width(), 1.0), {.fill = rule}, dpr);
    const ScenePaint::TextLine line(L("Tin nhắn chưa đọc", "Unread messages"), chromeSmall(QFont::DemiBold));
    const QSizeF pill(line.width() + ScenePaint::dp(24), ScenePaint::dp(22));
    ScenePaint::addBox(parent, window(), QRectF(ScenePaint::centered(area, pill), pill),
                       {.fill = theme->accentTonalColor(), .radius = qreal(ScenePaint::dp(11))}, dpr);
    addCentered(parent, window(), line, area, theme->accentTonalTextColor());
}

TypingPillItem::TypingPillItem(QQuickItem* parent) : PressableItem(parent), m_dots(new TypingDotsItem(this)) {
    setInert();
    setObjectName(QStringLiteral("typingPill"));
    setOpacity(0.0);
    setVisible(false);
    followLanguage();
}

QString TypingPillItem::label() const {
    return m_status.isEmpty() ? L("Đang soạn tin...", "Typing...") : m_status;
}

void TypingPillItem::measure() {
    const ScenePaint::TextLine line(label(), typingFont());
    setImplicitSize(kTypingPadding + m_dots->implicitWidth() + kTypingGap + line.width(), ScenePaint::dp(kPillHeight));
    m_dots->setPosition(QPointF(kTypingLeft, ScenePaint::centered(boundingRect(), m_dots->size()).y()));
}

void TypingPillItem::setTyping(bool typing) {
    if (m_typing == typing) return;
    m_typing = typing;
    if (typing) setVisible(true);
    m_dots->setRunning(m_typing && m_animated);
    run(m_fade, typing ? 1.0 : 0.0, kTypingFadeMs);
    applyFade();
    emit typingChanged();
}

void TypingPillItem::setAnimated(bool animated) {
    if (m_animated == animated) return;
    m_animated = animated;
    m_dots->setRunning(m_typing && m_animated);
    emit animatedChanged();
}

void TypingPillItem::applyFade() {
    setOpacity(m_fade.value());
    if (!m_typing && m_fade.value() <= 0.0) setVisible(false);
}

void TypingPillItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    ScenePaint::addBox(parent, window(), boundingRect(),
                       {.fill = theme->surfaceColor(), .radius = qreal(ScenePaint::dp(11)), .border = theme->borderColor(), .borderWidth = 1.0}, dpr);
}

void TypingPillItem::paintFront(QSGNode* parent, qreal) const {
    const qreal left = kTypingLeft + m_dots->implicitWidth() + kTypingGap;
    const ScenePaint::TextLine line(label(), typingFont());
    ScenePaint::addText(parent, window(), line, QPointF(left, ScenePaint::centered(boundingRect(), QSizeF(0.0, line.height())).y()),
                        ThemeManager::s_instance->accentColor());
}

ReplyBarItem::ReplyBarItem(QQuickItem* parent) : PressableItem(parent), m_close(new IconButtonItem(this)) {
    m_close->setObjectName(QStringLiteral("replyBarClose"));
    m_close->setIconName(QStringLiteral("close"));
    m_close->setIconSize(14);
    connect(m_close, &PressableItem::clicked, this, &ReplyBarItem::cancelRequested);
    followLanguage();
}

void ReplyBarItem::measure() {
    setImplicitHeight(ScenePaint::dp(kReplyBarHeight));
    const qreal side = ScenePaint::dp(kReplyClose);
    m_close->setSize(QSizeF(side, side));
    m_close->setPosition(QPointF(width() - ScenePaint::dp(10) - side, ScenePaint::centered(boundingRect(), QSizeF(side, side)).y()));
    m_close->setTooltip(L("Hủy trả lời", "Cancel reply"));
    if (const auto* theme = ThemeManager::s_instance) m_close->setIconColor(theme->secondaryTextColor());
}

void ReplyBarItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    ScenePaint::addBox(parent, window(), boundingRect(), {.fill = theme->surfaceColor()}, dpr);
    const qreal inset = ScenePaint::dp(8);
    ScenePaint::addBox(parent, window(), QRectF(ScenePaint::dp(14), inset, ScenePaint::dp(3), height() - 2.0 * inset), {.fill = theme->accentColor()}, dpr);
}

void ReplyBarItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const qreal gap = ScenePaint::dp(kReplyGap);
    const QSizeF icon(ScenePaint::dp(16), ScenePaint::dp(16));
    const qreal iconLeft = ScenePaint::dp(14) + ScenePaint::dp(3) + gap;
    ScenePaint::addIcon(parent, window(), QStringLiteral("reply"), theme->accentColor(),
                        QRectF(QPointF(iconLeft, ScenePaint::centered(boundingRect(), icon).y()), icon), dpr);
    const qreal left = iconLeft + icon.width() + gap;
    const qreal room = qMax(0.0, m_close->x() - gap - left);
    const ScenePaint::TextLine title(L("Trả lời ", "Replying to ") + m_senderName, chromeSmall(QFont::DemiBold), room);
    const ScenePaint::TextLine quote(m_text, chromeSmall(), room);
    const qreal top = ScenePaint::centered(boundingRect(), QSizeF(0.0, title.height() + 1.0 + quote.height())).y();
    ScenePaint::addText(parent, window(), title, QPointF(left, top), theme->textColor());
    ScenePaint::addText(parent, window(), quote, QPointF(left, top + title.height() + 1.0), theme->secondaryTextColor());
}

}
