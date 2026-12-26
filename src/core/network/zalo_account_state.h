#pragma once

#include <QHash>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <functional>

#include "base/bounded_hash.h"
#include "network/in_flight_keys.h"

namespace Zalos::Core::Network {

struct AccountState {
    AccountState() = default;
    AccountState(AccountState&&) = default;
    AccountState& operator=(AccountState&&) = default;

    struct Profile {
        QString name;
        QString avatar;
        int memberCount{0};
    };

    struct FullAvatar {
        QString url;
        QString thumb;
    };

    struct StrangerRank {
        int rank{0};
        QString title;
        QString text;
    };

    struct CachePagingKey {
        quint64 logoutGen{0};
        quint64 seq{0};
    };

    struct GroupRoster {
        QStringList members;
        QSet<QString> admins;
        QString creator;
    };

    struct CloudPageState {
        QString lastMsgId;
        bool useOld{false};
        bool initialized{false};
        bool cloudFailed{false};
    };

    struct LastGroupSender {
        QString uid;
        qint64 ts{0};
    };

    QHash<QString, QJsonObject> m_rawMessages;
    QHash<QString, QString> m_messageThread;
    QHash<QString, int> m_ingestDrops;
    BoundedSet<QString> m_brokenMedia;
    QSet<QString> m_onlineIds;
    QSet<QString> m_officialIds;
    QSet<QString> m_inactiveIds;
    QVariantList m_stickerSuggestions;
    QString m_stickerSuggestDraft;
    QVariantMap m_phoneCard;
    QString m_phoneCardDraftPhone;
    BoundedHash<QString, QVariantMap> m_phoneCardCache;
    QSet<QString> m_phoneCardDismissed;
    bool m_phoneCardLimited{false};
    QHash<QString, qint64> m_typingUntil;
    QHash<QString, QString> m_typingUser;
    bool m_userLookupInFlight{false};
    qint64 m_currentLastOnline{0};
    qint64 m_lastTypingSent{0};
    QHash<QString, Profile> m_users;
    QHash<QString, QString> m_userCovers;
    QHash<QString, FullAvatar> m_fullAvatars;
    QSet<QString> m_fullAvatarPending;
    QHash<QString, QString> m_groupDescs;
    QHash<QString, QString> m_pendingDescActors;
    QSet<QString> m_userCoverPending;
    QHash<QString, Profile> m_groups;
    QSet<QString> m_friendIds;
    QSet<QString> m_groupIds;
    QSet<QString> m_pendingUserLookups;
    QSet<QString> m_mutedIds;
    QHash<QString, QString> m_readOnlyThreads;
    BoundedHash<QString, StrangerRank> m_strangerRanks;
    bool m_friendsKnown{false};
    bool m_friendsIngested{false};
    QSet<QString> m_archivedThreads;
    QHash<QString, quint64> m_archiveOpGen;
    QHash<QString, qint64> m_autoDeleteTtl;
    QSet<QString> m_historyLoaded;
    QString m_myUid;
    bool m_restoringSession{false};
    int m_restoreAttempts{0};
    QString m_cachedUid;
    QSet<QString> m_cacheMerged;
    QSet<QString> m_phoneImportedResident;
    QHash<QString, qint64> m_cacheFloor;
    QHash<QString, CachePagingKey> m_cachePagingInFlight;
    QHash<QString, QVector<std::function<void()>>> m_cacheMergeWaiters;
    QStringList m_residentThreads;
    QSet<QString> m_recentIds;
    QSet<QString> m_preloadPendingIds;
    QStringList m_recentIdOrder;
    QHash<QString, qint64> m_muteUntil;
    QHash<QString, GroupRoster> m_groupRosters;
    QHash<QString, QVariantList> m_draftMentions;
    QHash<QString, QString> m_groupVersions;
    QSet<QString> m_memberLookupInFlight;
    QSet<QString> m_compositeLookups;
    bool m_compositeLookupInFlight{false};
    QHash<QString, int> m_compositeRetries;
    BoundedSet<QString> m_compositeAsked;
    BoundedSet<QString> m_unresolvedMembers;
    QVariantList m_quickMessages;
    QHash<QString, int> m_serverSettings;
    QHash<QString, QString> m_aliases;
    bool m_realtimeWasUp{false};
    QSet<QString> m_historyExhausted;
    QHash<QString, CloudPageState> m_cloudPageState;
    QVariantMap m_replyTarget;
    BoundedHash<QString, QString> m_notifiedMsgIds;
    QStringList m_currentMentionIds;
    int m_composerUrgency{0};
    QHash<QString, int> m_pendingUrgency;
    QHash<QString, QString> m_scrollAnchors;
    QStringList m_scrollAnchorOrder;
    QVariantList m_pendingDraftAttachments;
    bool m_showSyncPrompt{false};
    bool m_syncPromptDismissedThisSession{false};
    QString m_voiceTarget;
    InFlightKeys m_messageOps;
    bool m_loadingHistory{false};
    bool m_syncing{false};
    bool m_isLoggedIn{false};
    bool m_isLoggingIn{false};
    bool m_hasLoginError{false};
    bool m_isOfflineMode{false};
    QString m_userName{""};
    QString m_userPhone{""};
    QString m_userAvatar{""};
    QString m_loginStatusMessage;
    QString m_currentConvId{""};
    QString m_lastChatId;
    QString m_currentConvName;
    QString m_currentConvAvatar;
    bool m_isConnected{false};
    QString m_kikiState{QStringLiteral("idle")};
    QHash<QString, LastGroupSender> m_lastGroupSender;
    QSet<QString> m_bankCardFetching;
    BoundedSet<QString> m_bankCardResolved;
};

}
