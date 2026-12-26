#include "zalo_client_internal.h"
#include "app_preferences.h"
#include "blocked_users.h"
#include "call/call_bridge.h"
#include "file_transfers.h"
#include "friend_requests.h"
#include "group_admin.h"
#include "hidden_chats.h"
#include "label_manager.h"
#include "message_removal.h"
#include "people_finder.h"
#include "platform/desktop_notifications.h"
#include "platform/screenshot_service.h"
#include "platform/ui_state.h"
#include "poll_board.h"
#include "qr_login.h"
#include "quick_messages.h"
#include "reaction_board.h"
#include "read_state.h"
#include "shared_media.h"
#include "user_profile.h"
#include "views/social_views.h"
#include "zalo_api_client.h"
#include "zalo_session.h"

#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

void ZaloClient::wireGroupAdmin() {
    GroupAdmin::Hooks hooks{baseHooks()};
    hooks.myRole = [this](const QString& id) { return myGroupRole(id); };
    hooks.isMember = [this](const QString& id) { return m_groupIds.contains(id); };
    hooks.groupName = [this](const QString& id) { return m_groups.value(id).name; };
    hooks.groupChanged = [this](const QString& id) {
        restoreDeletedGroupChat(id);
        if (m_isLoggedIn) loadGroupInfo({id});
    };
    hooks.openGroup = [this](const QString& id, const QString& name, const QString& avatar) {
        selectConversation(id, name, avatar);
    };
    m_groupAdmin = new GroupAdmin(std::move(hooks), this);
    connect(m_groupAdmin, &GroupAdmin::groupInfoStale, this, [this](const QString& id) { loadGroupInfo({id}); });
    connect(m_groupAdmin, &GroupAdmin::groupCreated, this, [this](const QString& id, const QString& name) {
        m_groupIds.insert(id);
        m_groups[id] = {name, QString(), 0};
        loadGroupInfo({id});
        openConversationWithContact(id, name, QString());
    });
    connect(m_groupAdmin, &GroupAdmin::groupRenamed, this, [this](const QString& id, const QString& name) {
        if (m_currentConvId == id) {
            m_currentConvName = name;
            emit currentConversationDetailsChanged();
        }
        m_conversationModel->updateProfile(id, name, QString());
        if (m_groups.contains(id)) {
            m_groups[id].name = name;
            persistProfile(id, true);
        }
        if (m_offlineStore) m_offlineStore->saveConversation(m_conversationModel->conversation(id));
    });
    connect(m_groupAdmin, &GroupAdmin::groupDescribed, this, [this](const QString& id, const QString& desc) {
        m_groupDescs.insert(id, desc);
        emit groupDescriptionChanged(id);
    });
    connect(m_groupAdmin, &GroupAdmin::groupOwnerChanged, this, [this](const QString& id, const QString& ownerId) {
        m_groupRosters[id].creator = ownerId;
        m_groupRosters[id].admins.remove(ownerId);
        m_groupMembersCache.remove(id);
        emit groupMembersChanged(id);
        if (id == m_currentConvId) emit composerStateChanged();
    });
    connect(m_groupAdmin, &GroupAdmin::groupDeputyChanged, this, [this](const QString& id, const QString& memberId, bool add) {
        if (add) m_groupRosters[id].admins.insert(memberId);
        else m_groupRosters[id].admins.remove(memberId);
        m_groupMembersCache.remove(id);
        emit groupMembersChanged(id);
        if (id == m_currentConvId) emit composerStateChanged();
    });
    connect(m_groupAdmin, &GroupAdmin::groupDispersed, this, [this](const QString& id) {
        if (id == m_currentConvId) openWelcomeScreen();
        m_conversationModel->removeConversation(id);
        m_groupIds.remove(id);
        m_groups.remove(id);
        m_groupVersions.remove(id);
        m_groupRosters.remove(id);
        m_groupMembersCache.remove(id);
        deleteLocalHistoryAsync(id, QString(), true, [](bool) {});
        rebuildContacts();
    });
    connect(m_groupAdmin, &GroupAdmin::groupLeft, this, [this](const QString& id, bool deleteChat) {
        if (deleteChat) deleteLeftGroupChat(id);
        else markThreadReadOnly(id, QStringLiteral("removed"), QDateTime::currentMSecsSinceEpoch());
    });
}

void ZaloClient::wireQuickMessages() {
    m_quickMessages = new QuickMessages(baseHooks(), this);
}

void ZaloClient::wirePolls() {
    PollBoard::Hooks hooks{baseHooks()};
    hooks.myUid = [this]() { return m_myUid; };
    hooks.managesGroup = [this](const QString& groupId) {
        const auto roster = m_groupRosters.constFind(groupId);
        return roster != m_groupRosters.cend() && (roster->creator == m_myUid || roster->admins.contains(m_myUid));
    };
    hooks.person = [this](const QString& uid) {
        return uid == m_myUid ? qMakePair(m_userName, m_userAvatar) : qMakePair(displayNameOf(uid), avatarOf(uid));
    };
    m_polls = new PollBoard(std::move(hooks), this);
    connect(m_polls, &PollBoard::viewChanged, m_messageModel, &Models::MessageModel::setPollData);
    connect(m_polls, &PollBoard::created, m_ui, &Platform::UiState::closeCreatePollModal);
}

void ZaloClient::wirePeople() {
    PeopleFinder::Hooks hooks{baseHooks()};
    hooks.myUid = [this]() { return m_myUid; };
    hooks.isFriend = [this](const QString& uid) { return m_friendIds.contains(uid); };
    hooks.isHidden = [this](const QString& uid) { return m_hiddenChats && m_hiddenChats->contains(uid); };
    hooks.eachKnownPerson = [this](const PeopleFinder::PersonVisitor& visit) {
        for (const QString& uid : std::as_const(m_friendIds)) {
            const Profile p = m_users.value(uid);
            visit(uid, p.name, p.avatar, PeopleFinder::Origin::Friend);
        }
        for (const Models::ConversationItem& c : m_conversationModel->conversations()) {
            if (!c.isGroup) visit(c.id, c.name, c.avatarUrl, PeopleFinder::Origin::Chat);
        }
        for (auto it = m_users.cbegin(); it != m_users.cend(); ++it) {
            visit(it.key(), it->name, it->avatar, PeopleFinder::Origin::Known);
        }
    };
    hooks.remember = [this](const QString& uid, const QString& name, const QString& avatar, const QJsonObject& profile) {
        m_users[uid] = {name, avatar, 0};
        noteAccountFlags(uid, profile);
    };
    hooks.open = [this](const QString& uid, const QString& name, const QString& avatar, bool chat) {
        if (chat) openConversationWithContact(uid, name, avatar);
        else viewProfile(uid);
    };
    m_people = new PeopleFinder(std::move(hooks), this);
    connect(m_people, &PeopleFinder::friendRequestSent, this, [this](const QString& uid) { m_profile->setFriendRequestState(uid, 1); });
}

void ZaloClient::wireBlockList() {
    BlockedUsers::Hooks hooks{baseHooks()};
    hooks.myUid = [this]() { return m_myUid; };
    hooks.person = [this](const QString& uid) { return qMakePair(displayNameOf(uid), avatarOf(uid)); };
    hooks.rememberPerson = [this](const QString& uid, const QString& name, const QString& avatar) {
        Profile& p = m_users[uid];
        if (!name.isEmpty()) p.name = name;
        if (!avatar.isEmpty()) p.avatar = avatar;
    };
    m_blockList = new BlockedUsers(std::move(hooks), this);
    connect(m_blockList, &BlockedUsers::userChanged, this, [this](const QString& uid, bool blocked) {
        m_profile->setBlocked(uid, blocked);
        emit composerStateChanged();
    });
    connect(m_blockList, &BlockedUsers::idsReplaced, this, [this]() {
        emit composerStateChanged();
        emit m_profile->changed();
    });
}

void ZaloClient::wireReadState() {
    ReadState::Hooks hooks{baseHooks()};
    hooks.myUid = [this]() { return m_myUid; };
    hooks.currentConversation = [this]() { return m_currentConvId; };
    hooks.isGroup = [this](const QString& id) { return isGroupThread(id); };
    hooks.blocksSeen = [this]() { return m_settings->blockSeen(); };
    hooks.loadPoints = [this]() { return m_offlineStore ? m_offlineStore->loadReadPoints() : QHash<QString, QString>{}; };
    hooks.savePoint = [this](const QString& id, const QString& msgId) {
        if (m_offlineStore) m_offlineStore->saveReadPoint(id, msgId);
    };
    hooks.unreadThreads = [this]() {
        QVector<QPair<QString, bool>> threads;
        const QString cloudId = myCloudId();
        for (const auto& c : m_conversationModel->conversations()) {
            if (c.unreadCount <= 0 || c.id.isEmpty() || c.id == QLatin1String("0") || c.id == cloudId) continue;
            threads.append({c.id, c.isGroup || isGroupThread(c.id)});
        }
        return threads;
    };
    m_readState = new ReadState(std::move(hooks), this);
    connect(m_readState, &ReadState::pointsReceived, this, &ZaloClient::applyReadPoints);
    connect(m_readState, &ReadState::markChanged, this, &ZaloClient::showUnreadMark);
}

void ZaloClient::wireReactionBoard() {
    ReactionBoard::Hooks hooks{baseHooks()};
    hooks.store = [this]() { return m_offlineStore; };
    hooks.messages = [this]() { return m_messageModel; };
    hooks.cacheUsable = [this]() { return cacheUsable(); };
    hooks.myUid = [this]() { return m_myUid; };
    hooks.currentThread = [this]() { return m_currentConvId; };
    hooks.threadOf = [this](const QString& msgId, const QString& fallback) { return m_messageThread.value(msgId, fallback); };
    hooks.isGroup = [this](const QString& id) { return isGroupThread(id); };
    hooks.isHidden = [this](const QString& id) { return m_hiddenChats->contains(id); };
    hooks.rawMessage = [this](const QString& msgId) { return rawMessage(msgId); };
    hooks.person = [this](const QString& uid) {
        const bool me = !m_myUid.isEmpty() && uid == m_myUid;
        return me ? qMakePair(m_userName, m_userAvatar) : qMakePair(displayNameOf(uid), m_users.value(uid).avatar);
    };
    m_reactionBoard = new ReactionBoard(std::move(hooks), this);
    m_messageModel->setUnreadReactionResolver([this](const QString& msgId) { return m_reactionBoard->hasUnread(msgId); });
    connect(m_apiClient->session(), &ZaloSession::reactionsReceived, m_reactionBoard, &ReactionBoard::receive);
    connect(m_reactionBoard, &ReactionBoard::sourcesChanged, this, &ZaloClient::notificationSourcesChanged);
    connect(m_reactionBoard, &ReactionBoard::arrived, this, &ZaloClient::showReactionNotification);
    connect(m_reactionBoard, &ReactionBoard::seen, this, [this](const QString& convId, const QString& msgId) {
        m_notifications->close(QStringLiteral("reaction:") + convId + QLatin1Char(':') + msgId);
    });
}

void ZaloClient::wireRemoval() {
    MessageRemoval::Hooks hooks{baseHooks()};
    hooks.myUid = [this]() { return m_myUid; };
    hooks.rawMessage = [this](const QString& msgId) { return rawMessage(msgId); };
    hooks.threadOf = [this](const QString& msgId) { return threadOfMessage(msgId); };
    hooks.isGroup = [this](const QString& id) { return isGroupThread(id); };
    hooks.mapToCloud = [this](const QString& msgId) {
        const QString cloudId = myCloudId();
        if (cloudId.isEmpty()) return false;
        if (!m_messageThread.contains(msgId)) m_messageThread.insert(msgId, cloudId);
        return true;
    };
    hooks.conversations = [this]() { return m_conversationModel; };
    hooks.messages = [this]() { return m_messageModel; };
    hooks.revalidateReply = [this]() { revalidateReplyTarget(); };
    hooks.leaveConversation = [this](const QString& id) {
        if (id == m_currentConvId) openWelcomeScreen();
    };
    hooks.deleteConversation = [this](const QString& id) { deleteConversation(id); };
    m_removal = new MessageRemoval(std::move(hooks), this);
    connect(m_removal, &MessageRemoval::recalled, this, &ZaloClient::applyOwnRecall);
    connect(m_removal, &MessageRemoval::removed, this, &ZaloClient::dropRemovedMessage);
}

void ZaloClient::wireSharedMedia() {
    SharedMedia::Hooks hooks{baseHooks()};
    hooks.messages = [this]() { return m_messageModel; };
    hooks.currentThread = [this]() { return m_currentConvId; };
    hooks.cloudId = [this]() { return myCloudId(); };
    hooks.storedMessages = [this](const QString& id, int limit) {
        return m_offlineStore ? m_offlineStore->loadMessages(id, nullptr, limit) : QVector<Models::MessageItem>{};
    };
    hooks.senderName = [this](const Models::MessageItem& item) { return resolvedSenderName(item); };
    hooks.personName = [this](const QString& uid) { return uid == m_myUid ? m_userName : displayNameOf(uid); };
    m_sharedMedia = new SharedMedia(std::move(hooks), this);
}

void ZaloClient::wireProfile() {
    UserProfile::Hooks hooks{baseHooks()};
    hooks.account = [this]() { return UserProfile::Account{m_myUid, myCloudId(), m_userName, m_userAvatar, m_userPhone}; };
    hooks.person = [this](const QString& uid) {
        const Profile p = m_users.value(uid);
        return qMakePair(p.name, p.avatar);
    };
    hooks.group = [this](const QString& groupId) {
        const Profile p = m_groups.value(groupId);
        return UserProfile::Group{p.name, p.avatar, p.memberCount};
    };
    hooks.isFriend = [this](const QString& uid) { return m_friendIds.contains(uid); };
    hooks.isBlocked = [this](const QString& uid) { return m_blockList->contains(uid); };
    hooks.isOnline = [this](const QString& uid) { return m_onlineIds.contains(uid); };
    hooks.isInactive = [this](const QString& uid) { return m_inactiveIds.contains(uid); };
    hooks.isOfficial = [this](const QString& uid, const QString& name) { return isOfficialOrSystemAccount(uid, name); };
    hooks.pendingRequest = [this](const QString& uid) {
        for (const Models::ContactItem& c : m_friendRequests->incoming()) {
            if (c.id == uid) return 2;
        }
        for (const QVariant& v : m_friendRequests->sent()) {
            if (v.toMap().value("uid").toString() == uid) return 1;
        }
        return 0;
    };
    hooks.windowOpen = [this]() { return m_ui->showUserProfileModal(); };
    hooks.remember = [this](const QString& uid, const QString& name, const QString& avatar, const QJsonObject& profile) {
        if (!name.isEmpty()) {
            m_users[uid] = {name, avatar, 0};
            persistProfile(uid, false);
            if (m_conversationModel->contains(uid)) applyProfileToConversation(uid);
            m_groupMembersCache.clear();
            m_messageModel->refreshSenders();
        }
        noteAccountFlags(uid, profile);
    };
    hooks.downloadDir = [this]() { return m_files->directory(); };
    hooks.openQrForward = [this](const QString& path) {
        m_ui->openForward({QStringLiteral("qrImage"), {}, {}, L("Chia sẻ mã QR", "Share QR code"), {}, path});
    };
    m_profile = new UserProfile(std::move(hooks), this);
    connect(m_profile, &UserProfile::opened, m_ui, [this]() { m_ui->setShowUserProfileModal(true); });
    connect(m_profile, &UserProfile::myNameChanged, this, [this](const QString& name) { m_userName = name; });
    connect(m_profile, &UserProfile::myAvatarChanged, this, [this](const QString& avatar) {
        m_userAvatar = avatar;
        m_calls->setLocalUser(m_myUid, m_userName, m_userAvatar);
    });
    connect(m_profile, &UserProfile::myProfileChanged, this, &ZaloClient::userProfileChanged);
    connect(m_profile, &UserProfile::myProfileSaved, this, &ZaloClient::saveSession);
    connect(this, &ZaloClient::conversationStatusChanged, m_profile, &UserProfile::presenceChanged);
}

void ZaloClient::wireQrLogin() {
    QrLogin::Hooks hooks{baseHooks()};
    hooks.isLoggedIn = [this]() { return m_isLoggedIn; };
    hooks.isLoggingIn = [this]() { return m_isLoggingIn; };
    hooks.requestCode = [this]() { m_apiClient->generateQrToken(); };
    m_qrLogin = new QrLogin(std::move(hooks), this);
    connect(m_apiClient, &ZaloApiClient::qrTokenGenerated, m_qrLogin, &QrLogin::showCode);
    connect(m_apiClient, &ZaloApiClient::qrScanned, m_qrLogin, &QrLogin::showScanned);
}

void ZaloClient::wireModals() {
    using Platform::ScreenshotService;
    using Platform::UiState;
    const auto add = [this](auto* sender, auto changed, std::function<bool()> isOpen, std::function<void()> close) {
        connect(sender, changed, m_ui, &UiState::modalStateChanged);
        m_ui->addOverlay({std::move(isOpen), std::move(close)});
    };
    add(m_screenshot, &ScreenshotService::previewChanged,
        [this] { return m_screenshot->previewOpen(); }, [this] { m_screenshot->closePreview(); });
    add(this, &ZaloClient::syncPromptChanged,
        [this] { return m_showSyncPrompt; }, [this] { dismissSyncPrompt(false); });
    add(m_ui, &UiState::shortcutsHelpChanged,
        [this] { return m_ui->showShortcutsHelp(); }, [this] { m_ui->setShowShortcutsHelp(false); });
    add(m_ui, &UiState::userProfileModalChanged,
        [this] { return m_ui->showUserProfileModal(); }, [this] { emit m_ui->profileCloseRequested(); });
    add(m_ui, &UiState::myDocsProfileModalChanged,
        [this] { return m_ui->showMyDocsProfileModal(); }, [this] { m_ui->setShowMyDocsProfileModal(false); });
    add(m_polls, &PollBoard::dialogChanged,
        [this] { return m_polls->dialogId() > 0; }, [this] { emit m_ui->pollCloseRequested(); });
    add(m_ui, &UiState::bankAccountsModalChanged,
        [this] { return m_ui->showBankAccountsModal(); }, [this] { m_ui->closeBankAccounts(); });
    add(m_ui, &UiState::businessToolsModalChanged,
        [this] { return m_ui->showBusinessToolsModal(); }, [this] { m_ui->closeBusinessTools(); });
    add(m_labelManager, &LabelManager::manageOpenChanged,
        [this] { return m_labelManager->manageOpen(); }, [this] { m_labelManager->setManageOpen(false); });
    add(m_groupAdmin, &GroupAdmin::joinChanged,
        [this] { return m_groupAdmin->joinOpen(); }, [this] { m_groupAdmin->closeJoin(); });
    add(m_groupAdmin, &GroupAdmin::manageChanged,
        [this] { return m_groupAdmin->manageOpen(); }, [this] { m_groupAdmin->closeManage(); });
    add(m_ui, &UiState::groupCallPickerChanged,
        [this] { return !m_ui->groupCallPickerId().isEmpty(); }, [this] { m_ui->closeGroupCallPicker(); });
    add(m_ui, &UiState::createPollModalChanged,
        [this] { return m_ui->showCreatePollModal(); }, [this] { m_ui->closeCreatePollModal(); });
    add(m_ui, &UiState::forwardModalChanged,
        [this] { return m_ui->showForwardModal(); }, [this] { m_ui->closeForwardModal(); });
    add(m_ui, &UiState::createGroupModalChanged,
        [this] { return m_ui->showCreateGroupModal(); }, [this] { m_ui->closeCreateGroup(); });
    add(m_ui, &UiState::addFriendModalChanged,
        [this] { return m_ui->showAddFriendModal(); }, [this] { m_ui->closeAddFriend(); });
    add(m_ui, &UiState::settingsModalChanged,
        [this] { return m_ui->showSettingsModal(); }, [this] { m_ui->closeSettings(); });
    add(m_ui, &UiState::labelMembersChanged, [this] { return m_ui->labelMembersId() > 0; }, {});
}

void ZaloClient::wireFriendRequests() {
    FriendRequests::Hooks hooks{baseHooks()};
    hooks.accountUid = [this]() { return m_cachedUid.isEmpty() ? m_apiClient->session()->uid() : m_cachedUid; };
    hooks.isKnownContact = [this](const QString& uid) { return uid == m_myUid || m_friendIds.contains(uid); };
    hooks.viewingIncoming = [this]() {
        return m_currentNavigationTab == QLatin1String("contacts") && m_contactModel->activeCategory() == QLatin1String("invites");
    };
    m_friendRequests = new FriendRequests(std::move(hooks), this);
    const auto closeNotification = [this](const QString& uid) { m_notifications->close(QStringLiteral("friend_request:") + uid); };
    connect(m_friendRequests, &FriendRequests::arrived, this, &ZaloClient::showFriendRequestNotification);
    connect(m_friendRequests, &FriendRequests::incomingChanged, this, [this]() {
        for (const Models::ContactItem& item : m_friendRequests->incoming()) m_users[item.id] = {item.name, item.avatarUrl, 0};
        emit notificationSourcesChanged();
        rebuildContacts();
    });
    connect(m_friendRequests, &FriendRequests::accepted, this, [this, closeNotification](const QString& uid) {
        m_profile->setFriend(uid, true);
        closeNotification(uid);
        m_friendIds.insert(uid);
        rebuildContacts();
    });
    connect(m_friendRequests, &FriendRequests::rejected, this, [this, closeNotification](const QString& uid) {
        m_profile->setFriendRequestState(uid, 0);
        closeNotification(uid);
        rebuildContacts();
    });
    connect(m_friendRequests, &FriendRequests::cancelled, this, [this](const QString& uid) { m_profile->setFriendRequestState(uid, 0); });
    connect(m_friendRequests, &FriendRequests::groupJoined, this, [this]() { loadAccountData(); });
    connect(m_friendRequests, &FriendRequests::sentChanged, this, [this]() { m_social->setSentRequests(m_friendRequests->sent()); });
    connect(m_friendRequests, &FriendRequests::groupInvitesChanged, this, [this]() { m_social->setGroupInvites(m_friendRequests->groupInvites()); });
    connect(m_friendRequests, &FriendRequests::recommendationsChanged, this,
            [this]() { m_social->setFriendRecommendations(m_friendRequests->recommendations()); });
}

}
