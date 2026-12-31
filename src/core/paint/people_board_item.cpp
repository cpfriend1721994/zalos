#include "people_board_item.h"

#include "avatar_item.h"
#include "platform/language.h"
#include "platform/theme_manager.h"
#include "scene_paint.h"

#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QSGNode>
#include <QtMath>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Paint {

using Platform::L;
using Platform::ThemeManager;

namespace {

constexpr int kPersonCellWidth = 84;
constexpr int kCellAvatar = 52;
constexpr int kCellPad = 8;
constexpr int kDismissBox = 20;
constexpr int kDismissIcon = 12;
constexpr int kSectionGap = 16;
constexpr int kHeadingGap = 4;

QFont cellNameFont() { return ScenePaint::uiFont(ScenePaint::fontPx(12, 9)); }
QFont cellDetailFont() { return ScenePaint::uiFont(ScenePaint::fontPx(11, 8)); }
QFont headingFont() { return ScenePaint::uiFont(ScenePaint::fontPx(14, 11), QFont::DemiBold); }

qreal fontHeight(const QFont& font) { return qCeil(QFontMetricsF(font).height()); }

void addCellText(QSGNode* parent, QQuickWindow* window, const QString& text, const QFont& font, const QRectF& area, const QColor& color) {
    if (text.isEmpty()) return;
    const ScenePaint::TextLine line(text, font, area.width());
    ScenePaint::addText(parent, window, line, ScenePaint::centered(area, QSizeF(line.width(), line.height())), color);
}

}

PersonCellItem::PersonCellItem(QQuickItem* parent) : PressableItem(parent), m_avatar(new AvatarItem(this)) {
    m_avatar->setAvatarSize(kCellAvatar);
    m_avatar->setIsGroup(false);
    m_avatar->setShowStatusDot(true);
}

QSizeF PersonCellItem::cellSize(bool withDetail) {
    const qreal height = ScenePaint::dp(kCellAvatar) + 3 * ScenePaint::dp(kCellPad) + fontHeight(cellNameFont()) + (withDetail ? fontHeight(cellDetailFont()) : 0.0);
    return {qreal(ScenePaint::dp(kPersonCellWidth)), height};
}

void PersonCellItem::show(const BoardPerson& person, const QString& dismissTip) {
    if (m_more == 0 && m_person == person && m_dismissTip == dismissTip) return;
    m_more = 0;
    m_person = person;
    m_dismissTip = dismissTip;
    m_avatar->setName(person.name);
    m_avatar->setIsOnline(person.online);
    m_avatar->setAvatarUrl(person.avatarUrl);
    m_avatar->setIconName(person.icon);
    m_avatar->setIsGroup(person.isGroup);
    m_avatar->setMemberAvatars(person.memberAvatars);
    m_avatar->setMemberCount(person.memberCount);
    setTooltip(person.tip);
    refresh();
}

void PersonCellItem::showMore(int count, const QString& tip) {
    if (m_more == count) return;
    m_more = count;
    m_person = {};
    m_dismissTip.clear();
    setTooltip(tip);
    refresh();
}

void PersonCellItem::measure() {
    m_avatar->setVisible(m_more == 0);
    m_avatar->setPosition({qreal(qRound((width() - ScenePaint::dp(kCellAvatar)) / 2.0)), qreal(ScenePaint::dp(kCellPad))});
}

QRectF PersonCellItem::dismissArea() const {
    if (m_dismissTip.isEmpty()) return {};
    const qreal box = ScenePaint::dp(kDismissBox);
    return {width() - box - ScenePaint::dp(kCellPad) / 2, qreal(ScenePaint::dp(kCellPad) / 2), box, box};
}

DrawnItem::Access PersonCellItem::access() const {
    if (m_more > 0) return {.role = QAccessible::Button, .name = tooltip()};
    return {.role = QAccessible::Button, .name = m_person.detail.isEmpty() ? m_person.name : m_person.name + QLatin1String(", ") + m_person.detail};
}

void PersonCellItem::mousePressEvent(QMouseEvent* event) {
    m_dismissPressed = dismissArea().contains(event->position());
    PressableItem::mousePressEvent(event);
}

void PersonCellItem::mouseReleaseEvent(QMouseEvent* event) {
    if (!std::exchange(m_dismissPressed, false)) {
        PressableItem::mouseReleaseEvent(event);
        return;
    }
    const bool inside = dismissArea().contains(event->position());
    mouseUngrabEvent();
    if (inside) emit dismissed();
}

void PersonCellItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const QColor border = hasActiveFocus() ? theme->focusRingColor() : QColor(Qt::transparent);
    if (hovered() || hasActiveFocus()) {
        ScenePaint::addBox(parent, window(), boundingRect(),
                           {.fill = hovered() ? theme->hoverColor() : QColor(Qt::transparent), .radius = qreal(ScenePaint::dp(kCellPad)),
                            .border = border, .borderWidth = hasActiveFocus() ? 2.0 : 0.0}, dpr);
    }
    if (hovered() && !m_dismissTip.isEmpty()) {
        const QSizeF icon(ScenePaint::dp(kDismissIcon), ScenePaint::dp(kDismissIcon));
        ScenePaint::addIcon(parent, window(), QStringLiteral("close"), theme->secondaryTextColor(),
                            QRectF(ScenePaint::centered(dismissArea(), icon), icon), dpr);
    }
}

void PersonCellItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const qreal pad = ScenePaint::dp(kCellPad);
    const qreal side = ScenePaint::dp(kCellAvatar);
    if (m_more > 0) {
        const QRectF round(qRound((width() - side) / 2.0), pad, side, side);
        ScenePaint::addBox(parent, window(), round, {.fill = theme->accentTonalColor(), .radius = side / 2.0}, dpr);
        addCellText(parent, window(), QLatin1Char('+') + QString::number(m_more), headingFont(), round, theme->accentTonalTextColor());
    }
    const QRectF name(pad / 2, side + 2 * pad, width() - pad, fontHeight(cellNameFont()));
    addCellText(parent, window(), m_more > 0 ? L("Xem tất cả", "See all") : m_person.name, cellNameFont(), name, theme->textColor());
    const QRectF detail(name.left(), name.bottom(), name.width(), fontHeight(cellDetailFont()));
    addCellText(parent, window(), m_person.detail, cellDetailFont(), detail, m_person.accent ? theme->linkColor() : theme->secondaryTextColor());
}

PeopleBoardItem::PeopleBoardItem(QQuickItem* parent) : DrawnItem(parent) {
    followLanguage();
}

QList<PersonCellItem*> PeopleBoardItem::cellsForTesting(const QString& section) const {
    QList<PersonCellItem*> cells;
    for (PersonCellItem* item : m_cells) {
        if (item->isVisible() && item->objectName() == section) cells.append(item);
    }
    return cells;
}

PersonCellItem* PeopleBoardItem::cell(qsizetype index) {
    if (index < m_cells.size()) return m_cells.at(index);
    auto* item = new PersonCellItem(this);
    item->setActiveFocusOnTab(index == 0);
    connect(item, &PersonCellItem::clicked, this, [this, item] {
        if (item->more() > 0) emit moreRequested(item->objectName());
        else emit opened(item->objectName(), item->person().uid);
    });
    connect(item, &PersonCellItem::dismissed, this, [this, item] { emit dismissed(item->objectName(), item->person().uid); });
    m_cells.append(item);
    return item;
}

qreal PeopleBoardItem::placeSection(const BoardSection& section, qreal top, qsizetype& used) {
    m_headings.append({section.title, section.hint, QPointF(m_inset + ScenePaint::dp(kCellPad), top)});
    top += fontHeight(headingFont()) + (section.hint.isEmpty() ? 0.0 : fontHeight(cellDetailFont())) + ScenePaint::dp(kHeadingGap);
    const bool detailed = std::ranges::any_of(section.people, [](const BoardPerson& person) { return !person.detail.isEmpty(); });
    const QSizeF size = PersonCellItem::cellSize(detailed);
    const qsizetype columns = qMax<qsizetype>(1, qFloor((width() - 2 * m_inset) / size.width()));
    const qsizetype total = section.people.size();
    const qsizetype room = columns * section.maxRows;
    const qsizetype shown = total > room ? room - 1 : total;
    const qsizetype count = total > room ? room : total;
    for (qsizetype i = 0; i < count; ++i) {
        PersonCellItem* item = cell(used++);
        item->setObjectName(section.key);
        item->setSize(size);
        item->setPosition({m_inset + (i % columns) * size.width(), top + (i / columns) * size.height()});
        if (i < shown) item->show(section.people.at(i), section.dismissTip);
        else item->showMore(int(total - shown), L("Xem tất cả", "See all"));
        item->setVisible(true);
    }
    return top + ((count + columns - 1) / columns) * size.height() + ScenePaint::dp(kSectionGap);
}

void PeopleBoardItem::measure() {
    if (width() <= 0.0) return;
    m_headings.clear();
    qsizetype used = 0;
    qreal bottom = 0.0;
    for (const BoardSection& section : std::as_const(m_board.sections)) bottom = placeSection(section, bottom, used);
    for (qsizetype i = used; i < m_cells.size(); ++i) m_cells.at(i)->setVisible(false);
    setImplicitHeight(bottom);
}

void PeopleBoardItem::reveal(const QQuickItem* item) {
    for (QQuickItem* view = parentItem(); view; view = view->parentItem()) {
        const QVariant current = view->property("contentY");
        if (!current.isValid()) continue;
        const qreal top = view->mapRectFromItem(item, item->boundingRect()).top();
        const qreal over = top + item->height() - view->height();
        if (top < 0.0) view->setProperty("contentY", qMax(0.0, current.toReal() + top));
        else if (over > 0.0) view->setProperty("contentY", current.toReal() + over);
        return;
    }
}

bool PeopleBoardItem::moveFocus(int key) {
    const auto focused = std::ranges::find_if(m_cells, [](const PersonCellItem* item) { return item->hasActiveFocus(); });
    if (focused == m_cells.cend()) return false;
    const QPointF from = (*focused)->position();
    const bool sideways = key == Qt::Key_Left || key == Qt::Key_Right;
    const bool forward = key == Qt::Key_Right || key == Qt::Key_Down;
    PersonCellItem* best = nullptr;
    QPointF bestGap;
    for (PersonCellItem* item : std::as_const(m_cells)) {
        const QPointF step = forward ? item->position() - from : from - item->position();
        const QPointF gap = sideways ? QPointF(step.x(), qAbs(step.y())) : QPointF(step.y(), qAbs(step.x()));
        if (!item->isVisible() || gap.x() < 1.0 || (sideways && gap.y() >= 1.0)) continue;
        const bool closer = !best || gap.x() < bestGap.x() - 1.0 || (gap.x() < bestGap.x() + 1.0 && gap.y() < bestGap.y());
        if (!closer) continue;
        best = item;
        bestGap = gap;
    }
    if (!best) return false;
    best->forceActiveFocus(Qt::TabFocusReason);
    reveal(best);
    return true;
}

void PeopleBoardItem::keyPressEvent(QKeyEvent* event) {
    const int key = event->key();
    const bool arrow = key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up || key == Qt::Key_Down;
    event->setAccepted(arrow && moveFocus(key));
}

QSGNode* PeopleBoardItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    delete oldNode;
    const auto* theme = ThemeManager::s_instance;
    if (!theme || !window() || width() <= 0.0) return nullptr;
    auto* root = new QSGNode;
    const qreal room = width() - 2 * m_inset - ScenePaint::dp(kCellPad);
    for (const Heading& heading : std::as_const(m_headings)) {
        const ScenePaint::TextLine title(heading.title, headingFont(), room);
        ScenePaint::addText(root, window(), title, heading.position, theme->textColor());
        if (heading.hint.isEmpty()) continue;
        const ScenePaint::TextLine hint(heading.hint, cellDetailFont(), room);
        ScenePaint::addText(root, window(), hint, heading.position + QPointF(0.0, fontHeight(headingFont())), theme->secondaryTextColor());
    }
    return root;
}

}
