#pragma once

#include <QtQml/qqmlregistration.h>

#include "base/conversation_row_data.h"
#include "base/dense_hash.h"
#include <QAbstractListModel>
#include <QString>
#include <QSet>
#include <QVector>
#include <QHash>
#include <QVariantMap>
#include <QDateTime>

#include <array>

namespace Zalos::Core::Models {

struct ConversationItem {
    QString id;
    QString name;
    QString lastMessage;
    QString timestampStr;
    QString avatarUrl;
    QString category{"priority"};
    QString senderPrefix{""};
    QString tag{""};
    QString tagColor{""};
    QString foldedName;
    qint64 lastTs{0};
    int unreadCount{0};
    int labelId{0};
    int memberCount{0};
    bool isOnline{false};
    bool isPinned{false};
    bool isMuted{false};
    bool isGroup{false};
    bool isTyping{false};
    bool hasUnreadMention{false};
};

class ConversationModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(QString activeCategory READ activeCategory WRITE setCategoryFilter NOTIFY filterChanged FINAL)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchFilter NOTIFY filterChanged FINAL)
    Q_PROPERTY(int labelFilter READ labelFilter WRITE setLabelFilter NOTIFY filterChanged FINAL)
    Q_PROPERTY(QString typeFilter READ typeFilter WRITE setTypeFilter NOTIFY filterChanged FINAL)
    Q_PROPERTY(QString viewMode READ viewMode WRITE setViewMode NOTIFY filterChanged FINAL)
    Q_PROPERTY(int totalUnreadCount READ totalUnreadCount NOTIFY unreadCountChanged FINAL)
    Q_PROPERTY(int archivedUnreadCount READ archivedUnreadCount NOTIFY unreadCountChanged FINAL)

public:
    struct MemberThumb {
        QString avatar;
        QString name;
        bool operator==(const MemberThumb&) const = default;
    };

    enum Roles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        LastMessageRole,
        TimestampRole,
        UnreadCountRole,
        IsOnlineRole,
        IsPinnedRole,
        IsMutedRole,
        AvatarUrlRole,
        CategoryRole,
        SenderPrefixRole,
        MemberCountRole,
        TagRole,
        TagColorRole,
        LabelIdRole,
        IsGroupRole,
        LastTsRole,
        IsTypingRole,
        TypingNameRole,
        DraftRole,
        MemberAvatarsRole,
        HasUnreadMentionRole,
        IsHiddenRole,
        IsOfficialRole,
        IsArchivedRole,
        PreviewTextRole,
        RowDataRole
    };

    explicit ConversationModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString activeCategory() const { return m_activeCategory; }
    QString searchQuery() const { return m_searchQuery; }

    Q_INVOKABLE void setCategoryFilter(const QString& category);
    Q_INVOKABLE void setSearchFilter(const QString& query);
    int labelFilter() const { return m_labelFilter; }
    Q_INVOKABLE void setLabelFilter(int labelId);
    QString typeFilter() const { return m_typeFilter; }
    Q_INVOKABLE void setTypeFilter(const QString& filter);
    QString viewMode() const { return m_viewMode; }
    Q_INVOKABLE void setViewMode(const QString& mode);
    void setHiddenThreads(const QSet<QString>& ids);
    void setHiddenPinReveal(bool reveal);
    bool hiddenPinReveal() const { return m_hiddenPinReveal; }
    void setArchivedThreads(const QSet<QString>& ids);
    void setEnglish(bool english);
    void setCurrentConversationId(const QString& id);
    void setSplitPriorityInbox(bool enabled);
    bool splitPriorityInbox() const { return m_splitPriorityInbox; }
    void setHideStrangers(bool on);
    void setFriendContext(const QSet<QString>& friends, const QSet<QString>& officials, const QString& myUid, bool known);
    bool isStranger(const QString& convId) const;
    QVariantMap menuState(const QString& convId) const;
    void applyLabels(const QHash<QString, QVariantMap>& labels);
    Q_INVOKABLE int totalUnreadCount() const;
    Q_INVOKABLE int archivedUnreadCount() const;
    bool hasAnyUnreadMention() const;
    bool allUnreadMuted() const;

    void addConversation(const ConversationItem& item);
    void upsertConversation(const ConversationItem& item);
    void setConversations(const QVector<ConversationItem>& items);
    const QVector<ConversationItem>& conversations() const { return m_allItems; }
    bool isOfficialConversation(const ConversationItem& item) const;
    bool isStrangerConversation(const ConversationItem& item) const;
    bool contains(const QString& convId) const;
    ConversationItem conversation(const QString& convId) const;
    QString adjacentId(const QString& convId, int delta) const;
    Q_INVOKABLE int rowOfConversation(const QString& convId) const;
    QString idAtRow(int row) const;
    QStringList idsInRowRange(int firstRow, int lastRow) const;
    QStringList pinnedIds() const;
    QStringList visibleUnreadIds() const;
    bool updateProfile(const QString& convId, const QString& name, const QString& avatarUrl, int memberCount = -1);
    void setSenderPrefix(const QString& convId, const QString& senderPrefix);
    void recordMessage(const QString& convId, const QString& preview, const QString& senderPrefix, qint64 ts, bool incrementUnread, bool hasMention = false);
    void setPinned(const QString& convId, bool pinned);
    void setMuted(const QString& convId, bool muted);
    void setTag(const QString& convId, const QString& tag, const QString& color);
    void setOnlineIds(const QSet<QString>& ids);
    void setOnline(const QString& convId, bool online);
    void setTyping(const QString& convId, bool typing, const QString& typingName = {});
    void setDraft(const QString& convId, const QString& text);
    QString draft(const QString& convId) const { return denseValue(m_drafts, convId); }
    void clearDrafts();
    void setMemberAvatars(const QString& convId, const QVariantList& members);
    void setMemberThumbnails(const QString& convId, const std::array<MemberThumb, 4>& members, int count);
    QVariantList memberAvatars(const QString& convId) const;
    static QString foldedNameOf(const ConversationItem& item);
    void updateLastMessage(const QString& convId, const QString& message, const QString& timeStr,
                           const QString& senderPrefix = QString(), bool updatePrefix = false);
    bool clearUnread(const QString& convId);
    void setUnreadCount(const QString& convId, int count);
    void removeConversation(const QString& convId);
    void beginBatch();
    void endBatch();
    void trimMemory();
    qsizetype foldCacheCountForTesting() const { return qsizetype(m_foldCache.size()); }
    void clearAll();
    qint64 lastTsOf(const QString& convId) const;
    void replaceLastTs(const QString& convId, qint64 from, qint64 to);

signals:
    void memberAvatarsChanged(const QString& convId);
    void unreadCountChanged(int totalUnread, bool hasMentions, bool allUnreadMuted);
    void filterChanged();

private:
    void applyFilter();
    void applyFilterFor(const QString& convId, const QVector<int>& changedRoles = {}, bool emitAllRoles = false);
    bool passesFilter(const ConversationItem& item, const QStringList& terms) const;
    void publishFiltered(QVector<int> next);
    void resetFiltered(QVector<int>&& value);
    void reindex();
    void reindexFilteredRows(int first, int last);
    int indexOf(const QString& convId) const;
    int filteredRow(const QString& convId) const;
    QString folded(const QString& text) const;
    void emitUnreadChanged();
    int m_batchDepth{0};
    bool m_filterDirty{false};
    StringSet m_pendingFilterIds;
    bool m_resetPending{false};
    StringMap<int> m_index;
    StringMap<int> m_filteredRow;
    mutable StringMap<QString> m_foldCache;
    bool m_unreadDirty{false};

    struct MemberAvatarGroup {
        std::array<MemberThumb, 4> items{};
        quint8 count{0};
        bool operator==(const MemberAvatarGroup&) const = default;
    };

    QVector<ConversationItem> m_allItems;
    StringMap<QString> m_drafts;
    StringMap<QString> m_typing;
    StringMap<MemberAvatarGroup> m_memberAvatars;
    QVector<int> m_filteredIndices;
    QString m_activeCategory{"priority"};
    QString m_searchQuery;
    QStringList m_searchTerms;
    int m_labelFilter{0};
    QString m_typeFilter{QStringLiteral("all")};
    QString m_viewMode{QStringLiteral("normal")};
    StringSet m_hiddenIds;
    bool m_hiddenPinReveal{false};
    StringSet m_archivedIds;
    QString previewTextFor(const ConversationItem& item) const;
    ConversationRowData rowDataOf(const ConversationItem& item) const;
    void emitRows(int first, int last, QList<int> roles = {});
    void emitEveryRow(const QList<int>& roles);
    QString m_currentConvId;
    bool m_english{false};
    bool m_splitPriorityInbox{true};
    bool m_hideStrangers{false};
    bool m_friendsKnown{false};
    StringSet m_friendIds;
    StringSet m_officialIds;
    QString m_myUid;
    bool strangerId(const QString& convId, bool isGroup) const;
    bool isOfficialTitle(const ConversationItem& item, const QString& key) const;
    bool isOfficialAccount(const ConversationItem& item) const;
    bool isSystemOrOfficial(const ConversationItem& item) const;
    struct LabelInfo {
        int id{0};
        QString text;
        QString color;
    };
    static void stampFolded(ConversationItem& item);
    void stampLabel(ConversationItem& item) const;
    QHash<QString, LabelInfo> m_labels;
};

}
