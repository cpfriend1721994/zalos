#include "views/chat_suggest_views.h"

#include "models/text_fold.h"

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

GroupMemberView::GroupMemberView(QObject* parent) : QObject(parent) {}

void GroupMemberView::apply(const QVariantMap& map) {
    m_memberId = map.value(QStringLiteral("id")).toString();
    m_name = map.value(QStringLiteral("name")).toString();
    const QVariant folded = map.value(QStringLiteral("foldedName"));
    m_foldedName = folded.isNull() ? Models::foldForSearch(m_name) : folded.toString();
    m_avatar = map.value(QStringLiteral("avatar")).toString();
    m_isMe = map.value(QStringLiteral("isMe")).toBool();
    emit changed();
}

QuickMessageView::QuickMessageView(QObject* parent) : QObject(parent) {}

void QuickMessageView::apply(const QVariantMap& map) {
    m_keyword = map.value(QStringLiteral("keyword")).toString();
    m_text = map.value(QStringLiteral("text")).toString();
    emit changed();
}

QString QuickMessageView::preview() const {
    return m_text.simplified();
}

DraftAttachmentView::DraftAttachmentView(QObject* parent) : QObject(parent) {}

void DraftAttachmentView::apply(const QVariantMap& map) {
    m_url = map.value(QStringLiteral("url")).toString();
    m_name = map.value(QStringLiteral("name")).toString();
    m_isImage = map.value(QStringLiteral("isImage")).toBool();
    m_isVideo = map.value(QStringLiteral("isVideo")).toBool();
    m_size = map.value(QStringLiteral("size")).toLongLong();
    emit changed();
}

ChatSuggestView::ChatSuggestView(QObject* parent) : QObject(parent) {}

void ChatSuggestView::applyMembers(const QVariantList& rows) {
    resizeObjects(m_members, this, rows.size());
    for (qsizetype i = 0; i < rows.size(); ++i) m_members[i]->apply(rows.at(i).toMap());
    emit changed();
}

void ChatSuggestView::applyQuickMessages(const QVariantList& rows) {
    resizeObjects(m_quickMessages, this, rows.size());
    for (qsizetype i = 0; i < rows.size(); ++i) m_quickMessages[i]->apply(rows.at(i).toMap());
    emit changed();
}

void ChatSuggestView::applyAttachments(const QVariantList& rows) {
    resizeObjects(m_attachments, this, rows.size());
    for (qsizetype i = 0; i < rows.size(); ++i) m_attachments[i]->apply(rows.at(i).toMap());
    emit changed();
}

QQmlListProperty<GroupMemberView> ChatSuggestView::members() {
    return QQmlListProperty<GroupMemberView>(this, &m_members, &listCount<GroupMemberView>, &listAt<GroupMemberView>);
}

QQmlListProperty<QuickMessageView> ChatSuggestView::quickMessages() {
    return QQmlListProperty<QuickMessageView>(this, &m_quickMessages, &listCount<QuickMessageView>, &listAt<QuickMessageView>);
}

QQmlListProperty<DraftAttachmentView> ChatSuggestView::attachments() {
    return QQmlListProperty<DraftAttachmentView>(this, &m_attachments, &listCount<DraftAttachmentView>, &listAt<DraftAttachmentView>);
}

int ChatSuggestView::mentionStart(const QString& before) const {
    const qsizetype at = before.lastIndexOf(QLatin1Char('@'));
    if (at < 0) return -1;
    if (at > 0 && !before.at(at - 1).isSpace()) return -1;
    const QString query = before.mid(at + 1);
    if (query.size() > 30) return -1;
    for (const QChar c : query) {
        if (c.isSpace() || c == QLatin1Char('@')) return -1;
    }
    return int(at);
}

QString ChatSuggestView::mentionQuery(const QString& before) const {
    const int at = mentionStart(before);
    return at < 0 ? QString() : before.mid(at + 1);
}

bool ChatSuggestView::quickMatch(const QString& before) const {
    if (before.isEmpty() || before.at(0) != QLatin1Char('/')) return false;
    const QString query = before.mid(1);
    if (query.size() > 30) return false;
    for (const QChar c : query) {
        if (c.isSpace()) return false;
    }
    return true;
}

QString ChatSuggestView::quickQuery(const QString& before) const {
    return quickMatch(before) ? before.mid(1) : QString();
}

}
