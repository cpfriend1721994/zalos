#pragma once

#include <QtQml/qqmlregistration.h>

#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

#include "session_service.h"

namespace Zalos::Core::Network {

class ZaloSession;

class GroupAdmin : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString groupId READ groupId NOTIFY manageChanged FINAL)
    Q_PROPERTY(bool manageOpen READ manageOpen NOTIFY manageChanged FINAL)
    Q_PROPERTY(bool canAdminister READ canAdminister NOTIFY manageChanged FINAL)
    Q_PROPERTY(bool isOwner READ isOwner NOTIFY manageChanged FINAL)
    Q_PROPERTY(QVariantMap link READ link NOTIFY linkChanged FINAL)
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool isCommunity READ isCommunity NOTIFY groupMetaChanged FINAL)
    Q_PROPERTY(int maxMember READ maxMember NOTIFY groupMetaChanged FINAL)
    Q_PROPERTY(QVariantList pending READ pending NOTIFY pendingChanged FINAL)
    Q_PROPERTY(bool pendingLoaded READ pendingLoaded NOTIFY pendingChanged FINAL)
    Q_PROPERTY(bool pendingFailed READ pendingFailed NOTIFY pendingChanged FINAL)
    Q_PROPERTY(QString manageFocus READ manageFocus NOTIFY manageChanged FINAL)
    Q_PROPERTY(QVariantList blocked READ blocked NOTIFY blockedChanged FINAL)
    Q_PROPERTY(bool blockedLoaded READ blockedLoaded NOTIFY blockedChanged FINAL)
    Q_PROPERTY(bool blockedFailed READ blockedFailed NOTIFY blockedChanged FINAL)
    Q_PROPERTY(bool joinOpen READ joinOpen NOTIFY joinChanged FINAL)
    Q_PROPERTY(QVariantMap preview READ preview NOTIFY joinChanged FINAL)
    Q_PROPERTY(bool memberFormBusy READ memberFormBusy NOTIFY memberFormChanged FINAL)
    Q_PROPERTY(QString memberFormError READ memberFormError NOTIFY memberFormChanged FINAL)

public:
    struct Hooks : ServiceHooks {
        std::function<QString(const QString&)> myRole;
        std::function<bool(const QString&)> isMember;
        std::function<QString(const QString&)> groupName;
        std::function<void(const QString&)> groupChanged;
        std::function<void(const QString&, const QString&, const QString&)> openGroup;
    };

    static const QStringList& settingKeys();
    static bool isGroupLink(const QString& url);
    static QString normalizeGroupLink(const QString& url);

    explicit GroupAdmin(Hooks hooks, QObject* parent = nullptr);

    QString groupId() const { return m_groupId; }
    bool manageOpen() const { return m_manageOpen; }
    bool canAdminister() const;
    bool isOwner() const;
    QVariantMap link() const { return m_link; }
    QVariantMap settings() const;
    Q_PROPERTY(int settingsRevision READ settingsRevision NOTIFY settingsChanged FINAL)
    int settingsRevision() const { return m_settingsRevision; }
    QVariantMap settingsFor(const QString& groupId) const;
    bool canEditInfo(const QString& groupId) const;
    Q_INVOKABLE bool canAddMembers(const QString& groupId) const;
    bool isCommunityFor(const QString& groupId) const;
    int maxMemberFor(const QString& groupId) const;
    bool isCommunity() const;
    int maxMember() const;
    Q_INVOKABLE void copyLinkFor(const QString& groupId);
    QVariantList pending() const { return m_pending; }
    bool pendingLoaded() const { return m_pendingLoaded; }
    bool pendingFailed() const { return m_pendingFailed; }
    QString manageFocus() const { return m_manageFocus; }
    int pendingCountFor(const QString& groupId) const;
    void rememberPendingApprove(const QString& groupId, const QJsonValue& pendingApprove);
    void refreshPendingCount(const QString& groupId);
    static int pendingApproveCount(const QJsonValue& pendingApprove);
    QVariantList blocked() const { return m_blocked; }
    bool blockedLoaded() const { return m_blockedLoaded; }
    bool blockedFailed() const { return m_blockedFailed; }
    bool joinOpen() const { return m_joinOpen; }
    QVariantMap preview() const { return m_preview; }
    bool memberFormBusy() const { return m_memberFormBusy; }
    QString memberFormError() const { return m_memberFormError; }

    void rememberSettings(const QString& groupId, const QJsonObject& setting);
    void rememberGroupMeta(const QString& groupId, int type, int subType, int maxMember);
    QJsonObject settingsOf(const QString& groupId) const { return m_settings.value(groupId); }
    void reset();

    Q_INVOKABLE void openManage(const QString& groupId, const QString& focus = QString());
    Q_INVOKABLE void closeManage();
    Q_INVOKABLE void reload();
    Q_INVOKABLE void retryLink();
    Q_INVOKABLE void createLink();
    Q_INVOKABLE void disableLink();
    Q_INVOKABLE void copyLink();
    Q_INVOKABLE void setSetting(const QString& key, bool value);
    Q_INVOKABLE void reviewRequest(const QString& memberId, bool approve);
    Q_INVOKABLE void reviewAll(bool approve);
    Q_INVOKABLE void setBlocked(const QString& groupId, const QString& memberId, bool blocked);

    Q_INVOKABLE void openJoin(const QString& link = QString());
    Q_INVOKABLE void closeJoin();
    Q_INVOKABLE void previewLink(const QString& link);
    Q_INVOKABLE void join();

    Q_INVOKABLE void inviteToGroups(const QString& userId, const QStringList& groupIds);

    Q_INVOKABLE void resetMemberForm();
    Q_INVOKABLE void submitMemberForm(const QString& addToGroupId, const QString& name, const QStringList& memberIds);
    Q_INVOKABLE void createGroup(const QString& name, const QStringList& members);
    Q_INVOKABLE void changeGroupName(const QString& groupId, const QString& newName);
    Q_INVOKABLE void changeGroupDescription(const QString& groupId, const QString& desc);
    Q_INVOKABLE void changeGroupAvatar(const QString& groupId, const QString& fileUrlOrPath);
    Q_INVOKABLE void addMembersToGroup(const QString& groupId, const QStringList& memberIds);
    Q_INVOKABLE void removeMemberFromGroup(const QString& groupId, const QString& memberId);
    Q_INVOKABLE void leaveGroup(const QString& groupId, bool silent = false, bool deleteChat = false);
    Q_INVOKABLE void leaveGroupWithOwner(const QString& groupId, const QString& newOwnerId, bool silent = false,
                                         bool deleteChat = false);
    Q_INVOKABLE void setGroupDeputy(const QString& groupId, const QString& memberId, bool add);
    Q_INVOKABLE void transferGroupOwner(const QString& groupId, const QString& memberId);
    Q_INVOKABLE void upgradeGroupToCommunity(const QString& groupId);
    Q_INVOKABLE void disperseGroup(const QString& groupId);

    void applyLinkDetailForTesting(const QJsonObject& data) { applyLink(data); }
    void applyPendingForTesting(const QJsonObject& data) { applyPending(data); }
    void applyBlockedForTesting(const QJsonObject& data) { applyBlocked(data); }
    void applyPreviewForTesting(const QString& link, const QJsonObject& data) { applyPreview(link, data); }
    static QStringList invitedGroupsForTesting(const QJsonObject& data, QStringList* failed) {
        return invitedGroups(data, failed);
    }

signals:
    void manageChanged();
    void linkChanged();
    void settingsChanged();
    void groupMetaChanged();
    void pendingChanged();
    void pendingCountChanged(const QString& groupId);
    void blockedChanged();
    void joinChanged();
    void memberFormChanged();
    void memberFormDone();
    void groupCreateFinished(bool ok, const QString& message);
    void groupMembersAddFinished(bool ok, const QString& message);
    void groupCreated(const QString& groupId, const QString& name);
    void groupRenamed(const QString& groupId, const QString& name);
    void groupDescribed(const QString& groupId, const QString& desc);
    void groupInfoStale(const QString& groupId);
    void groupOwnerChanged(const QString& groupId, const QString& ownerId);
    void groupDeputyChanged(const QString& groupId, const QString& memberId, bool add);
    void groupDispersed(const QString& groupId);
    void groupLeft(const QString& groupId, bool deleteChat);

private:

    void loadLink();
    bool isAdminOf(const QString& groupId) const;
    void setPendingCount(const QString& groupId, int count);
    void loadPending();
    void loadBlocked();
    void noticeListFailed(const QString& error, int code);
    void applyLinkError();
    void applyLink(const QJsonObject& data);
    void applyPending(const QJsonObject& data);
    void applyBlocked(const QJsonObject& data);
    void applyPreview(const QString& link, const QJsonObject& data);
    void setMemberForm(bool busy, const QString& error);
    void settleMemberForm(bool ok, const QString& error);
    void finishCreate(bool ok, const QString& message);
    void finishAdd(bool ok, const QString& message);
    void failCreate(const QString& error, int code);
    void failAdd(const QString& error, int code);
    static QStringList invitedGroups(const QJsonObject& data, QStringList* failed);

    struct GroupMeta {
        int type{0};
        int subType{0};
        int maxMember{0};
        bool operator==(const GroupMeta&) const = default;
    };

    bool memberMay(const QString& groupId, const QString& blockedBy) const;

    Hooks m_hooks;
    QHash<QString, QJsonObject> m_settings;
    QHash<QString, QJsonObject> m_confirmedSettings;
    QHash<QString, quint64> m_settingGen;
    QHash<QString, GroupMeta> m_groupMeta;
    QHash<QString, int> m_pendingCounts;
    QHash<QString, bool> m_pendingCountFetches;
    int m_settingsRevision{0};

    QString m_groupId;
    bool m_manageOpen{false};
    QString m_manageFocus;
    QVariantMap m_link;
    QVariantList m_pending;
    bool m_pendingLoaded{false};
    bool m_pendingFailed{false};
    QVariantList m_blocked;
    bool m_blockedLoaded{false};
    bool m_blockedFailed{false};
    quint64 m_generation{0};

    bool m_joinOpen{false};
    QVariantMap m_preview;

    bool m_createPending{false};
    bool m_addPending{false};
    bool m_memberFormBusy{false};
    QString m_memberFormError;
};

}
