#include "welcome_art_item.h"

#include "scene_paint.h"
#include "base/image_paint.h"
#include "platform/theme_manager.h"

#include <QImage>
#include <QPainter>
#include <QQuickWindow>
#include <QSGNode>
#include <QTransform>
#include <QtMath>

#include <limits>
#include <memory>
#include <span>
#include <vector>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;
using ScenePaint::TextLine;

namespace {

constexpr int kCanvas = -1;
constexpr int kInnerGap = 6;

enum class Kind { Box, Row, Column, Keys, MoreKeys };
enum class Side { Start, Middle, End, Before, After };
enum class Words { Fixed, Label, Action };
enum class Tone { None, Accent, AccentTonal, Surface, Info, WarningSoft, Warning, WarningDeep, Border, Text, Muted, OnColor };

struct Spot {
    Side side{Side::Middle};
    int offset{0};
};

struct Type {
    int pixels{13};
    int minimum{10};
    QFont::Weight weight{QFont::DemiBold};
};

constexpr Type kTiny{10, 8};
constexpr Type kCaption{11, 8};
constexpr Type kBody{13, 10};
constexpr Type kPlain{13, 10, QFont::Normal};
constexpr Type kBodyLarge{14, 11};
constexpr Type kTitle{16, 12};
constexpr Type kTitleLarge{18, 13};

struct Part {
    Kind kind{Kind::Box};
    int host{kCanvas};
    Spot x;
    Spot y;
    int width{0};
    int height{0};
    int radius{0};
    qreal fixedRadius{0.0};
    Tone fill{Tone::None};
    Tone border{Tone::None};
    qreal borderWidth{0.0};
    qreal opacity{1.0};
    int turn{0};
    const char* icon{nullptr};
    int iconSize{0};
    const char* text{nullptr};
    Words words{Words::Fixed};
    Type type;
    Tone ink{Tone::Accent};
    int padding{0};
    int textInset{0};
    int members{0};
    int gap{0};
    Side cross{Side::Middle};
    bool large{false};
};

constexpr Part kCalls[] = {
    {.x = {Side::Middle, -28}, .width = 170, .height = 120, .radius = 12, .fill = Tone::Info, .border = Tone::Accent, .borderWidth = 2.0},
    {.host = 0, .x = {Side::Start, 12}, .y = {Side::End, 8}, .width = 70, .height = 50, .radius = 8, .fill = Tone::AccentTonal, .turn = 45},
    {.host = 0, .x = {Side::End, 16}, .y = {Side::End, 8}, .width = 90, .height = 60, .radius = 8, .fill = Tone::AccentTonal, .turn = 45},
    {.host = 0, .x = {Side::Start, 20}, .y = {Side::Start, 16}, .width = 20, .height = 20, .radius = 10, .fill = Tone::Warning},
    {.x = {Side::Middle, -28}, .width = 194, .height = 144, .radius = 16, .border = Tone::Accent, .borderWidth = 2.0},
    {.x = {Side::End, 12}, .y = {Side::Middle, -10}, .width = 110, .height = 130, .radius = 10, .fill = Tone::Surface, .border = Tone::Border, .borderWidth = 1.0},
    {.kind = Kind::Column, .host = 5, .x = {Side::Start, 10}, .y = {Side::Start, 10}, .members = 5, .gap = 6, .cross = Side::Start},
    {.words = Words::Label, .type = kCaption, .ink = Tone::Text, .textInset = 10},
    {.width = -10, .height = 3, .fixedRadius = 1.5, .fill = Tone::AccentTonal},
    {.width = -10, .height = 3, .fixedRadius = 1.5, .fill = Tone::AccentTonal},
    {.width = -10, .height = 3, .fixedRadius = 1.5, .fill = Tone::AccentTonal},
    {.width = 45, .height = 3, .fixedRadius = 1.5, .fill = Tone::AccentTonal},
    {.host = 5, .x = {Side::End, 10}, .y = {Side::End, 10}, .height = 24, .radius = 6, .fill = Tone::Accent,
     .words = Words::Action, .type = kTiny, .ink = Tone::OnColor, .padding = 16},
    {.x = {Side::Start, 0}, .width = 44, .height = 44, .radius = 44, .fill = Tone::Info, .border = Tone::Accent, .borderWidth = 2.0,
     .icon = "video", .iconSize = 22},
};

constexpr Part kPhoneSync[] = {
    {.x = {Side::End, 40}, .y = {Side::Start, 10}, .width = 60, .height = 40, .radius = 8, .fill = Tone::Accent,
     .icon = "image", .iconSize = 20, .ink = Tone::OnColor},
    {.x = {Side::End, 10}, .y = {Side::Start, 20}, .width = 70, .height = 34, .radius = 8, .fill = Tone::Warning},
    {.x = {Side::Middle, -30}, .width = 140, .height = 90, .radius = 45, .fill = Tone::Accent,
     .icon = "chevron_down", .iconSize = 28, .ink = Tone::OnColor},
    {.x = {Side::Middle, 30}, .y = {Side::Middle, 20}, .width = 110, .height = 75, .radius = 8, .fill = Tone::Warning},
    {.host = 3, .x = {Side::Start, 0}, .y = {Side::Start, 0}, .width = 40, .height = 12, .radius = 4, .fill = Tone::Warning},
    {.host = 3, .width = 90, .height = 50, .radius = 6, .fill = Tone::Surface},
};

constexpr Part kFiles[] = {
    {.width = 150, .height = 120, .radius = 16, .fill = Tone::WarningSoft, .border = Tone::Warning, .borderWidth = 1.5},
    {.kind = Kind::Column, .host = 0, .members = 2, .gap = 8},
    {.icon = "clip", .iconSize = 36, .ink = Tone::Warning},
    {.text = "1 GB", .type = kTitleLarge, .ink = Tone::WarningDeep},
};

constexpr Part kQuickMessages[] = {
    {.width = 160, .height = 120, .radius = 16, .fill = Tone::Info, .border = Tone::Accent, .borderWidth = 1.5},
    {.kind = Kind::Column, .host = 0, .members = 2, .gap = 8},
    {.icon = "chat", .iconSize = 36},
    {.words = Words::Label, .type = kBodyLarge, .textInset = 8},
};

constexpr Part kPrivacy[] = {
    {.width = 180, .height = 120, .radius = 16, .fill = Tone::Info, .border = Tone::Accent, .borderWidth = 1.5},
    {.kind = Kind::Row, .host = 0, .members = 3, .gap = 18},
    {.icon = "eye_off", .iconSize = 34},
    {.icon = "lock", .iconSize = 34},
    {.icon = "shield", .iconSize = 34},
};

constexpr Part kKeyboard[] = {
    {.width = 200, .height = 120, .radius = 16, .fill = Tone::Info, .border = Tone::Accent, .borderWidth = 1.5},
    {.kind = Kind::Keys, .host = 0, .large = true},
};

constexpr Part kSearch[] = {
    {.width = 260, .height = 92, .radius = 14, .fill = Tone::Surface, .border = Tone::Accent, .borderWidth = 1.5},
    {.host = 0, .x = {Side::Start, 14}, .y = {Side::Start, 14}, .icon = "search", .iconSize = 18},
    {.kind = Kind::Row, .host = 0, .x = {Side::Start, 14}, .y = {Side::End, 14}, .width = -14, .members = 4, .gap = 6},
    {.height = 24, .radius = 12, .fill = Tone::AccentTonal, .text = "from:", .type = kCaption, .padding = 14},
    {.height = 24, .radius = 12, .fill = Tone::AccentTonal, .text = "in:", .type = kCaption, .padding = 14},
    {.height = 24, .radius = 12, .fill = Tone::AccentTonal, .text = "has:image", .type = kCaption, .padding = 14},
    {.height = 24, .radius = 12, .fill = Tone::AccentTonal, .text = "after:", .type = kCaption, .padding = 14},
};

constexpr Part kKeyboardReply[] = {
    {.kind = Kind::Column, .y = {Side::Middle, -14}, .members = 3, .gap = 6},
    {.width = 200, .height = 30, .radius = 10, .fill = Tone::Surface, .border = Tone::Border, .borderWidth = 1.0},
    {.width = 200, .height = 30, .radius = 10, .fill = Tone::AccentTonal, .border = Tone::Accent, .borderWidth = 2.0},
    {.width = 200, .height = 30, .radius = 10, .fill = Tone::Surface, .border = Tone::Border, .borderWidth = 1.0},
    {.kind = Kind::Row, .y = {Side::End, 10}, .members = 3, .gap = 6},
    {.kind = Kind::Keys},
    {.text = "/", .type = kPlain, .ink = Tone::Muted},
    {.kind = Kind::MoreKeys},
};

constexpr Part kSchedule[] = {
    {.width = 250, .height = 110, .radius = 14, .fill = Tone::Surface, .border = Tone::Border, .borderWidth = 1.0},
    {.host = 0, .x = {Side::Start, 16}, .icon = "clock", .iconSize = 34},
    {.kind = Kind::Column, .host = 1, .x = {Side::After, 14}, .members = 3, .gap = 8, .cross = Side::Start},
    {.width = 150, .height = 8, .fixedRadius = 4.0, .fill = Tone::AccentTonal},
    {.width = 110, .height = 8, .fixedRadius = 4.0, .fill = Tone::AccentTonal},
    {.height = 24, .radius = 6, .fill = Tone::Accent, .words = Words::Label, .type = kTiny, .ink = Tone::OnColor, .padding = 16},
};

constexpr Part kScreenshot[] = {
    {.y = {Side::Middle, -14}, .width = 230, .height = 108, .radius = 10, .fill = Tone::Info, .border = Tone::Border, .borderWidth = 1.0},
    {.host = 0, .width = 140, .height = 72, .border = Tone::Accent, .borderWidth = 2.0},
    {.kind = Kind::Keys, .y = {Side::End, 10}},
};

constexpr Part kPinnedChats[] = {
    {.kind = Kind::Column, .y = {Side::Middle, -14}, .members = 3, .gap = 6},
    {.width = 220, .height = 30, .radius = 10, .fill = Tone::Surface, .border = Tone::Accent, .borderWidth = 2.0},
    {.width = 220, .height = 30, .radius = 10, .fill = Tone::Surface, .border = Tone::Border, .borderWidth = 1.0},
    {.width = 220, .height = 30, .radius = 10, .fill = Tone::Surface, .border = Tone::Border, .borderWidth = 1.0},
    {.host = 1, .x = {Side::Start, 10}, .icon = "pin", .iconSize = 16},
    {.host = 2, .x = {Side::Start, 10}, .icon = "pin", .iconSize = 16, .ink = Tone::Muted},
    {.host = 3, .x = {Side::Start, 10}, .icon = "pin", .iconSize = 16, .ink = Tone::Muted},
    {.kind = Kind::Keys, .y = {Side::End, 10}},
};

constexpr Part kReminders[] = {
    {.width = 250, .height = 110, .radius = 14, .fill = Tone::Surface, .border = Tone::Accent, .borderWidth = 1.5},
    {.host = 0, .x = {Side::Start, 16}, .y = {Side::Start, 16}, .icon = "bell", .iconSize = 30},
    {.host = 1, .x = {Side::After, 12}, .words = Words::Label, .type = kTitle},
    {.kind = Kind::Column, .host = 0, .x = {Side::Start, 16}, .y = {Side::End, 16}, .members = 2, .gap = 8, .cross = Side::Start},
    {.width = 200, .height = 8, .fixedRadius = 4.0, .fill = Tone::AccentTonal},
    {.width = 140, .height = 8, .fixedRadius = 4.0, .fill = Tone::AccentTonal},
};

constexpr Part kDisappearing[] = {
    {.kind = Kind::Column, .members = 3, .gap = 8},
    {.width = 220, .height = 26, .radius = 10, .fill = Tone::AccentTonal},
    {.width = 220, .height = 26, .radius = 10, .fill = Tone::AccentTonal, .opacity = 0.7},
    {.width = 220, .height = 26, .radius = 10, .fill = Tone::AccentTonal, .opacity = 0.4},
    {.x = {Side::End, 28}, .y = {Side::End, 20}, .height = 32, .radius = 16, .fill = Tone::Accent, .icon = "clock", .iconSize = 16,
     .words = Words::Label, .type = kTiny, .ink = Tone::OnColor, .padding = 20},
};

constexpr Part kAutoscroll[] = {
    {.width = 44, .height = 44, .radius = 44, .fill = Tone::Info, .border = Tone::Accent, .borderWidth = 2.0},
    {.host = 0, .width = 8, .height = 8, .radius = 8, .fill = Tone::Accent},
    {.host = 0, .y = {Side::Before, 10}, .turn = 180, .icon = "chevron_down", .iconSize = 22, .ink = Tone::Muted},
    {.host = 0, .y = {Side::After, 10}, .icon = "chevron_down", .iconSize = 22, .ink = Tone::Muted},
};

constexpr std::span<const Part> kSlides[] = {
    kCalls, kPhoneSync, kFiles, kQuickMessages, kPrivacy, kKeyboard, kSearch,
    kKeyboardReply, kSchedule, kScreenshot, kPinnedChats, kReminders, kDisappearing, kAutoscroll,
};

QColor colorOf(Tone tone) {
    const auto* theme = ThemeManager::s_instance;
    switch (tone) {
    case Tone::None: return Qt::transparent;
    case Tone::Accent: return theme->accentColor();
    case Tone::AccentTonal: return theme->accentTonalColor();
    case Tone::Surface: return theme->surfaceColor();
    case Tone::Info: return theme->infoBackgroundColor();
    case Tone::WarningSoft: return theme->warningBackgroundColor();
    case Tone::Warning: return QColor(0xF5, 0x9E, 0x0B);
    case Tone::WarningDeep: return QColor(0xD9, 0x77, 0x06);
    case Tone::Border: return theme->borderColor();
    case Tone::Text: return theme->textColor();
    case Tone::Muted: return theme->secondaryTextColor();
    case Tone::OnColor: return Qt::white;
    }
    return Qt::transparent;
}

QFont fontOf(const Type& type) {
    return ScenePaint::uiFont(ScenePaint::fontPx(type.pixels, type.minimum), type.weight);
}

qreal shift(int px) {
    return px < 0 ? -ScenePaint::dp(-px) : ScenePaint::dp(px);
}

qreal placed(const Spot& spot, qreal start, qreal length, qreal size) {
    const qreal offset = shift(spot.offset);
    switch (spot.side) {
    case Side::Start: return start + offset;
    case Side::Middle: return ScenePaint::centered(QRectF(start, 0.0, length, 0.0), QSizeF(size, 0.0)).x() + offset;
    case Side::End: return start + length - size - offset;
    case Side::Before: return start - size - offset;
    case Side::After: return start + length + offset;
    }
    return start;
}

QRectF placed(const Part& part, const QRectF& host, const QSizeF& size) {
    return {QPointF(placed(part.x, host.x(), host.width(), size.width()), placed(part.y, host.y(), host.height(), size.height())), size};
}

qreal insetWidth(const QRectF& host, int inset) {
    return qMax(0.0, host.width() - 2.0 * ScenePaint::dp(inset));
}

class Board {
public:
    Board(const WelcomeArtItem& item, std::span<const Part> parts)
        : m_item(item), m_parts(parts), m_rects(parts.size()), m_textWidths(parts.size(), -1.0) {
        for (size_t i = 0; i < m_parts.size(); i += 1 + m_parts[i].members) arrange(i);
    }

    void paint(QSGNode* parent, qreal dpr) const {
        for (size_t i = 0; i < m_parts.size(); ++i) {
            const Part& part = m_parts[i];
            if (part.members > 0 || m_rects[i].isEmpty()) continue;
            if (part.kind != Kind::Box) {
                paintKeys(parent, part, m_rects[i], dpr);
                continue;
            }
            paintShape(parent, part, m_rects[i], dpr);
            paintContent(parent, part, m_rects[i], m_textWidths[i], dpr);
        }
    }

    int overflowCount() const {
        int count = 0;
        for (size_t i = 0; i < m_parts.size(); i += 1 + m_parts[i].members) {
            const Part& part = m_parts[i];
            const bool beside = part.x.side == Side::After || part.x.side == Side::Before
                                || part.y.side == Side::After || part.y.side == Side::Before;
            const QRectF limit = (beside ? m_item.boundingRect() : hostOf(part)).adjusted(-0.5, -0.5, 0.5, 0.5);
            if (!m_rects[i].isEmpty() && !limit.contains(m_rects[i])) ++count;
        }
        return count;
    }

private:
    QRectF hostOf(const Part& part) const {
        return part.host == kCanvas ? m_item.boundingRect() : m_rects[part.host];
    }

    QString textOf(const Part& part) const {
        if (part.words == Words::Label) return m_item.label();
        if (part.words == Words::Action) return m_item.actionLabel();
        return QString::fromLatin1(part.text);
    }

    QStringList keysOf(const Part& part) const {
        return part.kind == Kind::MoreKeys ? m_item.moreKeys() : m_item.keys();
    }

    static TextLine keyLine(const Part& part, const QString& key) {
        return TextLine(key, fontOf(part.large ? kTitle : kBody));
    }

    static QSizeF keySize(const Part& part, const TextLine& line) {
        const int side = ScenePaint::dp(part.large ? 44 : 40);
        return {qMax<qreal>(side, line.width() + ScenePaint::dp(part.large ? 22 : 18)), qreal(ScenePaint::dp(part.large ? 44 : 36))};
    }

    QSizeF contentSize(const Part& part, qreal textWidth) const {
        const qreal icon = ScenePaint::dp(part.iconSize);
        const QString text = textOf(part);
        if (text.isEmpty()) return {icon, icon};
        const TextLine line(text, fontOf(part.type), textWidth);
        const qreal lead = icon > 0.0 ? icon + ScenePaint::dp(kInnerGap) : 0.0;
        return {lead + line.width(), qMax(icon, line.height())};
    }

    QSizeF sizeOf(size_t index, const QRectF& host) {
        const Part& part = m_parts[index];
        if (part.kind != Kind::Box) {
            const QStringList keys = keysOf(part);
            QSizeF size(0.0, 0.0);
            for (const QString& key : keys) {
                const QSizeF cap = keySize(part, keyLine(part, key));
                size = QSizeF((size.width() > 0.0 ? size.width() + ScenePaint::dp(kInnerGap) : 0.0) + cap.width(), cap.height());
            }
            return size;
        }
        if (part.textInset > 0) m_textWidths[index] = insetWidth(host, part.textInset);
        const QSizeF content = contentSize(part, m_textWidths[index]);
        const qreal width = part.width < 0 ? insetWidth(host, -part.width)
                                           : (part.width > 0 ? ScenePaint::dp(part.width) : content.width() + ScenePaint::dp(part.padding));
        return {width, part.height > 0 ? ScenePaint::dp(part.height) : content.height()};
    }

    void arrange(size_t index) {
        const Part& part = m_parts[index];
        const QRectF host = hostOf(part);
        if (part.members == 0) {
            m_rects[index] = placed(part, host, sizeOf(index, host));
            return;
        }
        const QSizeF total = part.kind == Kind::Column ? stackDown(index, host) : stackAcross(index, host);
        m_rects[index] = placed(part, host, total);
        for (size_t i = index + 1; i <= index + part.members; ++i) m_rects[i].translate(m_rects[index].topLeft());
    }

    QSizeF stackDown(size_t index, const QRectF& host) {
        const Part& group = m_parts[index];
        qreal width = 0.0;
        qreal bottom = 0.0;
        for (size_t i = index + 1; i <= index + group.members; ++i) {
            const QSizeF size = sizeOf(i, host);
            m_rects[i] = QRectF(QPointF(0.0, bottom > 0.0 ? bottom + ScenePaint::dp(group.gap) : 0.0), size);
            bottom = m_rects[i].bottom();
            width = qMax(width, size.width());
        }
        for (size_t i = index + 1; i <= index + group.members; ++i) {
            m_rects[i].moveLeft(placed(Spot{group.cross}, 0.0, width, m_rects[i].width()));
        }
        return {width, bottom};
    }

    QSizeF stackAcross(size_t index, const QRectF& host) {
        const Part& group = m_parts[index];
        const bool wraps = group.width < 0;
        const qreal limit = wraps ? insetWidth(host, -group.width) : std::numeric_limits<qreal>::max();
        const qreal gap = ScenePaint::dp(group.gap);
        qreal right = 0.0;
        qreal top = 0.0;
        qreal width = 0.0;
        qreal height = 0.0;
        for (size_t i = index + 1; i <= index + group.members; ++i) {
            const QSizeF size = sizeOf(i, host);
            if (size.isEmpty()) continue;
            if (right > 0.0 && right + gap + size.width() > limit) {
                top += height + gap;
                right = 0.0;
                height = 0.0;
            }
            m_rects[i] = QRectF(QPointF(right > 0.0 ? right + gap : 0.0, top), size);
            right = m_rects[i].right();
            width = qMax(width, right);
            height = qMax(height, size.height());
        }
        if (!wraps) {
            for (size_t i = index + 1; i <= index + group.members; ++i) {
                m_rects[i].moveTop(placed(Spot{}, 0.0, height, m_rects[i].height()));
            }
        }
        return {width, top + height};
    }

    void paintShape(QSGNode* parent, const Part& part, const QRectF& rect, qreal dpr) const {
        if (part.fill == Tone::None && part.border == Tone::None) return;
        ScenePaint::BoxStyle style{.fill = colorOf(part.fill),
                                   .radius = part.fixedRadius > 0.0 ? part.fixedRadius : qreal(ScenePaint::dp(part.radius)),
                                   .border = colorOf(part.border), .borderWidth = part.borderWidth};
        style.fill.setAlphaF(style.fill.alphaF() * float(part.opacity));
        if (part.turn == 0) {
            ScenePaint::addBox(parent, m_item.window(), rect, style, dpr);
            return;
        }
        QTransform turn;
        turn.translate(rect.center().x(), rect.center().y());
        turn.rotate(part.turn);
        turn.translate(-rect.center().x(), -rect.center().y());
        const QRectF shown = QRectF(turn.mapRect(rect).toAlignedRect()).intersected(hostOf(part));
        if (shown.isEmpty()) return;
        QImage image((shown.size() * dpr).toSize().expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        paintOnImage(image, [&](QPainter& painter) {
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.scale(image.width() / shown.width(), image.height() / shown.height());
            painter.translate(-shown.topLeft());
            painter.setTransform(turn, true);
            painter.setPen(Qt::NoPen);
            painter.setBrush(style.fill);
            painter.drawRoundedRect(rect, style.radius, style.radius);
        });
        ScenePaint::addImage(parent, m_item.window(), image, shown);
    }

    void paintContent(QSGNode* parent, const Part& part, const QRectF& rect, qreal textWidth, qreal dpr) const {
        const QString text = textOf(part);
        const qreal icon = ScenePaint::dp(part.iconSize);
        if (text.isEmpty() && icon <= 0.0) return;
        const QSizeF content = contentSize(part, textWidth);
        const QColor ink = colorOf(part.ink);
        qreal left = ScenePaint::centered(rect, content).x();
        if (icon > 0.0) {
            const QRectF area(left, ScenePaint::centered(rect, QSizeF(0.0, icon)).y(), icon, icon);
            QImage image = ScenePaint::iconImage(QString::fromLatin1(part.icon), ink, true, qMax(1, qRound(icon * dpr)));
            if (part.turn != 0) image = image.transformed(QTransform().rotate(part.turn));
            ScenePaint::addImage(parent, m_item.window(), image, area);
            left += icon + ScenePaint::dp(kInnerGap);
        }
        if (text.isEmpty()) return;
        const TextLine line(text, fontOf(part.type), textWidth);
        ScenePaint::addText(parent, m_item.window(), line, QPointF(left, ScenePaint::centered(rect, QSizeF(0.0, line.height())).y()), ink);
    }

    void paintKeys(QSGNode* parent, const Part& part, const QRectF& rect, qreal dpr) const {
        const QStringList keys = keysOf(part);
        const QColor ink = colorOf(Tone::Accent);
        qreal left = rect.x();
        for (const QString& key : keys) {
            const TextLine line = keyLine(part, key);
            const QRectF cap(QPointF(left, rect.y()), keySize(part, line));
            ScenePaint::addBox(parent, m_item.window(), cap,
                               {.fill = colorOf(Tone::Surface), .radius = qreal(ScenePaint::dp(8)), .border = ink, .borderWidth = 1.5}, dpr);
            ScenePaint::addText(parent, m_item.window(), line, ScenePaint::centered(cap, QSizeF(line.width(), line.height())), ink);
            left = cap.right() + ScenePaint::dp(kInnerGap);
        }
    }

    const WelcomeArtItem& m_item;
    std::span<const Part> m_parts;
    std::vector<QRectF> m_rects;
    std::vector<qreal> m_textWidths;
};

}

WelcomeArtItem::WelcomeArtItem(QQuickItem* parent) : DrawnItem(parent) {}

int WelcomeArtItem::overflowCountForTesting() const {
    if (m_slide < 0 || m_slide >= int(std::size(kSlides))) return 0;
    return Board(*this, kSlides[m_slide]).overflowCount();
}

QSGNode* WelcomeArtItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    const std::unique_ptr<QSGNode> replaced(oldNode);
    if (m_slide < 0 || m_slide >= int(std::size(kSlides)) || width() <= 0.0 || height() <= 0.0 || !window() || !ThemeManager::s_instance) {
        return nullptr;
    }
    auto* root = new QSGNode;
    Board(*this, kSlides[m_slide]).paint(root, ScenePaint::pixelRatio(this));
    return root;
}

}
