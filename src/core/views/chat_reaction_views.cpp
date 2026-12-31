#include "views/chat_reaction_views.h"

#include "platform/theme_manager.h"

#include <QDateTime>
#include <QFont>
#include <QFontMetricsF>
#include <QtMath>

namespace Zalos::Core::Views {

namespace {

constexpr double kReopenGuardMs = 300.0;
constexpr int kNameFont = 13;
constexpr int kNoteFont = 15;

QFontMetricsF metricsFor(int basePixelSize) {
    QFont font;
    qreal scale = 1.0;
    if (const auto* theme = Platform::ThemeManager::s_instance) {
        const QString family = theme->systemFontFamily();
        font.setFamily(family.isEmpty() ? theme->appFontFamily() : family);
        scale = theme->uiScale();
    }
    font.setPixelSize(qMax(11, qRound(basePixelSize * scale)));
    return QFontMetricsF(font);
}

}

ReactionGroupView::ReactionGroupView(QObject* parent) : QObject(parent) {}

void ReactionGroupView::apply(const QVariantMap& map) {
    m_emoji = map.value(QStringLiteral("emoji")).toString();
    m_count = map.value(QStringLiteral("count")).toInt();
    emit changed();
}

ReactionPersonView::ReactionPersonView(QObject* parent) : QObject(parent) {}

void ReactionPersonView::apply(const QVariantMap& map) {
    m_uid = map.value(QStringLiteral("uid")).toString();
    m_name = map.value(QStringLiteral("name")).toString();
    m_avatar = map.value(QStringLiteral("avatar")).toString();
    m_emojis = map.value(QStringLiteral("emojis")).toString();
    m_count = map.value(QStringLiteral("count")).toInt();
    m_isMe = map.value(QStringLiteral("isMe")).toBool();
    m_perEmoji = map.value(QStringLiteral("perEmoji")).toMap();
    emit changed();
}

int ReactionPersonView::countOf(const QString& emoji) const {
    return m_perEmoji.value(emoji).toInt();
}

ReactionDetailView::ReactionDetailView(QObject* parent) : QObject(parent) {}

void ReactionDetailView::apply(const QVariantMap& map) {
    m_known = map.value(QStringLiteral("known")).toBool();
    m_total = map.value(QStringLiteral("total")).toInt();
    const QVariantList groups = map.value(QStringLiteral("groups")).toList();
    const QVariantList people = map.value(QStringLiteral("people")).toList();
    m_shown.clear();
    m_tabs.resize(this, groups.size() + 1);
    m_tabs.shrink(8);
    m_tabs[0]->apply(QVariantMap{{QStringLiteral("emoji"), QString()}, {QStringLiteral("count"), m_total}});
    for (qsizetype i = 0; i < groups.size(); ++i) m_tabs[i + 1]->apply(groups.at(i).toMap());
    m_people.resize(this, people.size());
    m_people.shrink(32);
    for (qsizetype i = 0; i < people.size(); ++i) m_people[i]->apply(people.at(i).toMap());
    rebuildShown();
    emit changed();
}

void ReactionDetailView::setTab(const QString& emoji) {
    if (m_tab == emoji) return;
    m_tab = emoji;
    rebuildShown();
    emit changed();
}

void ReactionDetailView::rebuildShown() {
    m_shown.clear();
    for (ReactionPersonView* person : m_people.active) {
        if (m_tab.isEmpty() || person->countOf(m_tab) > 0) m_shown.append(person);
    }
}

QQmlListProperty<ReactionGroupView> ReactionDetailView::tabs() {
    return m_tabs.qmlProperty(this);
}

QQmlListProperty<ReactionPersonView> ReactionDetailView::shownPeople() {
    return qmlListProperty(this, &m_shown);
}

qreal ReactionDetailView::widestText(bool own) const {
    const QFontMetricsF names = metricsFor(kNameFont);
    const QFontMetricsF notes = metricsFor(kNoteFont);
    const qreal suffix = own ? qMax(names.horizontalAdvance(QStringLiteral(" (Bạn)")), names.horizontalAdvance(QStringLiteral(" (You)"))) : 0.0;
    qreal widest = 0.0;
    for (const ReactionPersonView* person : m_people.active) {
        if (person->isMe() != own) continue;
        const QString note = person->emojis() + QLatin1Char(' ') + QString::number(person->count());
        widest = qMax(widest, names.horizontalAdvance(person->name()) + suffix + notes.horizontalAdvance(note));
    }
    return qCeil(widest);
}

void ReactionDetailView::shrinkPools() {
    m_tabs.shrink();
    m_people.shrink();
}

bool ReactionDetailView::justClosed(const QString& messageId, const QString& closedId, double hiddenAt) const {
    return closedId == messageId && double(QDateTime::currentMSecsSinceEpoch()) - hiddenAt < kReopenGuardMs;
}

void ReactionDetailView::placeAt(bool touch, bool pillHovered, qreal center, qreal top, qreal bottom) {
    m_pinned = touch || !pillHovered;
    m_anchorCenter = center;
    m_anchorTop = top;
    m_anchorBottom = bottom;
    emit placed();
}

}
