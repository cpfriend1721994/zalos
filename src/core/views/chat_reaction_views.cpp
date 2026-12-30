#include "views/chat_reaction_views.h"

#include <QDateTime>

namespace Zalos::Core::Views {

namespace {

constexpr double kReopenGuardMs = 300.0;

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
