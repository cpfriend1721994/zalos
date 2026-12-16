#pragma once

#include "views/view_list_pool.h"

#include <QAbstractListModel>
#include <QList>
#include <QObject>
#include <QQmlListProperty>
#include <QSortFilterProxyModel>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Views {

class SocialMemberView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString id READ id NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(QString foldedName READ foldedName NOTIFY changed FINAL)
    Q_PROPERTY(bool isMe READ isMe NOTIFY changed FINAL)

public:
    explicit SocialMemberView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString id() const { return m_id; }
    QString name() const { return m_name; }
    QString avatar() const { return m_avatar; }
    QString foldedName() const { return m_foldedName; }
    bool isMe() const { return m_isMe; }

signals:
    void changed();

private:
    QString m_id;
    QString m_name;
    QString m_avatar;
    QString m_foldedName;
    bool m_isMe{false};
};

class SocialUserView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString uid READ uid NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(QString message READ message NOTIFY changed FINAL)
    Q_PROPERTY(bool isSent READ isSent NOTIFY changed FINAL)
    Q_PROPERTY(bool isFriend READ isFriend NOTIFY changed FINAL)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY changed FINAL)

public:
    explicit SocialUserView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    Q_INVOKABLE bool load(const QVariant& profile);
    Q_INVOKABLE void clear();
    QString uid() const { return m_uid; }
    QString name() const { return m_name; }
    QString avatar() const { return m_avatar; }
    QString message() const { return m_message; }
    bool isSent() const { return m_isSent; }
    bool isFriend() const { return m_isFriend; }
    QString subtitle() const { return m_subtitle; }

signals:
    void changed();

private:
    QString m_uid;
    QString m_name;
    QString m_avatar;
    QString m_message;
    bool m_isSent{false};
    bool m_isFriend{false};
    QString m_subtitle;
};

class GroupInviteView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString groupId READ groupId NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(QString inviterName READ inviterName NOTIFY changed FINAL)
    Q_PROPERTY(int memberCount READ memberCount NOTIFY changed FINAL)

public:
    explicit GroupInviteView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString groupId() const { return m_groupId; }
    QString name() const { return m_name; }
    QString avatar() const { return m_avatar; }
    QString inviterName() const { return m_inviterName; }
    int memberCount() const { return m_memberCount; }

signals:
    void changed();

private:
    QString m_groupId;
    QString m_name;
    QString m_avatar;
    QString m_inviterName;
    int m_memberCount{0};
};

class ForwardTargetView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString id READ id NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString avatarUrl READ avatarUrl NOTIFY changed FINAL)
    Q_PROPERTY(bool isGroup READ isGroup NOTIFY changed FINAL)
    Q_PROPERTY(int memberCount READ memberCount NOTIFY changed FINAL)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList memberAvatars READ memberAvatars NOTIFY changed FINAL)

public:
    explicit ForwardTargetView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString id() const { return m_id; }
    QString name() const { return m_name; }
    QString avatarUrl() const { return m_avatarUrl; }
    bool isGroup() const { return m_isGroup; }
    int memberCount() const { return m_memberCount; }
    QString lastMessage() const { return m_lastMessage; }
    QVariantList memberAvatars() const { return m_memberAvatars; }

signals:
    void changed();

private:
    QString m_id;
    QString m_name;
    QString m_avatarUrl;
    bool m_isGroup{false};
    int m_memberCount{0};
    QString m_lastMessage;
    QVariantList m_memberAvatars;
};

class GroupPreviewView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString groupId READ groupId NOTIFY changed FINAL)
    Q_PROPERTY(QString link READ link NOTIFY changed FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    Q_PROPERTY(QString error READ error NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(int totalMember READ totalMember NOTIFY changed FINAL)
    Q_PROPERTY(QString desc READ desc NOTIFY changed FINAL)
    Q_PROPERTY(bool needsApproval READ needsApproval NOTIFY changed FINAL)
    Q_PROPERTY(bool isMember READ isMember NOTIFY changed FINAL)
    Q_PROPERTY(bool joining READ joining NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::SocialMemberView> members READ members NOTIFY changed FINAL)

public:
    explicit GroupPreviewView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString groupId() const { return m_groupId; }
    QString link() const { return m_link; }
    bool loading() const { return m_loading; }
    QString error() const { return m_error; }
    QString avatar() const { return m_avatar; }
    QString name() const { return m_name; }
    int totalMember() const { return m_totalMember; }
    QString desc() const { return m_desc; }
    bool needsApproval() const { return m_needsApproval; }
    bool isMember() const { return m_isMember; }
    bool joining() const { return m_joining; }
    QQmlListProperty<SocialMemberView> members();

signals:
    void changed();

private:
    QString m_groupId;
    QString m_link;
    bool m_loading{false};
    QString m_error;
    QString m_avatar;
    QString m_name;
    int m_totalMember{0};
    QString m_desc;
    bool m_needsApproval{false};
    bool m_isMember{false};
    bool m_joining{false};
    PooledList<SocialMemberView> m_members;
};

class GroupSettingsView : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool known READ known NOTIFY changed FINAL)

public:
    explicit GroupSettingsView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    bool known() const { return m_known; }
    Q_INVOKABLE bool flag(const QString& key) const;

signals:
    void changed();

private:
    QVariantMap m_settings;
    bool m_known{false};
};

class IdSet : public QObject {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)

public:
    explicit IdSet(QObject* parent = nullptr);
    int count() const { return static_cast<int>(m_ids.size()); }
    Q_INVOKABLE bool contains(const QString& id) const { return m_ids.contains(id); }
    Q_INVOKABLE void add(const QString& id);
    Q_INVOKABLE void remove(const QString& id);
    Q_INVOKABLE void toggle(const QString& id);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void replace(const QStringList& ids);
    Q_INVOKABLE QStringList ids() const { return m_ids; }

signals:
    void changed();

private:
    QStringList m_ids;
};

class MemberRoster : public QObject {
    Q_OBJECT
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::SocialMemberView> all READ all NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::SocialMemberView> shown READ shown NOTIFY changed FINAL)
    Q_PROPERTY(int allCount READ allCount NOTIFY changed FINAL)
    Q_PROPERTY(int shownCount READ shownCount NOTIFY changed FINAL)

public:
    explicit MemberRoster(QObject* parent = nullptr);
    QQmlListProperty<SocialMemberView> all();
    QQmlListProperty<SocialMemberView> shown();
    int allCount() const { return static_cast<int>(m_all.size()); }
    int shownCount() const { return static_cast<int>(m_shown.size()); }
    Q_INVOKABLE void setAll(const QVariantList& rows);
    Q_INVOKABLE void setShown(const QVariantList& rows);
    Q_INVOKABLE void showAll();
    Q_INVOKABLE void filterByName(const QString& query);
    Q_INVOKABLE QStringList ids() const;

signals:
    void changed();

private:
    PooledList<SocialMemberView> m_all;
    PooledList<SocialMemberView> m_extra;
    QList<SocialMemberView*> m_shown;
};

class SocialViews : public QObject {
    Q_OBJECT
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::SocialUserView> sentRequests READ sentRequests NOTIFY sentRequestsChanged FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::GroupInviteView> groupInvites READ groupInvites NOTIFY groupInvitesChanged FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::SocialUserView> friendRecommendations READ friendRecommendations NOTIFY friendRecommendationsChanged FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::SocialMemberView> groupPending READ groupPending NOTIFY groupPendingChanged FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::SocialMemberView> groupBlocked READ groupBlocked NOTIFY groupBlockedChanged FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::ForwardTargetView> forwardTargets READ forwardTargets NOTIFY forwardTargetsChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::GroupPreviewView* groupPreview READ groupPreview CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Views::GroupSettingsView* groupSettings READ groupSettings CONSTANT FINAL)
    Q_PROPERTY(QVariantList noMembers READ noMembers CONSTANT FINAL)

public:
    explicit SocialViews(QObject* parent = nullptr);
    QQmlListProperty<SocialUserView> sentRequests();
    QQmlListProperty<GroupInviteView> groupInvites();
    QQmlListProperty<SocialUserView> friendRecommendations();
    QQmlListProperty<SocialMemberView> groupPending();
    QQmlListProperty<SocialMemberView> groupBlocked();
    QQmlListProperty<ForwardTargetView> forwardTargets();
    GroupPreviewView* groupPreview() const { return m_groupPreview; }
    GroupSettingsView* groupSettings() const { return m_groupSettings; }
    QVariantList noMembers() const { return {}; }
    Q_INVOKABLE QString normalizedQuery(const QString& text) const { return text.trimmed().toLower(); }
    Q_INVOKABLE QString phoneDigits(const QString& text) const;
    Q_INVOKABLE int phoneDigitCount(const QString& text) const;
    Q_INVOKABLE bool looksLikePhone(const QString& text) const;
    Q_INVOKABLE QString formatPhone(const QString& raw) const;
    Q_INVOKABLE QString normalizeUsernameQuery(const QString& text) const;
    void setSentRequests(const QVariantList& rows);
    void setGroupInvites(const QVariantList& rows);
    void setFriendRecommendations(const QVariantList& rows);
    void setGroupPending(const QVariantList& rows);
    void setGroupBlocked(const QVariantList& rows);
    void setGroupPreview(const QVariantMap& map);
    void setGroupSettings(const QVariantMap& map);
    Q_INVOKABLE void setForwardTargets(const QVariantList& rows);

signals:
    void sentRequestsChanged();
    void groupInvitesChanged();
    void friendRecommendationsChanged();
    void groupPendingChanged();
    void groupBlockedChanged();
    void forwardTargetsChanged();

private:
    PooledList<SocialUserView> m_sentRequests;
    PooledList<GroupInviteView> m_groupInvites;
    PooledList<SocialUserView> m_friendRecommendations;
    PooledList<SocialMemberView> m_groupPending;
    PooledList<SocialMemberView> m_groupBlocked;
    PooledList<ForwardTargetView> m_forwardTargets;
    GroupPreviewView* m_groupPreview{nullptr};
    GroupSettingsView* m_groupSettings{nullptr};
};

class NameFilterProxyModel : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    explicit NameFilterProxyModel(QObject* parent = nullptr);

    QString query() const { return m_query; }
    void setQuery(const QString& query);
    int count() const { return rowCount(); }

signals:
    void queryChanged();
    void countChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
    void refreshRoleIds();
    void syncCount();

    QString m_query;
    QString m_foldedQuery;
    int m_foldedNameRole{-1};
    int m_nameRole{Qt::DisplayRole};
    int m_count{0};
};

class RowLimitProxyModel : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(int maxRows READ maxRows WRITE setMaxRows NOTIFY maxRowsChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    explicit RowLimitProxyModel(QObject* parent = nullptr);

    int maxRows() const { return m_maxRows; }
    void setMaxRows(int maxRows);
    int count() const { return rowCount(); }
    void refilter();

signals:
    void maxRowsChanged();
    void countChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
    void syncCount();

    int m_maxRows{0};
    int m_count{0};
};

class LabelCandidateModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::NameFilterProxyModel* filtered READ filtered CONSTANT FINAL)

public:
    enum Role {
        ConvIdRole = Qt::UserRole + 1,
        ConvNameRole,
        ConvAvatarRole,
        ConvIsGroupRole,
        LabelIdRole,
        FoldedNameRole,
    };

    explicit LabelCandidateModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(m_rows.size()); }
    NameFilterProxyModel* filtered() const { return m_filtered; }

    Q_INVOKABLE void setRows(const QVariantList& rows);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QStringList idsForLabel(int labelId) const;

signals:
    void countChanged();

private:
    struct Entry {
        QString id;
        QString name;
        QString avatar;
        bool isGroup{false};
        int labelId{0};
        QString foldedName;
    };

    friend struct ModelDiff;
    QList<Entry> m_rows;
    NameFilterProxyModel* m_filtered{nullptr};
};

class GroupInviteModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::NameFilterProxyModel* filtered READ filtered CONSTANT FINAL)

public:
    enum Role {
        GroupIdRole = Qt::UserRole + 1,
        GroupNameRole,
        GroupAvatarRole,
        GroupMemberCountRole,
        GroupIsMemberRole,
        FoldedNameRole,
    };

    explicit GroupInviteModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(m_rows.size()); }
    NameFilterProxyModel* filtered() const { return m_filtered; }

    Q_INVOKABLE void setRows(const QVariantList& rows);
    Q_INVOKABLE void clear();

signals:
    void countChanged();

private:
    struct Entry {
        QString id;
        QString name;
        QString avatar;
        int memberCount{0};
        bool isMember{false};
        QString foldedName;
    };

    friend struct ModelDiff;
    QList<Entry> m_rows;
    NameFilterProxyModel* m_filtered{nullptr};
};

class LocalPeopleModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Role {
        UidRole = Qt::UserRole + 1,
        NameRole,
        AvatarRole,
        IsFriendRole,
        SubtitleRole,
    };

    explicit LocalPeopleModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(m_rows.size()); }

    Q_INVOKABLE void setRows(const QVariantList& rows);
    Q_INVOKABLE void clear();

signals:
    void countChanged();

private:
    struct Entry {
        QString id;
        QString name;
        QString avatar;
        bool isFriend{false};
        QString subtitle;
    };

    friend struct ModelDiff;
    QList<Entry> m_rows;
};

class ProfileGroupModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QVariantList rows READ rows WRITE setRows NOTIFY rowsChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(int maxRows READ maxRows WRITE setMaxRows NOTIFY maxRowsChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::RowLimitProxyModel* limited READ limited CONSTANT FINAL)

public:
    enum Role {
        GroupIdRole = Qt::UserRole + 1,
        GroupNameRole,
        GroupAvatarRole,
        GroupMemberCountRole,
    };

    explicit ProfileGroupModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QVariantList rows() const { return m_rawRows; }
    void setRows(const QVariantList& rows);
    int count() const { return static_cast<int>(m_rows.size()); }
    int maxRows() const;
    void setMaxRows(int maxRows);
    RowLimitProxyModel* limited() const { return m_limited; }

signals:
    void rowsChanged();
    void countChanged();
    void maxRowsChanged();

private:
    struct Entry {
        QString id;
        QString name;
        QString avatar;
        int memberCount{0};
    };

    friend struct ModelDiff;
    QVariantList m_rawRows;
    QList<Entry> m_rows;
    RowLimitProxyModel* m_limited{nullptr};
};

class AvatarHistoryModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QVariantList rows READ rows WRITE setRows NOTIFY rowsChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Role {
        PhotoIdRole = Qt::UserRole + 1,
        ThumbRole,
        UrlRole,
    };

    explicit AvatarHistoryModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QVariantList rows() const { return m_rawRows; }
    void setRows(const QVariantList& rows);
    int count() const { return static_cast<int>(m_rows.size()); }

signals:
    void rowsChanged();
    void countChanged();

private:
    struct Entry {
        QString id;
        QString thumb;
        QString url;
    };

    friend struct ModelDiff;
    QVariantList m_rawRows;
    QList<Entry> m_rows;
};

}
