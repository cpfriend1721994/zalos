#include "conversation_row_item.h"

#include "avatar_item.h"
#include "badge_item.h"
#include "scene_paint.h"
#include "platform/language.h"
#include "platform/text_utils.h"
#include "platform/theme_manager.h"

#include <QFontMetricsF>
#include <QGuiApplication>
#include <QHoverEvent>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QStyleHints>
#include <QQuickWindow>
#include <QSGNode>
#include <QtMath>

#include <algorithm>
#include <memory>
#include <utility>

namespace Zalos::Core::Paint {

using Platform::L;
using Platform::ThemeManager;

namespace {

constexpr int kConversationSideMargin = 12;
constexpr int kConversationColumnSpacing = 12;
constexpr int kTitleSpacing = 5;
constexpr int kLineSpacing = 2;
constexpr int kLayerFadeMs = 130;
constexpr int kBadgePopMs = 180;
constexpr int kConversationSwipeMs = 160;
constexpr double kRelativeSpanMs = 604800000.0;

struct FillLayer {
    QSGOpacityNode* fade{nullptr};
    QSGNode* fill{nullptr};
    QColor base;
    QRectF rect;
};

struct ConversationRowNode : QSGTransformNode {
    std::array<FillLayer, 3> layers{};
    QSGNode* content{nullptr};
    QSGTransformNode* badge{nullptr};
};

}

ConversationRowItem::ConversationRowItem(QQuickItem* parent) : DrawnItem(parent), m_avatar(new AvatarItem(this)) {
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    setCursor(Qt::PointingHandCursor);
    followLanguage();
}

void ConversationRowItem::setNow(double now) {
    if (m_now == now) return;
    m_now = now;
    if (ready() && m_initialNow - m_data.lastTs < kRelativeSpanMs) {
        const QString shown = m_timeText;
        describe();
        if (m_timeText != shown) repaint();
    }
    emit nowChanged();
}

QString ConversationRowItem::subtitleNow() const {
    if (m_data.isHidden) return L("Trò chuyện ẩn", "Hidden conversation");
    if (m_data.isTyping && !m_data.typingName.isEmpty()) return L("%1 đang soạn tin...", "%1 is typing...").arg(m_data.typingName);
    if (m_data.isTyping) return L("Đang soạn tin...", "Typing...");
    if (m_contentHidden && !m_hovered) return L("Nội dung đang được ẩn", "Content hidden");
    if (!m_data.previewText.isEmpty()) return m_data.previewText;
    if (m_data.isGroup && m_data.memberCount > 0) return QString::number(m_data.memberCount) + L(" thành viên", " members");
    if (!m_data.isGroup && m_data.isOnline) return L("Đang hoạt động", "Active now");
    return L("Chưa có tin nhắn", "No messages yet");
}

QColor ConversationRowItem::subtitleInk() const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return m_subtitleColor;
    if (m_data.isTyping) return theme->uiLinkColor();
    if (m_data.hasDraft && !m_current) return theme->dangerTextColor();
    if (!m_data.hasLastMessage && m_data.isOnline) return theme->successTextColor();
    return m_data.unreadCount > 0 ? theme->textColor() : theme->secondaryTextColor();
}

void ConversationRowItem::describe() {
    const bool selected = m_selectionMode ? m_picked : m_current;
    if (std::exchange(m_selected, selected) != selected) {
        emit selectedChanged();
        retargetLayers();
    }
    const QString title = !m_data.name.isEmpty() ? m_data.name
                          : m_data.isGroup         ? L("Nhóm chưa đặt tên", "Unnamed group")
                                            : L("Người dùng Zalo", "Zalo user");
    const bool ticks = m_initialNow - m_data.lastTs < kRelativeSpanMs;
    const auto* text = Platform::TextUtils::s_instance;
    const QString time = text ? text->relativeTime(m_data.lastTs, m_data.timestamp, ticks ? m_now : m_initialNow, Platform::Language::instance().english())
                              : m_data.timestamp;
    const QString subtitle = subtitleNow();
    const bool showPrefix = !m_data.isHidden && !m_data.isTyping && !(m_contentHidden && !m_hovered)
                            && !(m_data.hasDraft && !m_current) && !m_data.previewPrefix.isEmpty()
                            && subtitle.startsWith(m_data.previewPrefix);
    const QString prefix = showPrefix ? m_data.previewPrefix : QString();
    const QColor ink = subtitleInk();
    if (m_title == title && m_timeText == time && m_subtitle == subtitle && m_subtitlePrefix == prefix && m_subtitleColor == ink) return;
    m_title = title;
    m_timeText = time;
    m_subtitle = subtitle;
    m_subtitlePrefix = prefix;
    m_subtitleColor = ink;
    emit textsChanged();
}

void ConversationRowItem::measure() {
    describe();
    m_avatar->setAvatarSize(m_shortWindow ? 40 : 48);
    m_avatar->setName(m_data.name);
    m_avatar->setColorKey(m_data.id);
    m_avatar->setIsVerified(m_data.isOfficial);
    m_avatar->setShowStatusDot(!m_data.isGroup && !m_data.isOfficial);
    m_avatar->setIsOnline(m_data.isOnline);
    m_avatar->setPeople(m_data.avatarUrl, m_data.isGroup, m_data.memberCount, m_data.memberAvatars);
    placeAvatar();
}

void ConversationRowItem::repaint() {
    m_contentDirty = true;
    update();
}

void ConversationRowItem::placeAvatar() {
    const qreal left = kConversationSideMargin + (m_selectionMode ? ScenePaint::dp(20) + kConversationColumnSpacing : 0);
    const int side = m_avatar->scaledSize();
    m_avatar->setPosition(QPointF(left + m_swipeX, qRound((height() - side) / 2.0)));
}

void ConversationRowItem::setRowData(const Models::ConversationRowData& data) {
    if (m_data == data) return;
    const bool arrived = m_data.unreadCount == 0 && data.unreadCount > 0;
    const bool pinnedChanged = m_data.isPinned != data.isPinned;
    m_data = data;
    refresh();
    emit rowChanged();
    if (pinnedChanged) retargetLayers();
    if (!arrived || m_reusing) return;
    m_badgePop.jump(0.0);
    run(m_badgePop, 1.0, kBadgePopMs);
}

void ConversationRowItem::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    emit hoveredChanged();
    if (m_contentHidden) refresh();
    retargetLayers();
}

void ConversationRowItem::setReusing(bool reusing) {
    if (m_reusing == reusing) return;
    m_reusing = reusing;
    if (reusing) m_badgePop.jump(1.0);
    emit reusingChanged();
}

void ConversationRowItem::setSwipeX(qreal x) {
    run(m_swipe, x, m_reusing || m_dragging ? 0 : kConversationSwipeMs);
    applySwipe(m_swipe.value());
}

void ConversationRowItem::applySwipe(qreal x) {
    if (qFuzzyCompare(1.0 + m_swipeX, 1.0 + x)) return;
    m_swipeX = x;
    placeAvatar();
    emit swipeXChanged();
    update();
}

void ConversationRowItem::setSwipeRevealWidth(qreal width) {
    if (qFuzzyCompare(1.0 + m_swipeReveal, 1.0 + width)) return;
    m_swipeReveal = width;
    emit swipeRevealWidthChanged();
}

void ConversationRowItem::frame() {
    applySwipe(m_swipe.value());
    update();
}

bool ConversationRowItem::contains(const QPointF& point) const {
    return boundingRect().translated(m_swipeX, 0.0).contains(point);
}

void ConversationRowItem::hoverEnterEvent(QHoverEvent* event) {
    setHovered(true);
    event->accept();
}

void ConversationRowItem::hoverLeaveEvent(QHoverEvent* event) {
    setHovered(false);
    event->accept();
}

void ConversationRowItem::mousePressEvent(QMouseEvent* event) {
    m_pointerDown = true;
    m_dragging = false;
    m_touchPress = event->pointingDevice() && event->pointingDevice()->type() == QInputDevice::DeviceType::TouchScreen;
    m_pressPoint = event->scenePosition();
}

void ConversationRowItem::mouseMoveEvent(QMouseEvent* event) {
    if (!m_pointerDown || !m_touchPress || m_selectionMode) return;
    const QPointF moved = event->scenePosition() - m_pressPoint;
    if (!m_dragging) {
        if (qAbs(moved.x()) < QGuiApplication::styleHints()->startDragDistance() || qAbs(moved.x()) <= qAbs(moved.y())) return;
        m_dragging = true;
        m_swipeBase = m_swipeX;
        setKeepMouseGrab(true);
        setKeepTouchGrab(true);
    }
    setSwipeX(qBound(-m_swipeReveal, m_swipeBase + moved.x(), 0.0));
}

void ConversationRowItem::mouseReleaseEvent(QMouseEvent* event) {
    if (!m_pointerDown) return;
    const bool dragged = m_dragging;
    cancelPointer();
    const QPointF position = event->position();
    if (dragged || !contains(position)) return;
    if (event->button() == Qt::RightButton) {
        emit contextMenuRequested(position.x() - m_swipeX, position.y());
        return;
    }
    if (m_swipeX < 0.0) {
        setSwipeX(0.0);
        return;
    }
    emit primaryClicked(int(event->modifiers()));
}

void ConversationRowItem::mouseDoubleClickEvent(QMouseEvent*) {
    m_pointerDown = true;
}

void ConversationRowItem::mouseUngrabEvent() {
    cancelPointer();
}

void ConversationRowItem::cancelPointer() {
    m_pointerDown = false;
    if (!m_dragging) return;
    m_dragging = false;
    setKeepMouseGrab(false);
    setKeepTouchGrab(false);
    settleSwipe();
}

void ConversationRowItem::settleSwipe() {
    setSwipeX(m_swipeX < -m_swipeReveal / 2.0 ? -m_swipeReveal : 0.0);
}

void ConversationRowItem::itemChange(ItemChange change, const ItemChangeData& value) {
    DrawnItem::itemChange(change, value);
    if (change != ItemVisibleHasChanged || value.boolValue) return;
    setHovered(false);
    cancelPointer();
}

bool ConversationRowItem::layerWanted(Layer layer) const {
    switch (layer) {
    case PinnedLayer: return m_data.isPinned && !m_selected;
    case HoverLayer: return m_hovered && !m_selected;
    case SelectedLayer: return m_selected;
    default: return false;
    }
}

QColor ConversationRowItem::layerColor(Layer layer) const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return Qt::transparent;
    switch (layer) {
    case PinnedLayer: return theme->pinnedColor();
    case HoverLayer: return m_data.isPinned ? theme->pinnedHoverColor() : theme->hoverColor();
    default: return theme->selectedColor();
    }
}

void ConversationRowItem::retargetLayers() {
    for (int i = 0; i < LayerCount; ++i) run(m_layers[size_t(i)], layerWanted(Layer(i)) ? 1.0 : 0.0, m_reusing ? 0 : kLayerFadeMs);
    update();
}

bool ConversationRowItem::animating() const {
    return m_badgePop.running() || m_swipe.running() || std::any_of(m_layers.cbegin(), m_layers.cend(), [](const Tween& layer) { return layer.running(); });
}

qreal ConversationRowItem::badgeScale() const {
    return qMax(0.01, m_badgePop.value());
}

QFont ConversationRowItem::titleFont() const {
    return ScenePaint::textFont(TextRole::Body, m_data.unreadCount > 0 ? QFont::DemiBold : QFont::Medium);
}

QFont ConversationRowItem::timeFont() const {
    return ScenePaint::textFont(TextRole::Caption);
}

QFont ConversationRowItem::subtitleFont() const {
    QFont font = ScenePaint::textFont(TextRole::Compact);
    font.setItalic(m_data.isTyping);
    return font;
}

QColor ConversationRowItem::tagFill() const {
    const QColor chosen = m_data.tagColor.isEmpty() ? QColor() : QColor::fromString(m_data.tagColor);
    if (chosen.isValid()) return chosen;
    return ThemeManager::s_instance ? ThemeManager::s_instance->accentColor() : QColor(Qt::blue);
}

ConversationRowItem::Parts ConversationRowItem::layoutParts() const {
    Parts parts;
    const int titleHeight = ScenePaint::dp(20);
    const int subtitleHeight = ScenePaint::dp(20);
    const int gap = ScenePaint::dp(6);
    const auto middle = [](qreal top, qreal available, qreal size) { return top + qRound((available - size) / 2.0); };

    qreal left = kConversationSideMargin;
    if (m_selectionMode) {
        const int mark = ScenePaint::dp(20);
        parts.pickMark = QRectF(left, middle(0.0, height(), mark), mark, mark);
        left += mark + kConversationColumnSpacing;
    }
    const int avatarSide = m_avatar->scaledSize();
    parts.avatar = QRectF(left, middle(0.0, height(), avatarSide), avatarSide, avatarSide);
    left += avatarSide + kConversationColumnSpacing;
    const qreal right = qMax(left, width() - kConversationSideMargin);
    const qreal titleTop = middle(0.0, height(), titleHeight + kLineSpacing + subtitleHeight);
    const qreal subtitleTop = titleTop + titleHeight + kLineSpacing;

    qreal titleRight = right;
    if (!m_timeText.isEmpty()) {
        const ScenePaint::TextLine time(m_timeText, timeFont());
        parts.time = QRectF(right - time.width(), middle(titleTop, titleHeight, time.height()), time.width(), time.height());
        titleRight = parts.time.left() - kTitleSpacing;
    }
    const qreal titleLineHeight = ScenePaint::lineHeight(titleFont());
    parts.title = QRectF(left, middle(titleTop, titleHeight, titleLineHeight), qMax(0.0, titleRight - left), titleLineHeight);

    qreal edge = right;
    const auto takeBox = [&](qreal boxWidth, qreal boxHeight) {
        edge -= boxWidth;
        const QRectF box(edge, middle(subtitleTop, subtitleHeight, boxHeight), boxWidth, boxHeight);
        edge -= gap;
        return box;
    };
    if (m_data.unreadCount > 0) {
        const QSizeF badge = BadgeItem::sizeFor(m_data.unreadCount, 20.0, 5.0, ScenePaint::textFont(TextRole::Caption, QFont::DemiBold));
        parts.unreadBadge = takeBox(badge.width(), badge.height());
        if (m_data.hasUnreadMention) parts.mentionBadge = takeBox(ScenePaint::dp(20), ScenePaint::dp(20));
    }
    const int icon = ScenePaint::dp(12);
    if (!m_data.tag.isEmpty() && m_labelStyle == QLatin1String("icon")) parts.labelIcon = takeBox(icon, icon);
    if (m_data.isPinned) parts.pinnedIcon = takeBox(icon, icon);
    if (m_data.isMuted) parts.mutedIcon = takeBox(icon, icon);
    if (!m_data.tag.isEmpty() && m_labelStyle == QLatin1String("pill")) {
        const int inset = ScenePaint::dp(8);
        const int widest = ScenePaint::dp(96);
        const ScenePaint::TextLine text(m_data.tag, ScenePaint::textFont(TextRole::Badge, QFont::DemiBold), widest - inset);
        parts.tagNaturalWidth = text.naturalWidth();
        parts.tagElided = text.elided();
        parts.tagPill = takeBox(qMin<qreal>(text.naturalWidth() + inset, widest), ScenePaint::dp(16));
    }
    const qreal subtitleLineHeight = ScenePaint::lineHeight(subtitleFont());
    parts.subtitle = QRectF(left, middle(subtitleTop, subtitleHeight, subtitleLineHeight), qMax(0.0, edge - left), subtitleLineHeight);
    return parts;
}

void ConversationRowItem::paintContent(QSGNode* root, const Parts& parts, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return;
    const QColor accent = theme->accentColor();
    const QColor faint = theme->iconColor();
    if (!parts.pickMark.isEmpty()) ScenePaint::addPickMark(root, window(), parts.pickMark, m_picked, dpr);
    ScenePaint::addText(root, window(), ScenePaint::TextLine(m_title, titleFont(), parts.title.width()),
                        parts.title.topLeft(), theme->textColor());
    if (!parts.time.isEmpty()) {
        ScenePaint::addText(root, window(), ScenePaint::TextLine(m_timeText, timeFont()), parts.time.topLeft(),
                            m_data.unreadCount > 0 ? theme->uiLinkColor() : theme->mutedTextColor());
    }
    const QFont subFont = subtitleFont();
    if (!m_subtitlePrefix.isEmpty()) {
        const QString prefix = m_subtitlePrefix.trimmed();
        const QString body = m_subtitle.mid(m_subtitlePrefix.size());
        if (!prefix.isEmpty() && !body.isEmpty()) {
            const qreal gap = QFontMetricsF(subFont).horizontalAdvance(QLatin1Char(' '));
            const ScenePaint::TextLine prefixLine(prefix, subFont, parts.subtitle.width());
            ScenePaint::addText(root, window(), prefixLine, parts.subtitle.topLeft(), theme->uiLinkColor());
            const qreal bodyWidth = parts.subtitle.width() - prefixLine.width() - gap;
            if (!prefixLine.elided() && bodyWidth > 0.0) {
                ScenePaint::addText(root, window(), ScenePaint::TextLine(body, subFont, bodyWidth),
                                    QPointF(parts.subtitle.left() + prefixLine.width() + gap, parts.subtitle.top()),
                                    m_subtitleColor);
            }
        } else {
            ScenePaint::addText(root, window(), ScenePaint::TextLine(m_subtitle, subFont, parts.subtitle.width()),
                                parts.subtitle.topLeft(), m_subtitleColor);
        }
    } else {
        ScenePaint::addText(root, window(), ScenePaint::TextLine(m_subtitle, subFont, parts.subtitle.width()),
                            parts.subtitle.topLeft(), m_subtitleColor);
    }
    if (!parts.tagPill.isEmpty()) {
        ScenePaint::addBox(root, window(), parts.tagPill, {.fill = tagFill(), .radius = qreal(ScenePaint::dp(3))}, dpr);
        const ScenePaint::TextLine text(m_data.tag, ScenePaint::textFont(TextRole::Badge, QFont::DemiBold),
                                        parts.tagPill.width() - ScenePaint::dp(8));
        ScenePaint::addText(root, window(), text, ScenePaint::centered(parts.tagPill, QSizeF(text.width(), text.height())), Qt::white);
    }
    if (!parts.mutedIcon.isEmpty()) ScenePaint::addIcon(root, window(), QStringLiteral("bell_off"), faint, parts.mutedIcon, dpr);
    if (!parts.pinnedIcon.isEmpty()) ScenePaint::addIcon(root, window(), QStringLiteral("pin"), faint, parts.pinnedIcon, dpr);
    if (!parts.labelIcon.isEmpty()) ScenePaint::addIcon(root, window(), QStringLiteral("label"), tagFill(), parts.labelIcon, dpr);
    if (!parts.mentionBadge.isEmpty()) {
        ScenePaint::addBox(root, window(), parts.mentionBadge, {.fill = accent, .radius = parts.mentionBadge.width() / 2.0}, dpr);
        const ScenePaint::TextLine text(QStringLiteral("@"), ScenePaint::textFont(TextRole::Caption, QFont::DemiBold));
        ScenePaint::addText(root, window(), text, ScenePaint::centered(parts.mentionBadge, QSizeF(text.width(), text.height())), Qt::white);
    }
}

QSGNode* ConversationRowItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    if (width() <= 0.0 || height() <= 0.0 || !window()) {
        delete oldNode;
        m_contentDirty = true;
        return nullptr;
    }
    auto* root = static_cast<ConversationRowNode*>(oldNode);
    if (!root) {
        root = new ConversationRowNode;
        root->content = new QSGNode;
        root->appendChildNode(root->content);
        m_contentDirty = true;
    }
    QMatrix4x4 shift;
    shift.translate(float(m_swipeX), 0.0F);
    if (root->matrix() != shift) root->setMatrix(shift);

    for (int i = 0; i < LayerCount; ++i) {
        FillLayer& layer = root->layers[size_t(i)];
        const qreal opacity = m_layers[size_t(i)].value();
        if (opacity <= 0.0) {
            delete layer.fade;
            layer = {};
            continue;
        }
        const QColor base = layerColor(Layer(i));
        if (!layer.fade) {
            layer.fade = new QSGOpacityNode;
            QSGNode* below = nullptr;
            for (int j = i - 1; j >= 0 && !below; --j) below = root->layers[size_t(j)].fade;
            if (below) root->insertChildNodeAfter(layer.fade, below);
            else root->prependChildNode(layer.fade);
        }
        if (!layer.fill || layer.base != base || layer.rect != boundingRect()) {
            delete layer.fill;
            layer.fill = ScenePaint::addFill(layer.fade, window(), boundingRect(), base);
            layer.base = base;
            layer.rect = boundingRect();
        }
        if (!qFuzzyCompare(1.0 + layer.fade->opacity(), 1.0 + opacity)) {
            layer.fade->setOpacity(opacity);
        }
    }

    const qreal dpr = ScenePaint::pixelRatio(this);
    const bool rebuilt = m_contentDirty;
    const bool needBadge = m_data.unreadCount > 0 && (rebuilt || m_badgePop.running() || (root->badge && !root->badge->matrix().isIdentity()));
    Parts parts;
    if (rebuilt || needBadge) parts = layoutParts();
    std::unique_ptr<QSGNode> replacedContent;
    std::unique_ptr<QSGNode> replacedBadge;
    if (rebuilt) {
        replacedContent.reset(std::exchange(root->content, new QSGNode));
        replacedBadge.reset(std::exchange(root->badge, nullptr));
        paintContent(root->content, parts, dpr);
        root->appendChildNode(root->content);
        m_contentDirty = false;
    }
    if (needBadge) {
        const QRectF box = parts.unreadBadge;
        if (!root->badge) {
            root->badge = new QSGTransformNode;
            BadgeItem::paint(root->badge, window(), box, m_data.unreadCount,
                             ScenePaint::textFont(TextRole::Caption, QFont::DemiBold), dpr);
            root->appendChildNode(root->badge);
        }
        QMatrix4x4 pop;
        const auto scale = float(badgeScale());
        if (!qFuzzyCompare(scale, 1.0F)) {
            pop.translate(float(box.center().x()), float(box.center().y()));
            pop.scale(scale);
            pop.translate(float(-box.center().x()), float(-box.center().y()));
        }
        root->badge->setMatrix(pop);
    }
    return root;
}

}
