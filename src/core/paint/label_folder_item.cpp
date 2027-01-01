#include "label_folder_item.h"

#include "badge_item.h"
#include "scene_paint.h"
#include "platform/theme_manager.h"

#include <QMouseEvent>
#include <QSGNode>
#include <QtMath>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kFolderTintMs = 140;
constexpr int kFolderMarkerMs = 120;
constexpr int kFolderMarkerWidth = 3;
constexpr int kWideRailDisc = 44;
constexpr int kRailDisc = 40;

struct FolderMetrics {
    int radius;
    int markerGap;
    int markerIdle;
    int markerActive;
    int icon;
    int dot;
    int pill;
    int pillPadding;
    Platform::TextSize pillFont;
    int initialsMinimum;
    int initialsInset;
};

constexpr FolderMetrics kWideRail{12, 8, 10, 20, 20, 11, 16, 8, Platform::textSize(TextRole::Badge), 11, 6};
constexpr FolderMetrics kCompactRail{12, 4, 10, 20, 18, 11, 16, 8, Platform::textSize(TextRole::Badge), 11, 6};
constexpr FolderMetrics kPreview{6, 6, 6, 12, 11, 7, 10, 4, {7, 6}, 9, 2};

const FolderMetrics& folderMetrics(int discSize) {
    return discSize >= kWideRailDisc ? kWideRail : discSize >= kRailDisc ? kCompactRail : kPreview;
}

qreal luminance(const QColor& color) {
    return 0.299 * color.redF() + 0.587 * color.greenF() + 0.114 * color.blueF();
}

QColor lifted(const QColor& color, qreal darkerThan, qreal amount) {
    return luminance(color) < darkerThan ? ScenePaint::blend(color, Qt::white, amount) : color;
}

QColor translucent(QColor color, qreal alpha) {
    color.setAlphaF(float(alpha));
    return color;
}

QColor onDot(const QColor& color) {
    return luminance(color) > 0.62 ? QColor(0x1F, 0x29, 0x37) : QColor(Qt::white);
}

}

LabelFolderItem::LabelFolderItem(QQuickItem* parent) : PressableItem(parent) {
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
}

QColor LabelFolderItem::accentDot() const {
    return ThemeManager::s_instance->isDarkMode() ? lifted(m_dotColor, 0.30, 0.38) : m_dotColor;
}

QColor LabelFolderItem::discColor() const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return {};
    if (isStyle("outline") || isStyle("glass")) {
        return m_active ? theme->railSurfaceActiveTint() : hovered() ? theme->railSurfaceTint() : theme->railHoverClearColor();
    }
    if (isStyle("squircle")) return m_active ? accentDot() : hovered() ? theme->railSurfaceActiveTint() : theme->railSurfaceTint();
    if (theme->isDarkMode()) return translucent(m_dotColor, m_active ? 0.42 : hovered() ? 0.28 : 0.0);
    return hovered() ? m_dotColor.lighter(112) : m_dotColor;
}

QColor LabelFolderItem::ringColor() const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return {};
    if (isStyle("outline")) {
        if (theme->railIsLight()) return m_dotColor;
        return theme->isDarkMode() ? accentDot() : lifted(m_dotColor, 0.45, 0.26);
    }
    if (m_active) return theme->railForegroundColor();
    if (isStyle("glass")) return theme->railSurfaceTint();
    return theme->railIsLight() ? QColor(0, 0, 0, 0x33) : QColor(255, 255, 255, 0x59);
}

QColor LabelFolderItem::inkColor() const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return {};
    if (isStyle("classic")) return theme->isDarkMode() ? accentDot() : onDot(m_dotColor);
    if (isStyle("squircle") && m_active) return onDot(m_dotColor);
    if (isStyle("outline") && (theme->railIsLight() || theme->isDarkMode())) return ringColor();
    return theme->railForegroundColor();
}

qreal LabelFolderItem::ringWidth() const {
    if (isStyle("outline")) return ScenePaint::dp(m_active ? 3 : 2);
    if (m_active) return 2.0;
    return isStyle("glass") || (isStyle("classic") && !ThemeManager::s_instance->isDarkMode()) ? 1.0 : 0.0;
}

void LabelFolderItem::setActive(bool active) {
    if (m_active == active) return;
    m_active = active;
    stateChanged();
    repaint();
    emit activeChanged();
}

void LabelFolderItem::retint(int duration) {
    const QColor target = discColor();
    if (target == m_fillTo) return;
    m_fillFrom = m_fillTo.isValid() ? ScenePaint::blend(m_fillFrom, m_fillTo, m_tint.value()) : target;
    m_fillTo = target;
    m_tint.jump(0.0);
    run(m_tint, 1.0, duration);
}

void LabelFolderItem::measure() {
    const int side = ScenePaint::dp(m_discSize);
    setImplicitSize(side, side);
    retint(0);
}

void LabelFolderItem::stateChanged() {
    retint(kFolderTintMs);
    run(m_marker, m_active ? 1.0 : 0.0, m_active || hovered() ? kFolderMarkerMs : 0);
    repaintBack();
}

void LabelFolderItem::frame() {
    if (isStyle("squircle")) repaintBack();
    else update();
}

qreal LabelFolderItem::fadeOutOpacity() const {
    return m_fillTo.alpha() == 255 ? 1.0 : 1.0 - m_tint.value();
}

void LabelFolderItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const FolderMetrics& metrics = folderMetrics(m_discSize);
    if (isStyle("squircle") && (m_active || hovered())) {
        const qreal markerWidth = ScenePaint::dp(kFolderMarkerWidth);
        const qreal idle = ScenePaint::dp(metrics.markerIdle);
        const qreal length = qRound(idle + (ScenePaint::dp(metrics.markerActive) - idle) * m_marker.value());
        const QRectF marker(-ScenePaint::dp(metrics.markerGap), qRound((height() - length) / 2.0), markerWidth, length);
        ScenePaint::addBox(parent, window(), marker, {.fill = theme->railForegroundColor(), .radius = markerWidth / 2.0}, dpr);
    }

    const qreal radius = isStyle("squircle") ? qreal(ScenePaint::dp(metrics.radius)) : width() / 2.0;
    const QColor ring = ringColor();
    const qreal ringSize = ringWidth();
    const qreal inset = ring.alpha() < 255 ? ringSize : ringSize / 2.0;
    const QRectF disc = boundingRect().adjusted(inset, inset, -inset, -inset);
    const auto addDisc = [&](QSGNode* layer, const QColor& fill) {
        if (fill.alpha() > 0) ScenePaint::addBox(layer, window(), disc, {.fill = fill, .radius = qMax(0.0, radius - inset)}, dpr);
    };
    if (m_tint.running()) {
        const auto addFade = [&](const QColor& fill, qreal opacity) {
            auto* fade = new QSGOpacityNode;
            fade->setOpacity(opacity);
            addDisc(fade, fill);
            parent->appendChildNode(fade);
        };
        addFade(m_fillFrom, fadeOutOpacity());
        addFade(m_fillTo, m_tint.value());
    } else {
        addDisc(parent, m_fillTo);
    }
    if (ringSize > 0.0) {
        ScenePaint::addBox(parent, window(), boundingRect(),
                           {.fill = Qt::transparent, .radius = radius, .border = ring, .borderWidth = ringSize}, dpr);
    }
}

void LabelFolderItem::patchBack(QSGNode* back) const {
    qreal opacity = fadeOutOpacity();
    for (QSGNode* child = back->firstChild(); child; child = child->nextSibling()) {
        if (child->type() != QSGNode::OpacityNodeType) continue;
        static_cast<QSGOpacityNode*>(child)->setOpacity(opacity);
        opacity = m_tint.value();
    }
}

void LabelFolderItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const FolderMetrics& metrics = folderMetrics(m_discSize);
    const QRectF area = boundingRect();
    if (m_badge == QLatin1String("initials")) {
        const int pixels = qMax(metrics.initialsMinimum, qFloor(width() * 0.34));
        const ScenePaint::TextLine line(m_initials, ScenePaint::uiFont(pixels, QFont::DemiBold), width() - metrics.initialsInset);
        ScenePaint::addCenteredText(parent, window(), line, area, inkColor());
    } else {
        const qreal side = ScenePaint::dp(metrics.icon);
        const QSizeF size(side, side);
        const QString icon = m_badge == QLatin1String("folder") ? QStringLiteral("folder") : QStringLiteral("label");
        ScenePaint::addIcon(parent, window(), icon, inkColor(), QRectF(ScenePaint::centered(area, size), size), dpr);
    }

    if (isStyle("glass")) {
        const qreal side = ScenePaint::dp(metrics.dot);
        ScenePaint::addBox(parent, window(), QRectF(width() - side, height() - side, side, side),
                           {.fill = accentDot(), .radius = side / 2.0, .border = theme->railBackgroundColor(), .borderWidth = 1.5}, dpr);
    }

    if (m_count > 0) {
        const ScenePaint::TextLine line(BadgeItem::label(m_count),
                                        ScenePaint::uiFont(ScenePaint::textPx(metrics.pillFont), QFont::DemiBold));
        const qreal pillHeight = ScenePaint::dp(metrics.pill);
        const qreal pillWidth = qMax(pillHeight, qreal(qCeil(line.width() + ScenePaint::dp(metrics.pillPadding))));
        const qreal overhang = ScenePaint::dp(2);
        const QRectF pill(width() + overhang - pillWidth, -overhang, pillWidth, pillHeight);
        ScenePaint::addBox(parent, window(), pill,
                           {.fill = theme->surfaceColor(), .radius = pillHeight / 2.0, .border = theme->railBackgroundColor(), .borderWidth = 1.0}, dpr);
        ScenePaint::addCenteredText(parent, window(), line, pill, theme->textColor());
    }
}

void LabelFolderItem::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::RightButton) {
        PressableItem::mouseReleaseEvent(event);
        return;
    }
    const bool inside = pressed() && contains(event->position());
    mouseUngrabEvent();
    if (inside) emit menuRequested();
}

}
