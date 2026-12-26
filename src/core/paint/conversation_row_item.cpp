#include "conversation_row_item.h"

#include "avatar_item.h"
#include "badge_item.h"
#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QEasingCurve>
#include <QMatrix4x4>
#include <QQuickWindow>
#include <QSGNode>
#include <QSGRectangleNode>
#include <QTimerEvent>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kSideMargin = 12;
constexpr int kColumnSpacing = 12;
constexpr int kTitleSpacing = 5;
constexpr int kLineSpacing = 4;
constexpr int kLayerFadeMs = 130;
constexpr int kBadgePopMs = 180;
constexpr int kFrameMs = 16;

struct RowNode : QSGTransformNode {
    std::array<QSGRectangleNode*, 3> layers{};
    QSGNode* content{nullptr};
    QSGTransformNode* badge{nullptr};
};

}

ConversationRowItem::ConversationRowItem(QQuickItem* parent) : QQuickItem(parent), m_avatar(new AvatarItem(this)) {
    setFlag(ItemHasContents, true);
    if (auto* theme = ThemeManager::s_instance) {
        connect(theme, &ThemeManager::uiScaleChanged, this, &ConversationRowItem::refreshContent);
        connect(theme, &ThemeManager::systemFontFamilyChanged, this, &ConversationRowItem::refreshContent);
        connect(theme, &ThemeManager::themeColorsChanged, this, &ConversationRowItem::refreshContent);
    }
}

void ConversationRowItem::refreshContent() {
    m_contentDirty = true;
    if (isComponentComplete()) placeAvatar();
    update();
}

void ConversationRowItem::refreshAvatar() {
    if (isComponentComplete()) {
        m_avatar->setAvatarSize(m_shortWindow ? 40 : 48);
        m_avatar->setName(m_name);
        m_avatar->setIsGroup(m_group);
        m_avatar->setIsVerified(m_official);
        m_avatar->setShowStatusDot(!m_group && !m_official);
        m_avatar->setIsOnline(m_online);
        m_avatar->setAvatarUrl(m_avatarUrl);
        m_avatar->setMemberAvatars(m_memberAvatars);
        m_avatar->setMemberCount(m_memberCount);
    }
    refreshContent();
}

void ConversationRowItem::placeAvatar() {
    const qreal left = kSideMargin + (m_selectionMode ? ScenePaint::dp(20) + kColumnSpacing : 0);
    const int side = m_avatar->scaledSize();
    m_avatar->setPosition(QPointF(left + m_swipeX, qRound((height() - side) / 2.0)));
}

void ConversationRowItem::componentComplete() {
    QQuickItem::componentComplete();
    refreshAvatar();
    settleLayers();
}

void ConversationRowItem::settleLayers() {
    m_layerTimer.stop();
    for (int i = 0; i < LayerCount; ++i) m_layerOpacity[size_t(i)] = layerWanted(Layer(i)) ? 1.0 : 0.0;
    update();
}

void ConversationRowItem::setName(const QString& name) {
    if (m_name == name) return;
    m_name = name;
    refreshAvatar();
    emit nameChanged();
}

void ConversationRowItem::setAvatarUrl(const QString& url) {
    if (m_avatarUrl == url) return;
    m_avatarUrl = url;
    refreshAvatar();
    emit avatarUrlChanged();
}

void ConversationRowItem::setMemberAvatars(const QVariantList& members) {
    if (m_memberAvatars == members) return;
    m_memberAvatars = members;
    refreshAvatar();
    emit memberAvatarsChanged();
}

void ConversationRowItem::setMemberCount(int count) {
    if (m_memberCount == count) return;
    m_memberCount = count;
    refreshAvatar();
    emit memberCountChanged();
}

void ConversationRowItem::setIsOnline(bool online) {
    if (m_online == online) return;
    m_online = online;
    refreshAvatar();
    emit isOnlineChanged();
}

void ConversationRowItem::setIsGroup(bool group) {
    if (m_group == group) return;
    m_group = group;
    refreshAvatar();
    emit isGroupChanged();
}

void ConversationRowItem::setIsOfficial(bool official) {
    if (m_official == official) return;
    m_official = official;
    refreshAvatar();
    emit isOfficialChanged();
}

void ConversationRowItem::setShortWindow(bool shortWindow) {
    if (m_shortWindow == shortWindow) return;
    m_shortWindow = shortWindow;
    refreshAvatar();
    emit shortWindowChanged();
}

void ConversationRowItem::setSelectionMode(bool selectionMode) {
    assign(m_selectionMode, selectionMode, &ConversationRowItem::selectionModeChanged);
}

void ConversationRowItem::setIsPinned(bool pinned) {
    if (assign(m_pinned, pinned, &ConversationRowItem::isPinnedChanged)) retargetLayers();
}

void ConversationRowItem::setUnreadCount(int count) {
    const bool arrived = m_unread == 0 && count > 0;
    if (!assign(m_unread, count, &ConversationRowItem::unreadCountChanged)) return;
    if (!arrived || m_reusing || !isComponentComplete()) return;
    m_badgeClock.start();
    m_badgeTimer.start(kFrameMs, this);
}

void ConversationRowItem::setSelected(bool selected) {
    if (m_selected == selected) return;
    m_selected = selected;
    emit selectedChanged();
    retargetLayers();
}

void ConversationRowItem::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    emit hoveredChanged();
    retargetLayers();
}

void ConversationRowItem::setReusing(bool reusing) {
    if (m_reusing == reusing) return;
    m_reusing = reusing;
    if (reusing) m_badgeTimer.stop();
    emit reusingChanged();
}

void ConversationRowItem::setSwipeX(qreal x) {
    if (qFuzzyCompare(1.0 + m_swipeX, 1.0 + x)) return;
    m_swipeX = x;
    placeAvatar();
    emit swipeXChanged();
    update();
}

bool ConversationRowItem::layerWanted(Layer layer) const {
    switch (layer) {
    case PinnedLayer: return m_pinned && !m_selected;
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
    case HoverLayer: return m_pinned ? theme->pinnedHoverColor() : theme->hoverColor();
    default: return theme->selectedColor();
    }
}

void ConversationRowItem::retargetLayers() {
    if (!isComponentComplete()) return;
    bool moving = false;
    for (int i = 0; i < LayerCount; ++i) {
        const qreal target = layerWanted(Layer(i)) ? 1.0 : 0.0;
        m_layerFrom[size_t(i)] = m_layerOpacity[size_t(i)];
        moving = moving || !qFuzzyCompare(1.0 + target, 1.0 + m_layerOpacity[size_t(i)]);
    }
    if (!moving) {
        m_layerTimer.stop();
        return;
    }
    if (m_reusing || !isVisible() || !window()) {
        settleLayers();
        return;
    }
    m_layerClock.start();
    m_layerTimer.start(kFrameMs, this);
}

qreal ConversationRowItem::badgeScale() const {
    if (!m_badgeTimer.isActive()) return 1.0;
    static const QEasingCurve curve(QEasingCurve::OutBack);
    return qMax(0.01, curve.valueForProgress(qMin(1.0, m_badgeClock.elapsed() / qreal(kBadgePopMs))));
}

void ConversationRowItem::timerEvent(QTimerEvent* event) {
    if (event->timerId() == m_layerTimer.timerId()) {
        const qreal progress = qMin(1.0, m_layerClock.elapsed() / qreal(kLayerFadeMs));
        for (int i = 0; i < LayerCount; ++i) {
            const qreal target = layerWanted(Layer(i)) ? 1.0 : 0.0;
            m_layerOpacity[size_t(i)] = m_layerFrom[size_t(i)] + (target - m_layerFrom[size_t(i)]) * progress;
        }
        if (progress >= 1.0) m_layerTimer.stop();
        update();
        return;
    }
    if (event->timerId() == m_badgeTimer.timerId()) {
        if (m_badgeClock.elapsed() >= kBadgePopMs) m_badgeTimer.stop();
        update();
        return;
    }
    QQuickItem::timerEvent(event);
}

void ConversationRowItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() == oldGeometry.size()) return;
    m_contentDirty = true;
    placeAvatar();
    update();
}

void ConversationRowItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    if (change != ItemDevicePixelRatioHasChanged && change != ItemSceneChange) return;
    m_contentDirty = true;
    update();
}

QFont ConversationRowItem::titleFont() const {
    return ScenePaint::uiFont(ScenePaint::fontPx(14, 11), m_unread > 0 ? QFont::DemiBold : QFont::Normal);
}

QFont ConversationRowItem::timeFont() const {
    return ScenePaint::uiFont(ScenePaint::fontPx(11, 8));
}

QFont ConversationRowItem::subtitleFont() const {
    QFont font = ScenePaint::uiFont(ScenePaint::fontPx(13, 10));
    font.setItalic(m_typing);
    return font;
}

QColor ConversationRowItem::tagFill() const {
    const QColor chosen = m_tagColor.isEmpty() ? QColor() : QColor::fromString(m_tagColor);
    if (chosen.isValid()) return chosen;
    return ThemeManager::s_instance ? ThemeManager::s_instance->accentColor() : QColor(Qt::blue);
}

ConversationRowItem::Parts ConversationRowItem::layoutParts() const {
    Parts parts;
    const int titleHeight = ScenePaint::dp(20);
    const int subtitleHeight = ScenePaint::dp(18);
    const int gap = ScenePaint::dp(6);
    const auto middle = [](qreal top, qreal available, qreal size) { return top + qRound((available - size) / 2.0); };

    qreal left = kSideMargin;
    if (m_selectionMode) {
        const int mark = ScenePaint::dp(20);
        parts.pickMark = QRectF(left, middle(0.0, height(), mark), mark, mark);
        left += mark + kColumnSpacing;
    }
    const int avatarSide = m_avatar->scaledSize();
    parts.avatar = QRectF(left, middle(0.0, height(), avatarSide), avatarSide, avatarSide);
    left += avatarSide + kColumnSpacing;
    const qreal right = qMax(left, width() - kSideMargin);
    const qreal titleTop = middle(0.0, height(), titleHeight + kLineSpacing + subtitleHeight);
    const qreal subtitleTop = titleTop + titleHeight + kLineSpacing;

    qreal titleRight = right;
    if (!m_timeText.isEmpty()) {
        const ScenePaint::TextLine time(m_timeText, timeFont());
        parts.time = QRectF(right - time.width(), middle(titleTop, titleHeight, time.height()), time.width(), time.height());
        titleRight = parts.time.left() - kTitleSpacing;
    }
    const ScenePaint::TextLine titleLine(QStringLiteral(" "), titleFont());
    parts.title = QRectF(left, middle(titleTop, titleHeight, titleLine.height()), qMax(0.0, titleRight - left), titleLine.height());

    qreal edge = right;
    const auto takeBox = [&](qreal boxWidth, qreal boxHeight) {
        edge -= boxWidth;
        const QRectF box(edge, middle(subtitleTop, subtitleHeight, boxHeight), boxWidth, boxHeight);
        edge -= gap;
        return box;
    };
    if (m_unread > 0) {
        const QSizeF badge = BadgeItem::sizeFor(m_unread, 20.0, 5.0, ScenePaint::uiFont(ScenePaint::fontPx(11, 8), QFont::DemiBold));
        parts.unreadBadge = takeBox(badge.width(), badge.height());
        if (m_mention) parts.mentionBadge = takeBox(ScenePaint::dp(20), ScenePaint::dp(20));
    }
    const int icon = ScenePaint::dp(12);
    if (!m_tag.isEmpty() && m_labelStyle == QLatin1String("icon")) parts.labelIcon = takeBox(icon, icon);
    if (m_pinned) parts.pinnedIcon = takeBox(icon, icon);
    if (m_muted) parts.mutedIcon = takeBox(icon, icon);
    if (!m_tag.isEmpty() && m_labelStyle == QLatin1String("pill")) {
        const int inset = ScenePaint::dp(8);
        const int widest = ScenePaint::dp(96);
        const ScenePaint::TextLine text(m_tag, ScenePaint::uiFont(ScenePaint::fontPx(9, 8), QFont::DemiBold), widest - inset);
        parts.tagNaturalWidth = text.naturalWidth();
        parts.tagElided = text.elided();
        parts.tagPill = takeBox(qMin<qreal>(text.naturalWidth() + inset, widest), ScenePaint::dp(16));
    }
    const ScenePaint::TextLine subtitleLine(QStringLiteral(" "), subtitleFont());
    parts.subtitle = QRectF(left, middle(subtitleTop, subtitleHeight, subtitleLine.height()), qMax(0.0, edge - left), subtitleLine.height());
    return parts;
}

void ConversationRowItem::paintContent(QSGNode* root, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return;
    const Parts parts = layoutParts();
    const QColor accent = theme->accentColor();
    const QColor muted = theme->secondaryTextColor();
    if (!parts.pickMark.isEmpty()) {
        const ScenePaint::BoxStyle style{.fill = m_picked ? accent : theme->surfaceColor(),
                                         .radius = parts.pickMark.width() / 2.0,
                                         .border = m_picked ? accent : theme->borderColor(),
                                         .borderWidth = 1.0};
        ScenePaint::addBox(root, window(), parts.pickMark, style, dpr);
        const qreal side = ScenePaint::dp(13);
        if (m_picked) {
            ScenePaint::addIcon(root, window(), QStringLiteral("check"), Qt::white,
                                QRectF(ScenePaint::centered(parts.pickMark, QSizeF(side, side)), QSizeF(side, side)), dpr);
        }
    }
    ScenePaint::addText(root, window(), ScenePaint::TextLine(m_title, titleFont(), parts.title.width()),
                        parts.title.topLeft(), theme->textColor());
    if (!parts.time.isEmpty()) {
        ScenePaint::addText(root, window(), ScenePaint::TextLine(m_timeText, timeFont()), parts.time.topLeft(),
                            m_unread > 0 ? accent : muted);
    }
    ScenePaint::addText(root, window(), ScenePaint::TextLine(m_subtitle, subtitleFont(), parts.subtitle.width()),
                        parts.subtitle.topLeft(), m_subtitleColor);
    if (!parts.tagPill.isEmpty()) {
        ScenePaint::addBox(root, window(), parts.tagPill, {.fill = tagFill(), .radius = qreal(ScenePaint::dp(3))}, dpr);
        const ScenePaint::TextLine text(m_tag, ScenePaint::uiFont(ScenePaint::fontPx(9, 8), QFont::DemiBold),
                                        parts.tagPill.width() - ScenePaint::dp(8));
        ScenePaint::addText(root, window(), text, ScenePaint::centered(parts.tagPill, QSizeF(text.width(), text.height())), Qt::white);
    }
    if (!parts.mutedIcon.isEmpty()) ScenePaint::addIcon(root, window(), QStringLiteral("bell_off"), muted, parts.mutedIcon, dpr);
    if (!parts.pinnedIcon.isEmpty()) ScenePaint::addIcon(root, window(), QStringLiteral("pin"), muted, parts.pinnedIcon, dpr);
    if (!parts.labelIcon.isEmpty()) ScenePaint::addIcon(root, window(), QStringLiteral("label"), tagFill(), parts.labelIcon, dpr);
    if (!parts.mentionBadge.isEmpty()) {
        ScenePaint::addBox(root, window(), parts.mentionBadge, {.fill = accent, .radius = parts.mentionBadge.width() / 2.0}, dpr);
        const ScenePaint::TextLine text(QStringLiteral("@"), ScenePaint::uiFont(ScenePaint::fontPx(12, 9), QFont::DemiBold));
        ScenePaint::addText(root, window(), text, ScenePaint::centered(parts.mentionBadge, QSizeF(text.width(), text.height())), Qt::white);
    }
}

QSGNode* ConversationRowItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    if (width() <= 0.0 || height() <= 0.0 || !window()) {
        delete oldNode;
        m_contentDirty = true;
        return nullptr;
    }
    auto* root = static_cast<RowNode*>(oldNode);
    if (!root) {
        root = new RowNode;
        root->content = new QSGNode;
        root->appendChildNode(root->content);
        m_contentDirty = true;
    }
    QMatrix4x4 shift;
    shift.translate(float(m_swipeX), 0.0F);
    if (root->matrix() != shift) root->setMatrix(shift);

    for (int i = 0; i < LayerCount; ++i) {
        QSGRectangleNode*& layer = root->layers[size_t(i)];
        const qreal opacity = m_layerOpacity[size_t(i)];
        if (opacity <= 0.0) {
            delete layer;
            layer = nullptr;
            continue;
        }
        if (!layer) {
            layer = window()->createRectangleNode();
            QSGNode* below = nullptr;
            for (int j = i - 1; j >= 0 && !below; --j) below = root->layers[size_t(j)];
            if (below) root->insertChildNodeAfter(layer, below);
            else root->prependChildNode(layer);
        }
        QColor color = layerColor(Layer(i));
        color.setAlphaF(float(color.alphaF() * opacity));
        if (layer->rect() != boundingRect()) layer->setRect(boundingRect());
        if (layer->color() != color) layer->setColor(color);
    }

    const qreal dpr = ScenePaint::pixelRatio(this);
    const bool rebuilt = m_contentDirty;
    if (rebuilt) {
        root->removeChildNode(root->content);
        delete root->content;
        delete root->badge;
        root->badge = nullptr;
        root->content = new QSGNode;
        paintContent(root->content, dpr);
        root->appendChildNode(root->content);
        m_contentDirty = false;
    }
    if (m_unread > 0 && (rebuilt || m_badgeTimer.isActive() || (root->badge && !root->badge->matrix().isIdentity()))) {
        const QRectF box = layoutParts().unreadBadge;
        if (!root->badge) {
            root->badge = new QSGTransformNode;
            BadgeItem::paint(root->badge, window(), box, m_unread,
                             ScenePaint::uiFont(ScenePaint::fontPx(11, 8), QFont::DemiBold), dpr);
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
