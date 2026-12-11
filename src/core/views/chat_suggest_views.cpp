#include "views/chat_suggest_views.h"

#include "models/text_fold.h"

namespace Zalos::Core::Views {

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
    m_members.resize(this, rows.size());
    for (qsizetype i = 0; i < rows.size(); ++i) m_members[i]->apply(rows.at(i).toMap());
    emit changed();
}

void ChatSuggestView::applyQuickMessages(const QVariantList& rows) {
    m_quickMessages.resize(this, rows.size());
    for (qsizetype i = 0; i < rows.size(); ++i) m_quickMessages[i]->apply(rows.at(i).toMap());
    emit changed();
}

void ChatSuggestView::applyAttachments(const QVariantList& rows) {
    m_attachments.resize(this, rows.size());
    for (qsizetype i = 0; i < rows.size(); ++i) m_attachments[i]->apply(rows.at(i).toMap());
    emit changed();
}

QQmlListProperty<GroupMemberView> ChatSuggestView::members() {
    return m_members.qmlProperty(this);
}

QQmlListProperty<QuickMessageView> ChatSuggestView::quickMessages() {
    return m_quickMessages.qmlProperty(this);
}

QQmlListProperty<DraftAttachmentView> ChatSuggestView::attachments() {
    return m_attachments.qmlProperty(this);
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

bool ChatSuggestView::gifMatch(const QString& before) const {
    static const QLatin1String kCommand("@gif");
    if (before.size() < kCommand.size()) return false;
    if (QStringView(before).left(kCommand.size()).compare(kCommand, Qt::CaseInsensitive) != 0) return false;
    if (before.size() == kCommand.size()) return true;
    return before.at(kCommand.size()).isSpace() && !before.contains(QLatin1Char('\n'));
}

QString ChatSuggestView::gifQuery(const QString& before) const {
    if (!gifMatch(before)) return {};
    return before.mid(4).simplified().left(100);
}

}

namespace Zalos::Core::Views {

QVariantList ChatSuggestView::mentionMatches(const QString& foldedQuery, int limit) const {
    QVariantList out;
    for (qsizetype i = 0; i < m_members.size() && out.size() < limit; ++i) {
        const GroupMemberView* member = m_members.at(i);
        if (member->isMe() || member->name().isEmpty()) continue;
        if (!foldedQuery.isEmpty() && !member->foldedName().contains(foldedQuery)) continue;
        out.append(QVariantMap{{QStringLiteral("uid"), member->memberId()}, {QStringLiteral("name"), member->name()},
                               {QStringLiteral("avatar"), member->avatar()}, {QStringLiteral("hint"), QString()}});
    }
    return out;
}

}
