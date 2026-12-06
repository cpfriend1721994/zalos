#include "views/chat_reaction_views.h"

namespace Zalos::Core::Views {

namespace {

template <typename T>
qsizetype listCount(QQmlListProperty<T>* property) {
    return static_cast<QList<T*>*>(property->data)->size();
}

template <typename T>
T* listAt(QQmlListProperty<T>* property, qsizetype index) {
    return static_cast<QList<T*>*>(property->data)->at(index);
}

template <typename T>
void resizeObjects(QList<T*>& items, QObject* parent, qsizetype count) {
    while (items.size() > count) items.takeLast();
    while (items.size() < count) items.append(new T(parent));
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
    resizeObjects(m_tabs, this, groups.size() + 1);
    m_tabs[0]->apply(QVariantMap{{QStringLiteral("emoji"), QString()}, {QStringLiteral("count"), m_total}});
    for (qsizetype i = 0; i < groups.size(); ++i) m_tabs[i + 1]->apply(groups.at(i).toMap());
    resizeObjects(m_people, this, people.size());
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
    for (ReactionPersonView* person : m_people) {
        if (m_tab.isEmpty() || person->countOf(m_tab) > 0) m_shown.append(person);
    }
}

QQmlListProperty<ReactionGroupView> ReactionDetailView::tabs() {
    return QQmlListProperty<ReactionGroupView>(this, &m_tabs, &listCount<ReactionGroupView>, &listAt<ReactionGroupView>);
}

QQmlListProperty<ReactionPersonView> ReactionDetailView::shownPeople() {
    return QQmlListProperty<ReactionPersonView>(this, &m_shown, &listCount<ReactionPersonView>, &listAt<ReactionPersonView>);
}

}
