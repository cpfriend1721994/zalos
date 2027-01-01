#include "poll_option_item.h"

#include "avatar_item.h"
#include "scene_paint.h"
#include "platform/theme_manager.h"
#include "toggle_item.h"

namespace Zalos::Core::Paint {

using Platform::ThemeManager;

namespace {

constexpr int kPollOptionHeight = 42;
constexpr int kCompactHeight = 36;
constexpr int kGap = 8;
constexpr int kCompactGap = 6;
constexpr int kSideMargin = 10;
constexpr int kRadius = 8;
constexpr int kMarkSlot = 24;
constexpr int kPollCheckBox = 16;
constexpr int kTick = 14;
constexpr int kFace = 20;
constexpr int kFaceOverlap = 6;

QFont textFont() {
    return ScenePaint::textFont(TextRole::Body);
}

QFont resultFont() {
    return ScenePaint::textFont(TextRole::Caption);
}

}

PollOptionItem::PollOptionItem(QQuickItem* parent) : PressableItem(parent) {}

void PollOptionItem::setMark(Mark mark) {
    if (assign(m_mark, mark, &PollOptionItem::markChanged)) setActiveFocusOnTab(mark == CheckBox);
}

QString PollOptionItem::resultText() const {
    const QString votes = QString::number(m_votes);
    return m_percent < 0 ? votes : votes + QStringLiteral(" · ") + QString::number(m_percent) + QLatin1Char('%');
}

bool PollOptionItem::contains(const QPointF& point) const {
    return m_added ? m_parts.mark.contains(point) : PressableItem::contains(point);
}

void PollOptionItem::measure() {
    setImplicitHeight(ScenePaint::dp(m_compact ? kCompactHeight : kPollOptionHeight));
    Parts parts;
    const qreal gap = ScenePaint::dp(m_compact ? kCompactGap : kGap);
    const auto place = [this](qreal left, qreal partWidth, qreal partHeight) {
        return QRectF(left, ScenePaint::centered(boundingRect(), QSizeF(0.0, partHeight)).y(), partWidth, partHeight);
    };
    qreal left = ScenePaint::dp(kSideMargin);
    qreal right = width() - qMax<qreal>(ScenePaint::dp(kSideMargin), m_trailingWidth);
    if (m_mark != Tick) {
        const qreal side = ScenePaint::dp(kMarkSlot);
        parts.mark = place(left, side, side);
        left += side + gap;
    }
    if (m_showResult) {
        const ScenePaint::TextLine result(resultText(), resultFont());
        parts.result = place(right - result.width(), result.width(), result.height());
        right = parts.result.left() - gap;
    }
    if (const qsizetype shown = shownFaces(); shown > 0) {
        const qreal side = ScenePaint::dp(kFace);
        const qreal span = side + (side - ScenePaint::dp(kFaceOverlap)) * qreal(shown - 1);
        parts.faces = place(right - span, span, side);
        right = parts.faces.left() - gap;
    }
    if (m_mark == Tick && m_checked) {
        const qreal side = ScenePaint::dp(kTick);
        parts.mark = place(right - side, side, side);
        right = parts.mark.left() - gap;
    }
    parts.text = place(left, qMax(0.0, right - left), ScenePaint::TextLine(QStringLiteral(" "), textFont()).height());
    m_parts = parts;
    placeFaces();
}

void PollOptionItem::placeFaces() {
    const qsizetype shown = shownFaces();
    while (m_avatars.size() < shown) {
        auto* avatar = new AvatarItem(this);
        avatar->setObjectName(QStringLiteral("pollVoterAvatar"));
        avatar->setAvatarSize(kFace);
        m_avatars.append(avatar);
    }
    const qreal step = ScenePaint::dp(kFace) - ScenePaint::dp(kFaceOverlap);
    for (qsizetype i = 0; i < m_avatars.size(); ++i) {
        AvatarItem* avatar = m_avatars.at(i);
        avatar->setVisible(i < shown);
        if (i >= shown) continue;
        const QVariantMap face = m_faces.at(i).toMap();
        avatar->setName(face.value(QStringLiteral("name")).toString());
        avatar->setAvatarUrl(face.value(QStringLiteral("avatar")).toString());
        avatar->setPosition(m_parts.faces.topLeft() + QPointF(step * qreal(i), 0.0));
    }
}

void PollOptionItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const qreal radius = ScenePaint::dp(kRadius);
    const QColor idle = m_added ? theme->borderColor() : theme->inputFillColor();
    ScenePaint::addBox(parent, window(), boundingRect(),
                       {.fill = theme->inputFillColor(), .radius = radius, .border = m_checked ? theme->accentColor() : idle, .borderWidth = 1.0}, dpr);
    const qreal bar = m_showResult ? qRound(width() * qBound(0.0, m_weight, 1.0)) : 0;
    if (bar > 0.0) ScenePaint::addBox(parent, window(), QRectF(0.0, 0.0, bar, height()), {.fill = theme->accentTonalColor(), .radius = radius}, dpr);
    if (m_mark == Tick) return;
    const ToggleItem::CheckLook look{.checked = m_checked, .enabled = isEnabled(), .hovered = hovered(), .focused = hasActiveFocus()};
    if (m_mark == Radio) {
        ToggleItem::paintRing(parent, window(), m_parts.mark, look, dpr);
        return;
    }
    const QSizeF box(ScenePaint::dp(kPollCheckBox), ScenePaint::dp(kPollCheckBox));
    ToggleItem::paintCheck(parent, window(), QRectF(ScenePaint::centered(m_parts.mark, box), box), look, dpr);
}

void PollOptionItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (!m_text.isEmpty() && m_parts.text.width() > 0.0) {
        ScenePaint::addText(parent, window(), ScenePaint::TextLine(m_text, textFont(), m_parts.text.width()), m_parts.text.topLeft(), theme->textColor());
    }
    if (m_mark == Tick && m_checked) {
        ScenePaint::addIcon(parent, window(), QStringLiteral("check"), theme->accentColor(), m_parts.mark, dpr);
    }
    if (m_showResult) {
        ScenePaint::addText(parent, window(), ScenePaint::TextLine(resultText(), resultFont()), m_parts.result.topLeft(), theme->secondaryTextColor());
    }
}

}
