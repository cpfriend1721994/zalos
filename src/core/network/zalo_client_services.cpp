#include "base/background_job.h"
#include "zalo_client_internal.h"
#include "app_preferences.h"
#include "bank_accounts.h"
#include "bank_cards.h"
#include "bank_catalog.h"
#include "bank_directory.h"
#include "base/app_settings.h"
#include "base/folder_message.h"
#include "base/text_fold.h"
#include "blocked_users.h"
#include "business_tools.h"
#include "call/call_bridge.h"
#include "composer_suggestions.h"
#include "conversation_actions.h"
#include "file_transfers.h"
#include "friend_book.h"
#include "friend_requests.h"
#include "gif_library.h"
#include "group_admin.h"
#include "held_notices.h"
#include "hidden_chats.h"
#include "label_manager.h"
#include "link_opener.h"
#include "linked_devices.h"
#include "media/voice_playback.h"
#include "media/voice_recorder.h"
#include "voice_dictation.h"
#include "media_saver.h"
#include "message_removal.h"
#include "message_scheduler.h"
#include "message_translator.h"
#include "models/cloud_items_model.h"
#include "models/emoji_catalog.h"
#include "models/message_search_model.h"
#include "models/message_splitter.h"
#include "models/recent_search_model.h"
#include "models/rich_composer.h"
#include "offline/data_transfer.h"
#include "offline/media_archive.h"
#include "people_finder.h"
#include "pin_board.h"
#include "platform/app_lock.h"
#include "platform/avatar_image_provider.h"
#include "platform/desktop_notifications.h"
#include "platform/file_picker.h"
#include "platform/screenshot_key.h"
#include "platform/screenshot_service.h"
#include "platform/shortcut_map.h"
#include "platform/sound_engine.h"
#include "platform/sound_preview.h"
#include "platform/storage_manager.h"
#include "platform/ui_state.h"
#include "poll_board.h"
#include "presence.h"
#include "qr_login.h"
#include "quick_messages.h"
#include "reaction_board.h"
#include "read_state.h"
#include "reminder_board.h"
#include "server_settings.h"
#include "shared_media.h"
#include "sticker_store.h"
#include "sync/mobile_history_sync.h"
#include "update_controller.h"
#include "user_profile.h"
#include "voice_transcriber.h"
#include "views/chat_controller_views.h"
#include "views/chat_composer_views.h"
#include "views/chat_pin_views.h"
#include "views/label_views.h"
#include "views/notification_center_views.h"
#include "views/social_views.h"
#include "zalo_api_client.h"
#include "zalo_session.h"

#include <QFile>
#include <QJsonDocument>
#include <QPointer>

#include <algorithm>
#include <memory>
#include <numeric>
#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {
constexpr const char* kTakeoverNotice = "system:takeover";
constexpr const char* kSessionExpiredNotice = "system:session-expired";
constexpr const char* kScheduledFailedNotice = "system:scheduled-failed";
constexpr const char* kScreenshotNotice = "system:screenshot";
}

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
    m_groupAdmin = registerService(new GroupAdmin(std::move(hooks), this));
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
        else markThreadReadOnly(id, QStringLiteral("left"), QDateTime::currentMSecsSinceEpoch());
    });
}

void ZaloClient::wireQuickMessages() {
    m_quickMessages = registerService(new QuickMessages(baseHooks(), this));
}

void ZaloClient::wirePolls() {
    PollBoard::Hooks hooks{baseHooks()};
    hooks.myUid = [this]() { return m_myUid; };
    hooks.managesGroup = [this](const QString& groupId) {
        const auto roster = m_groupRosters.constFind(groupId);
        return roster != m_groupRosters.cend() && roster->isManagedBy(m_myUid);
    };
    hooks.person = [this](const QString& uid) {
        return uid == m_myUid ? qMakePair(m_userName, m_userAvatar) : qMakePair(displayNameOf(uid), avatarOf(uid));
    };
    m_polls = registerService(new PollBoard(std::move(hooks), this));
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
    m_people = registerService(new PeopleFinder(std::move(hooks), this));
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
    m_blockList = registerService(new BlockedUsers(std::move(hooks), this));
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
}

void ZaloClient::wireHeldNotices() {
    HeldNotices::Hooks hooks{baseHooks()};
    hooks.fetchPoints = [this](const QStringList& groups, const QStringList& users, HeldNotices::PointsDone done) {
        m_readState->fetchPoints(groups, users, std::move(done));
    };
    hooks.stillUnread = [this](const HeldNotice& held) { return heldStillUnread(held); };
    hooks.announce = [this](const QVector<HeldNotice>& notices, bool soundAllowed) { return announceHeld(notices, soundAllowed); };
    m_heldNotices = registerService(new HeldNotices(std::move(hooks), this));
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
    m_reactionBoard = registerService(new ReactionBoard(std::move(hooks), this));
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
    m_removal = registerService(new MessageRemoval(std::move(hooks), this));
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
    m_sharedMedia = registerService(new SharedMedia(std::move(hooks), this));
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
    hooks.isOnline = [this](const QString& uid) { return m_presence->isOnline(uid); };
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
    hooks.knownFullAvatar = [this](const QString& uid) { return fullAvatarOf(uid); };
    hooks.rememberFullAvatar = [this](const QString& uid, const QString& url, const QString& thumb) {
        rememberFullAvatar(uid, url, thumb);
    };
    hooks.downloadDir = [this]() { return m_files->directory(); };
    hooks.openQrForward = [this](const QString& path) {
        m_ui->openForward({QStringLiteral("qrImage"), {}, {}, L("Chia sẻ mã QR", "Share QR code"), {}, path});
    };
    m_profile = registerService(new UserProfile(std::move(hooks), this));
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
    m_qrLogin = registerService(new QrLogin(std::move(hooks), this));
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
    m_friendRequests = registerService(new FriendRequests(std::move(hooks), this));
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

bool ZaloClient::ensureChatOpen() {
    if (!m_currentConvId.isEmpty()) return true;
    if (!myCloudId().isEmpty()) {
        openMyCloud();
    } else if (!m_conversationModel->conversations().isEmpty()) {
        const auto first = m_conversationModel->conversations().first();
        selectConversation(first.id, first.name, first.avatarUrl);
    }
    return !m_currentConvId.isEmpty();
}

void ZaloClient::wireUiAndLogin() {
    m_ui = new Platform::UiState(this);
    m_screenshot = new Platform::ScreenshotService(this);
    connect(this, &ZaloClient::appLanguageChanged, this, [this]() {
        if (m_screenshot) m_screenshot->setLanguage(m_appLanguage);
    });
    connect(m_screenshot, &Platform::ScreenshotService::hideWindowRequested, this, &ZaloClient::requestHideForScreenshot);
    connect(m_screenshot, &Platform::ScreenshotService::restoreWindowRequested, this, &ZaloClient::requestRestoreAfterScreenshot);
    connect(m_screenshot, &Platform::ScreenshotService::noticeRequested, this, &ZaloClient::notice);
    connect(m_screenshot, &Platform::ScreenshotService::sendFileRequested, this, [this](const QString& path) {
        if (!canSendFiles()) {
            m_screenshot->keepPreview();
            return;
        }
        if (m_currentConvId.isEmpty()) {
            m_ui->openForward({QStringLiteral("screenshot"), {}, {}, L("Ảnh chụp màn hình", "Screenshot"), {}, path});
            return;
        }
        setCurrentNavigationTab(QStringLiteral("messages"));
        sendFile(path);
    });
    connect(m_screenshot, &Platform::ScreenshotService::addToDraftRequested, this, [this](const QString& path) {
        const bool chatAlreadyActive = (m_currentNavigationTab == QLatin1String("messages") && !m_currentConvId.isEmpty());
        if (!ensureChatOpen()) {
            emit notice(L("Hãy chọn một cuộc trò chuyện để đính kèm ảnh.", "Select a conversation to attach the image."));
            return;
        }
        setCurrentNavigationTab(QStringLiteral("messages"));
        const QVariantMap item = fileInfoForUrl(path);
        if (chatAlreadyActive) {
            emit clipboardAttachmentsReady({item});
        } else {
            m_pendingDraftAttachments.append(item);
        }
        emit notice(L("Đã đưa ảnh chụp vào ô soạn thảo", "Added screenshot to composer"));
    });
    m_voicePlayback = new Media::VoicePlayback(this);
    m_voicePlayback->setNextLookup([this](const QString& msgId) { return nextVoiceAfter(msgId); });
    m_voicePlayback->setLocalPathLookup([this](const QString& url) {
        return m_mediaArchive ? m_mediaArchive->localPathForUrl(url) : QString();
    });
    m_voicePlayback->setLocalizer([this](const QString& vi, const QString& en) { return L(vi, en); });
    connect(m_voicePlayback, &Media::VoicePlayback::notice, this, &ZaloClient::notice);
    connect(m_voicePlayback, &Media::VoicePlayback::fallbackOpenRequested, this,
            [this](const QString& url, const QString& fileName, const QString& goneText) {
                m_files->openRemote(url, fileName, goneText, true);
            });
    QObject::connect(this, &QObject::destroyed, [](QObject* gone) {
        if (static_cast<QObject*>(s_instance) == gone) {
            s_instance = nullptr;
            Platform::AvatarImageProvider::setLocalMediaResolver({});
        }
    });
    QPointer<ZaloClient> pickerOwner(this);
    Platform::FilePicker::setUnavailableHandler([pickerOwner]() {
        if (!pickerOwner) return;
        emit pickerOwner->notice(pickerOwner->L(
            "Không mở được hộp thoại chọn tệp. Hãy cài gói xdg-desktop-portal-gtk, zenity hoặc kdialog rồi thử lại.",
            "Couldn't open the file chooser. Install the xdg-desktop-portal-gtk, zenity or kdialog package and try again."));
    });
    m_conversationModel = new Models::ConversationModel(this);
    m_conversationModel->setCategoryFilter(QString());
    m_messageModel = new Models::MessageModel(this);
    m_contactModel = new Models::ContactModel(this);
    m_offlineStore = new Offline::ZaloOfflineStore(this);
    m_apiClient = new ZaloApiClient(this);

    m_userLookupTimer = new QTimer(this);
    m_userLookupTimer->setSingleShot(true);
    m_userLookupTimer->setInterval(400);
    connect(m_userLookupTimer, &QTimer::timeout, this, &ZaloClient::resolveUnknownUsers);
    m_compositeLookupTimer = new QTimer(this);
    m_compositeLookupTimer->setSingleShot(true);
    m_compositeLookupTimer->setInterval(400);
    connect(m_compositeLookupTimer, &QTimer::timeout, this, &ZaloClient::lookupCompositeMembers);
    m_messageModel->setSenderResolver([this](const QString& uid) {
        return qMakePair(displayNameOf(uid), m_users.value(uid).avatar);
    });
    m_messageModel->setAvatarResolver([this](const QString& uid) { return avatarOf(uid); });
    m_messageModel->setBankTextTest([this](const QString& text) {
        return m_bankDirectory && !BankCatalog::findPayableHints(text, m_bankDirectory->banks()).isEmpty();
    });
    connect(this, &ZaloClient::mediaTooLargeChanged, m_messageModel, &Models::MessageModel::refreshMediaTooLarge);
    connect(m_messageModel, &QAbstractItemModel::rowsInserted, this,
            [this](const QModelIndex&, int first, int last) { queueUnknownSenders(first, last); });
    connect(m_messageModel, &QAbstractItemModel::modelReset, this,
            [this]() { queueUnknownSenders(0, m_messageModel->rowCount() - 1); });

    connect(m_apiClient, &ZaloApiClient::qrConfirmed, this, [this]() {
        m_isLoggingIn = true;
        emit loginStateChanged();
        setLoginStatus(L("Đã xác nhận trên điện thoại. Đang đăng nhập...", "Confirmed on your phone. Signing in..."), false);
    });
    connect(m_apiClient, &ZaloApiClient::qrDeclined, this, [this]() {
        setLoginStatus(L("Đăng nhập đã bị từ chối trên điện thoại.", "The sign-in was declined on your phone."), true);
        m_qrLogin->refresh();
    });
    connect(m_apiClient, &ZaloApiClient::qrExpired, this, [this]() {
        if (!m_isLoggedIn) m_qrLogin->refresh();
    });
    connect(m_apiClient, &ZaloApiClient::qrFailed, this, [this](const QString& reason) {
        m_qrLogin->dropImage();
        setLoginStatus(L("Không tải được mã QR. Vui lòng kiểm tra kết nối mạng rồi bấm \"Lấy mã mới\".",
                         "Couldn't load the QR code. Check your connection and press \"Get new code\"."), true);
    });

    connect(m_apiClient, &ZaloApiClient::savedSessionUnavailable, this, &ZaloClient::onSavedSessionUnavailable);
    connect(m_apiClient, &ZaloApiClient::credentialsUnavailable, this, [this](const QString& reason) {
        m_isLoggingIn = false;
        emit loginStateChanged();
        QString msg;
        if (reason == "no_secret_key") {
            msg = L("Không đọc được khóa bảo mật của trình duyệt. Hãy mở khóa ví/khóa hệ thống rồi thử lại.",
                    "Couldn't read the browser's encryption key. Unlock your system keyring and try again.");
        } else if (reason == "no_device_id") {
            msg = L("Không tìm thấy mã thiết bị Zalo Web trong trình duyệt. Hãy mở chat.zalo.me một lần rồi thử lại.",
                    "No Zalo Web device id found in the browser. Open chat.zalo.me once and try again.");
        } else {
            msg = L("Không tìm thấy phiên Zalo Web đang đăng nhập trong trình duyệt.",
                    "No signed-in Zalo Web session was found in your browser.");
        }
        setLoginStatus(msg, true);
    });
}

void ZaloClient::wireSession(ZaloSession* session) {
    connect(session, &ZaloSession::loggedIn, this, &ZaloClient::onSessionLoggedIn);
    connect(session, &ZaloSession::loginFailed, this, &ZaloClient::onSessionLoginFailed);
    connect(session, &ZaloSession::loginUnavailable, this, &ZaloClient::onSessionLoginUnavailable);
    m_restoreRetryTimer = new QTimer(this);
    m_restoreRetryTimer->setSingleShot(true);
    connect(m_restoreRetryTimer, &QTimer::timeout, this, [this]() {
        if (m_isLoggedIn || !m_restoringSession) return;
        setLoginStatus(L("Đang kết nối tới máy chủ...", "Connecting to the server..."), false);
        if (!m_apiClient->restoreSavedSession(m_appLanguage)) onSessionLoginFailed(QStringLiteral("no_credentials"));
    });
    watchConnectivity();
    connect(session, &ZaloSession::messagesReceived, this, &ZaloClient::handleIncomingMessages);
    connect(this, &ZaloClient::currentConversationChanged, this, [this]() { m_reactionBoard->refreshUnread(); });
    connect(session, &ZaloSession::seenReceived, this, &ZaloClient::handleSeen);
    connect(session, &ZaloSession::deliveredReceived, this, &ZaloClient::handleDeliveredReceipt);
    connect(session, &ZaloSession::deliveredTsReceived, this, &ZaloClient::handleDeliveredTsReceipt);
    connect(session, &ZaloSession::friendEventReceived, this, [this](const QString& act, const QJsonValue& data) {
        const QJsonObject obj = data.toObject();
        const QString fromUid = idOf(obj.value(QStringLiteral("fromUid")));
        const QString toUid = idOf(obj.value(QStringLiteral("toUid")));
        if (act == QLatin1String("req_v2")) {
            if (!fromUid.isEmpty() && fromUid != m_myUid
                && (toUid.isEmpty() || toUid == m_myUid)
                && !m_friendIds.contains(fromUid)) {
                m_friendRequests->expect(fromUid);
            }
            m_friendRequests->refreshSent();
        } else if (act == QLatin1String("undo_req") || act == QLatin1String("reject") || act == QLatin1String("add")) {
            const QString targetUid = !fromUid.isEmpty() ? fromUid : idOf(data);
            if (!targetUid.isEmpty()) {
                m_friendRequests->withdraw(targetUid);
                if (m_notifications) m_notifications->close(QStringLiteral("friend_request:") + targetUid);
            }
            if (act != QLatin1String("add")) m_friendRequests->refreshSent();
        }
        m_friendRequests->refresh();
        m_friendEventDebounce->start();
    });
    connect(session, &ZaloSession::mobileSyncControlReceived, this, &ZaloClient::handleMobileSyncControl);
    connect(session, &ZaloSession::friendListChanged, this, [this]() {
        if (m_friendEventDebounce) m_friendEventDebounce->start();
    });
    connect(session, &ZaloSession::cloudPushReceived, this, [this]() {
        if (m_cloudPushDebounce) m_cloudPushDebounce->start();
    });
}

void ZaloClient::wireHistorySync(ZaloSession* session) {
    m_historySync = new Sync::MobileHistorySync(session, this);
    connect(session, &ZaloSession::syncV2RequestAcked, m_historySync, &Sync::MobileHistorySync::onV2RequestAcked);
    connect(session, &ZaloSession::syncV2RequestSent, m_historySync, &Sync::MobileHistorySync::onV2RequestSent);
    connect(session, &ZaloSession::realtimeStateChanged, m_historySync, &Sync::MobileHistorySync::onRealtimeStateChanged);
    m_historySync->setStoreHooks(
        [this](const QString& key) { return cacheUsable() ? m_offlineStore->metaValue(key) : QString(); },
        [this](const QString& key, const QString& value) {
            if (cacheUsable()) m_offlineStore->setMetaValue(key, value);
        });
    m_historySync->setCheckpointStore(
        [this]() { return cacheUsable() ? m_offlineStore->syncCheckpoints() : QHash<QString, qint64>{}; },
        [this](const QHash<QString, qint64>& marks) {
            if (cacheUsable()) m_offlineStore->saveSyncCheckpoints(marks);
        });
    connect(m_historySync, &Sync::MobileHistorySync::stateChanged, this,
            [this, session](int state, const QString& status, int progress) {
                setMobileSyncState(state, status, progress);
                const bool ended = state == Sync::MobileHistorySync::Idle || state == Sync::MobileHistorySync::Done
                                   || state == Sync::MobileHistorySync::Failed;
                if (ended && std::exchange(m_phoneImportedRows, false)) {
                    session->requestOldReactions(false);
                    session->requestOldReactions(true);
                }
                if (state == Sync::MobileHistorySync::Idle) refreshPhoneImportedThreads();
                if (state == Sync::MobileHistorySync::Done || state == Sync::MobileHistorySync::Failed) {
                    refreshPhoneImportedThreads();
                    emit notice(status);
                    releaseFreedMemory();
                }
            });
    connect(m_historySync, &Sync::MobileHistorySync::messagesImported, this,
            [this](const QJsonArray& imported, bool isGroup) {
                if (!imported.isEmpty()) m_phoneImportedRows = true;
                int alreadySaved = 0;
                QHash<QString, QString> senderFixes;
                const QJsonArray fresh =
                    m_offlineStore ? Sync::MobileHistorySync::withoutSavedMessages(
                                         imported,
                                         m_offlineStore->savedMessageSenders(Sync::MobileHistorySync::messageIdsOf(imported)),
                                         m_historySync->importingFromV2(), &alreadySaved, &senderFixes)
                                   : imported;
                const QJsonArray messages = withoutServerCopies(fresh, isGroup, &alreadySaved);
                const int sendersFixed = applyCorrectedSenders(senderFixes);
                const auto before = m_offlineStore ? m_offlineStore->saveStats() : Offline::ZaloOfflineStore::SaveStats{};
                const QHash<QString, int> dropsBefore = m_ingestDrops;
                if (!messages.isEmpty()) {
                    m_phoneImporting = true;
                    handleIncomingMessages(messages, isGroup, true);
                    m_phoneImporting = false;
                }
                QHash<QString, int> dropsDelta;
                if (alreadySaved > 0) dropsDelta.insert(QStringLiteral("already_saved"), alreadySaved);
                if (sendersFixed > 0) dropsDelta.insert(QStringLiteral("sender_fixed"), sendersFixed);
                for (auto it = m_ingestDrops.cbegin(); it != m_ingestDrops.cend(); ++it) {
                    const int d = it.value() - dropsBefore.value(it.key());
                    if (d > 0) dropsDelta.insert(it.key(), d);
                }
                m_historySync->recordIngestDelta(dropsDelta);
                if (!m_offlineStore) return;
                const auto after = m_offlineStore->saveStats();
                m_historySync->recordStoreDelta(after.inserted - before.inserted, after.updated - before.updated,
                                                after.deduped - before.deduped, after.failed - before.failed);
            });
    connect(session, &ZaloSession::readPointsReceived, this, &ZaloClient::applyReadPoints);
    connect(session, &ZaloSession::controlReceived, this, &ZaloClient::handleSyncControl);
}

void ZaloClient::wireServices() {
    m_labelDebounce = new QTimer(this);
    m_labelDebounce->setSingleShot(true);
    m_labelDebounce->setInterval(1000);
    connect(m_labelDebounce, &QTimer::timeout, this, &ZaloClient::loadLabels);
    m_memoryTrimTimer = new QTimer(this);
    m_memoryTrimTimer->setSingleShot(true);
    m_memoryTrimTimer->setInterval(1500);
    connect(m_memoryTrimTimer, &QTimer::timeout, this, &ZaloClient::memoryTrimRequested);
    m_profileRefreshTimer = new QTimer(this);
    m_profileRefreshTimer->setInterval(15 * 60 * 1000);
    connect(m_profileRefreshTimer, &QTimer::timeout, this, [this]() {
        if (!m_isLoggedIn || !m_windowVisible) return;
        m_lastProfileRefreshMs = QDateTime::currentMSecsSinceEpoch();
        loadAccountData(true);
        loadAliases();
        m_readState->scheduleSync();
    });
    m_groupLookupTimer = new QTimer(this);
    m_groupLookupTimer->setSingleShot(true);
    m_groupLookupTimer->setInterval(50);
    connect(m_groupLookupTimer, &QTimer::timeout, this, [this]() {
        if (!m_isLoggedIn || m_pendingGroupLookups.isEmpty()) return;
        QStringList batch;
        for (auto it = m_pendingGroupLookups.begin(); it != m_pendingGroupLookups.end() && batch.size() < kGroupInfoBatch;) {
            const QString id = *it;
            it = m_pendingGroupLookups.erase(it);
            if (!m_groups.contains(id) && !m_groupLookupInFlight.contains(id)) {
                m_groupLookupInFlight.insert(id);
                batch.append(id);
            }
        }
        if (!batch.isEmpty()) loadGroupInfo(batch);
        if (!m_pendingGroupLookups.isEmpty()) m_groupLookupTimer->start();
    });
    m_controlRefreshTimer = new QTimer(this);
    m_controlRefreshTimer->setSingleShot(true);
    m_controlRefreshTimer->setInterval(300);
    connect(m_controlRefreshTimer, &QTimer::timeout, this, [this]() {
        if (!m_isLoggedIn) {
            m_controlRefreshPending = 0;
            return;
        }
        const int pending = std::exchange(m_controlRefreshPending, 0);
        if (pending & RefreshAlias) loadAliases();
        if (pending & RefreshAccount) loadAccountData();
        if (pending & RefreshPresence) m_presence->refresh();
        if (pending & RefreshMute) m_conversationActions->requestMuteSnapshot();
        if (pending & RefreshArchived) m_conversationActions->loadArchivedChats();
        if (pending & RefreshAutoDelete) m_conversationActions->loadAutoDeleteSettings();
        if (pending & RefreshServerSettings) m_serverSettings->loadServerSettings();
        if (pending & RefreshQuickMessages) m_quickMessages->load();
    });

    m_scheduler = new MessageScheduler(this);
    m_scheduler->setReadyCheck([this]() { return m_isLoggedIn && m_isConnected; });
    m_scheduler->setSender([this](const QString& convId, bool isGroup, const QString& text, const QJsonArray& mentions,
                                  int skipParts, MessageScheduler::Done done) {
        QVector<Models::MessagePiece> parts = Models::MessageSplitter::split(text, isGroup ? mentions : QJsonArray(), {});
        parts.remove(0, qMin<qsizetype>(skipParts, parts.size()));
        sendPlainChain(convId, isGroup, std::move(parts), std::move(done), skipParts);
    });
    connect(m_scheduler, &MessageScheduler::changed, this, &ZaloClient::scheduledMessagesChanged);
    connect(m_scheduler, &MessageScheduler::sendFailed, this, [this](const QString& error) {
        failNotice("Tin nhắn hẹn giờ chưa gửi được: ", "A scheduled message failed: ", error);
        notifyWhenAway(QLatin1String(kScheduledFailedNotice),
                       L("Có tin nhắn hẹn giờ chưa gửi được. Mở Zalos để xem và gửi lại.",
                         "A scheduled message wasn't sent. Open Zalos to check it and send it again."));
    });

    m_sound = new Platform::SoundEngine(this);
    m_soundPreview = new Platform::SoundPreview(m_sound, this);

    m_shortcuts = new Platform::ShortcutMap(this);
    m_screenshotShortcut = new Views::ShortcutKeysView(this);
    m_screenshotShortcut->apply(m_shortcuts->keys(QStringLiteral("app.screenshot")));
    m_chatSearchShortcut = new Views::ShortcutKeysView(this);
    m_chatSearchShortcut->apply(m_shortcuts->keys(QStringLiteral("chat.search")));
    m_appLock = new Platform::AppLock(this);
    wireScreenshotKey();
    wireLinks();
    m_windowViewing = m_windowActive && !m_appLock->locked();
    connect(m_appLock, &Platform::AppLock::lockedChanged, this, &ZaloClient::syncViewing);
    connect(m_appLock, &Platform::AppLock::lockedChanged, this, &ZaloClient::restoreLastChat, Qt::QueuedConnection);
    connect(this, &ZaloClient::loginStateChanged, this, &ZaloClient::restoreLastChat, Qt::QueuedConnection);
    m_updates = new UpdateController([this](const QString& vi, const QString& en) { return L(vi, en); }, this);
    m_storage = new Platform::StorageManager(this);
    m_mediaArchive = new Offline::MediaArchive(this);
    connect(this, &ZaloClient::currentConversationChanged, this, &ZaloClient::currentConversationDetailsChanged);
    connect(this, &ZaloClient::currentConversationChanged, this, &ZaloClient::currentConversationFlagsChanged);
    wireFiles();
    m_dataTransfer = new Offline::DataTransfer(m_offlineStore, m_mediaArchive, this);
    m_dataTransfer->setAppVersion(appVersion());
    m_dataTransfer->setPcKeyProvider([this](const QString& owner, Offline::DataTransfer::PcKeyResult done) {
        auto* activeSession = m_isLoggedIn && !m_isOfflineMode ? m_apiClient->session() : nullptr;
        if (activeSession) activeSession->fetchPcBackupKey(owner, std::move(done));
        else done({});
    });
    m_dataTransfer->setHiddenThreadsProvider([this]() { return m_hiddenChats->threads(); });
    m_offlineStore->setArchivedLookup(archivedUrl());
    m_dataTransfer->setAttachmentsRestoredHook([this](const QVector<Offline::ZaloOfflineStore::AttachmentCandidate>& restored) {
        for (const auto& item : restored)
            m_messageModel->setAttachment(item.convId, item.messageId, item.mediaUrl, item.href, item.fileSize);
    });
    m_dataTransfer->setImportRefreshHook([this](bool outdatedParses) {
        if (!m_offlineStore || !m_offlineStore->isDatabaseOpen()) return;
        hydrateProfilesFromStore();
        hydrateConversations();
        if (outdatedParses) m_offlineStore->setMetaValue(QStringLiteral("parse_version"), QStringLiteral("0"));
        migrateCachedParses();
        if (!m_currentConvId.isEmpty()) {
            m_cacheMerged.remove(m_currentConvId);
            mergeCachedThreadAsync(m_currentConvId);
        }
    });
    {
        QPointer<Offline::MediaArchive> archive(m_mediaArchive);
        Platform::AvatarImageProvider::setLocalMediaResolver([archive](const QString& url) {
            return archive ? archive->localPathForUrl(url) : QString();
        });
    }
    connect(m_mediaArchive, &Offline::MediaArchive::mediaArchived, m_storage, &Platform::StorageManager::usageChanged);
    connect(m_dataTransfer, &Offline::DataTransfer::exportFinished, this, [this](bool, const QString&, const QString& msg) {
        if (!msg.isEmpty()) emit notice(msg);
    });
    connect(m_dataTransfer, &Offline::DataTransfer::importFinished, this, [this](bool, int, int mediaAdded, const QString& msg) {
        if (mediaAdded > 0) emit m_storage->usageChanged();
        emit notificationSourcesChanged();
        if (!msg.isEmpty()) emit notice(msg);
    });
}

void ZaloClient::wireScreenshotKey() {
    m_screenshotKey = new Platform::ScreenshotKey([this](const QString& vi, const QString& en) { return L(vi, en); }, this);
    m_screenshotKey->setPreferredKeys(m_shortcuts->primaryText(QStringLiteral("app.screenshot")));
    connect(m_screenshotKey, &Platform::ScreenshotKey::notice, this, &ZaloClient::notice);
    connect(m_screenshotKey, &Platform::ScreenshotKey::pressed, this, &ZaloClient::captureFromKey);
    connect(this, &ZaloClient::appLanguageChanged, m_screenshotKey, &Platform::ScreenshotKey::changed);
    connect(m_screenshot, &Platform::ScreenshotService::stateChanged, this, [this]() {
        if (!m_capturingFromKey) return;
        if (m_screenshot->busy()) {
            if (m_screenshot->countdownSeconds() == 1) m_notifications->close(QLatin1String(kScreenshotNotice));
            return;
        }
        QMetaObject::invokeMethod(this, &ZaloClient::finishCaptureFromKey, Qt::QueuedConnection);
    });
    connect(m_screenshot, &Platform::ScreenshotService::noticeRequested, this, [this](const QString& text) {
        const bool waiting = m_screenshot->busy() && m_screenshot->countdownSeconds() == 0;
        if (m_capturingFromKey && !m_windowViewing && !waiting && !m_screenshot->previewOpen())
            showSystemNotification(QLatin1String(kScreenshotNotice), text);
    });
}

void ZaloClient::captureFromKey(const QString& activationToken) {
    if (m_screenshot->busy()) return;
    const bool signedIn = m_isLoggedIn || m_isOfflineMode;
    if (!signedIn || m_appLock->locked() || m_screenshot->previewOpen()) {
        if (!signedIn && !m_restoringSession && !m_appLock->locked())
            emit notice(L("Đăng nhập Zalos để chụp màn hình.", "Sign in to Zalos to take a screenshot."));
        emit windowActivationRequested(activationToken);
        return;
    }
    m_captureActivationToken = activationToken;
    m_capturingFromKey = true;
    requestScreenshot(false);
}

void ZaloClient::finishCaptureFromKey() {
    if (!m_capturingFromKey || m_screenshot->busy()) return;
    m_capturingFromKey = false;
    const QString token = std::exchange(m_captureActivationToken, QString());
    if (!m_screenshot->previewOpen()) return;
    if (m_appLock->locked() || !(m_isLoggedIn || m_isOfflineMode)) m_screenshot->closePreview();
    emit windowActivationRequested(token);
}

void ZaloClient::wireLinks() {
    LinkOpener::Hooks hooks{baseHooks()};
    hooks.locked = [this]() { return m_appLock->locked(); };
    hooks.mapProvider = [this]() { return m_settings->mapProvider(); };
    hooks.copyText = [this](const QString& text) { copyText(text); };
    hooks.showAppOnlyLink = [this](const QString& url, const QString& title, const QString& thumb) {
        emit appOnlyLinkRequested(url, title, thumb);
    };
    hooks.joinGroup = [this](const QString& link) { m_groupAdmin->openJoin(link); };
    hooks.createGroup = [this]() {
        setCurrentNavigationTab(QStringLiteral("messages"));
        m_ui->openCreateGroup();
    };
    hooks.openThread = [this](const QString& id) {
        if (m_conversationModel->contains(id) || m_groupIds.contains(id) || m_users.contains(id)) {
            const Profile p = isGroupThread(id) ? m_groups.value(id) : m_users.value(id);
            openConversationWithContact(id, p.name, p.avatar);
        } else {
            viewProfile(id);
        }
    };
    hooks.openPerson = [this](const QString& key, bool byPhone, bool chat) { m_people->openFromLink(key, byPhone, chat); };
    m_links = registerService(new LinkOpener(std::move(hooks), this));
    connect(m_appLock, &Platform::AppLock::lockedChanged, m_links, &LinkOpener::flushPendingDeepLink);
    connect(this, &ZaloClient::loginStateChanged, m_links, &LinkOpener::flushPendingDeepLink, Qt::QueuedConnection);
}

void ZaloClient::wireSocialServices() {
    m_serverSettings = registerService(new ServerSettings(baseHooks(), m_conversationModel, this));
    wirePresence();
    wireFriendBook();
    wireGroupAdmin();
    wireQuickMessages();
    m_social = new Views::SocialViews(this);
    wireFriendRequests();
    wirePolls();
    wirePeople();
    wireBlockList();
    wireReadState();
    wireHeldNotices();
    wireReactionBoard();
    wireRemoval();
    wireSharedMedia();
    wireProfile();
    wireQrLogin();
    wireGroupViews();
    m_composer = new Models::RichComposer(this);
    connect(m_composer, &Models::RichComposer::limitExceeded, this, &ZaloClient::noticeTextTooLong);
    m_chatController = new Views::ChatController(this);
    wireLabels();
    wireConversationActions();
    wireBankAccounts();
    wireBankCards();
    wireVoiceTranscriber();
    wireBusinessTools();
    wireStickers();
    wireSuggestions();
    wirePinBoard();
    wireMessageSearch();
    wirePeopleSearch();
    wireHiddenChats();
    wireRecentSearches();
    wireSearchGroupPictures();
    wireReminders();
    m_notificationCenter = new Views::NotificationCenterModel(this, this);
    m_devices = registerService(new LinkedDevices(baseHooks(), this));
    m_gifs = registerService(new GifLibrary(baseHooks(), this));
    wireConversationChanges();
}

void ZaloClient::wireGroupViews() {
    connect(m_groupAdmin, &GroupAdmin::pendingChanged, this, [this] { m_social->setGroupPending(m_groupAdmin->pending()); });
    connect(m_groupAdmin, &GroupAdmin::blockedChanged, this, [this] { m_social->setGroupBlocked(m_groupAdmin->blocked()); });
    connect(m_groupAdmin, &GroupAdmin::pendingCountChanged, this, [this](const QString& id) {
        if (id.isEmpty() || id == m_currentConvId) emit currentGroupPendingCountChanged();
    });
    connect(this, &ZaloClient::currentConversationChanged, this, &ZaloClient::currentGroupPendingCountChanged);
    connect(this, &ZaloClient::composerStateChanged, this, &ZaloClient::currentGroupPendingCountChanged);
    connect(m_groupAdmin, &GroupAdmin::joinChanged, this, [this] { m_social->setGroupPreview(m_groupAdmin->preview()); });
    connect(m_groupAdmin, &GroupAdmin::settingsChanged, this, [this] {
        m_social->setGroupSettings(m_groupAdmin->settings());
        if (!m_currentConvId.isEmpty()) emit composerStateChanged();
    });
}

void ZaloClient::wireLabels() {
    LabelManager::Hooks hooks{baseHooks()};
    hooks.isGroup = [this](const QString& id) { return isGroupThread(id); };
    hooks.apply = [this](const QHash<QString, QVariantMap>& map) { m_conversationModel->applyLabels(map); };
    hooks.persist = [this](const QJsonObject& snapshot) {
        if (m_offlineStore) {
            m_offlineStore->setMetaValue(
                QStringLiteral("labels_cache"),
                QString::fromUtf8(QJsonDocument(snapshot).toJson(QJsonDocument::Compact)));
        }
    };
    m_labelManager = registerService(new LabelManager(std::move(hooks), this));
    m_labelRows = new Views::LabelRowsView(m_labelManager, this);
}

void ZaloClient::wireBankAccounts() {
    m_bankDirectory = new BankDirectory(this);
    m_translator = new MessageTranslator(
        [](const QString& key, const QString& value) { AppSettings::setValue(key, value); }, this);
    m_bankAccounts = registerService(new BankAccounts(baseHooks(), m_bankDirectory, this));
}

void ZaloClient::wireBankCards() {
    BankCards::Hooks hooks{baseHooks()};
    hooks.currentConversation = [this]() { return m_currentConvId; };
    hooks.openThreads = [this]() {
        QStringList threads = m_residentThreads;
        if (!m_currentConvId.isEmpty() && !threads.contains(m_currentConvId)) threads.append(m_currentConvId);
        return threads;
    };
    hooks.isGroup = [this](const QString& id) { return isGroupThread(id); };
    hooks.cacheUsable = [this]() { return cacheUsable(); };
    hooks.newOutgoing = [this](const QString& id) { return newLocalOutgoingItem(id, QDateTime::currentMSecsSinceEpoch()); };
    hooks.rawMessage = [this](const QString& msgId) { return rawMessage(msgId); };
    hooks.rememberRaw = [this](const QString& msgId, const QJsonObject& raw) { m_rawMessages.insert(msgId, raw); };
    hooks.fetchBytes = [this](const QString& url, std::function<void(const QByteArray&, const QString&)> done) {
        m_files->fetchBytes(url, std::move(done));
    };
    m_bankCards = registerService(new BankCards(std::move(hooks), m_bankAccounts, m_bankDirectory, m_messageModel,
                                                m_conversationModel, m_offlineStore, this));
}

void ZaloClient::wireVoiceTranscriber() {
    VoiceTranscriber::Hooks hooks{baseHooks()};
    hooks.isRecalled = [this](const QString& msgId) {
        const auto& thread = m_messageModel->threadOf(threadOfMessage(msgId));
        return std::any_of(thread.cbegin(), thread.cend(),
                           [&msgId](const Models::MessageItem& item) { return item.isRecalled && item.id == msgId; });
    };
    m_voiceTranscriber = registerService(new VoiceTranscriber(std::move(hooks), this));
    connect(this, &ZaloClient::loginStateChanged, m_voiceTranscriber, &VoiceTranscriber::refreshAvailability);
    connect(m_apiClient->session(), &ZaloSession::controlReceived, m_voiceTranscriber, &VoiceTranscriber::handleControl);
    connect(m_messageModel, &QAbstractItemModel::dataChanged, m_voiceTranscriber,
            [this](const QModelIndex&, const QModelIndex&, const QList<int>& roles) {
                if (roles.contains(Models::MessageModel::IsRecalledRole)) m_voiceTranscriber->dropRecalled();
            });
}

void ZaloClient::wireConversationActions() {
    ConversationActions::Hooks hooks{baseHooks()};
    hooks.network = [this]() { return m_apiClient->session(); };
    hooks.myUid = [this]() { return m_myUid; };
    hooks.currentConversation = [this]() { return m_currentConvId; };
    hooks.isGroup = [this](const QString& id) { return isGroupThread(id); };
    hooks.isHidden = [this](const QString& id) { return isConversationHidden(id); };
    hooks.isReadOnly = [this](const QString& id) { return isThreadReadOnly(id); };
    hooks.historyLoaded = [this](const QString& id) {
        return id == m_currentConvId || (m_cacheMerged.contains(id) && !m_cacheMergeWaiters.contains(id));
    };
    hooks.rawMessage = [this](const QString& msgId) { return rawMessage(msgId); };
    hooks.ensureConversation = [this](const QString& id, bool isGroup) { ensureConversation(id, isGroup); };
    hooks.sendSeen = [this](const QString& id, bool isGroup) { sendSeenFor(id, isGroup); };
    hooks.closeNotification = [this](const QString& id) { m_notifications->close(QStringLiteral("thread:") + id); };
    m_conversationActions = registerService(new ConversationActions(std::move(hooks), m_conversationModel, m_messageModel,
                                                                    m_offlineStore, m_readState, m_removal, m_labelManager, this));
    connect(m_conversationActions, &ConversationActions::flagsChanged, this, &ZaloClient::conversationFlagsChanged);
    connect(m_conversationActions, &ConversationActions::currentFlagsChanged, this, &ZaloClient::currentConversationFlagsChanged);
}

void ZaloClient::wirePresence() {
    Presence::Hooks hooks{baseHooks()};
    hooks.myUid = [this]() { return m_myUid; };
    hooks.cloudId = [this]() { return myCloudId(); };
    hooks.currentConversation = [this]() { return m_currentConvId; };
    hooks.isGroup = [this](const QString& id) { return isGroupThread(id); };
    hooks.displayName = [this](const QString& uid) { return displayNameOf(uid); };
    hooks.blocksTyping = [this]() { return m_settings->blockTyping(); };
    hooks.windowVisible = [this]() { return m_windowVisible; };
    hooks.windowViewing = [this]() { return m_windowViewing; };
    hooks.locked = [this]() { return m_appLock->locked(); };
    hooks.sharesOwnStatus = [this]() { return m_serverSettings->sharesOnlineStatus(); };
    m_presence = registerService(new Presence(std::move(hooks), m_conversationModel, m_contactModel, this));
    connect(m_serverSettings, &ServerSettings::serverSettingsChanged, m_presence, &Presence::updateOwnStatus);
    connect(m_appLock, &Platform::AppLock::lockedChanged, m_presence, &Presence::updateOwnStatus);
    connect(m_presence, &Presence::statusChanged, this, &ZaloClient::conversationStatusChanged);
    ZaloSession* session = m_apiClient->session();
    connect(session, &ZaloSession::typingReceived, m_presence, &Presence::handleTyping);
    connect(session, &ZaloSession::presenceReceived, m_presence, &Presence::handlePush);
}

void ZaloClient::wireFriendBook() {
    FriendBook::Hooks hooks{baseHooks()};
    hooks.store = [this]() { return m_offlineStore; };
    hooks.account = [this]() { return m_myUid; };
    hooks.friends = [this]() -> const QSet<QString>& { return m_friendIds; };
    hooks.lastMessageTs = [this](const QString& uid) {
        return m_conversationModel->contains(uid) ? m_conversationModel->conversation(uid).lastTs : 0;
    };
    hooks.outOfSight = [this](const QString& uid) { return m_hiddenChats->contains(uid) || m_blockList->contains(uid); };
    m_friendBook = registerService(new FriendBook(std::move(hooks), this));
}

void ZaloClient::wireBusinessTools() {
    BusinessTools::Hooks hooks{baseHooks()};
    hooks.myUid = [this]() { return m_myUid; };
    hooks.language = [this]() { return m_appLanguage; };
    hooks.copyText = [this](const QString& text) { copyText(text); };
    m_business = new BusinessTools(std::move(hooks), m_ui, this);
}

void ZaloClient::wireStickers() {
    StickerStore::Hooks hooks{baseHooks()};
    hooks.fetchBytes = [this](const QString& url, std::function<void(const QByteArray&, const QString&)> done) {
        m_files->fetchBytes(url, std::move(done));
    };
    hooks.send = [this](qint64 id, qint64 cateId, int type) { sendStickerItem(id, cateId, type); };
    hooks.sendAi = [this](const QVariantMap& sticker) { postSticker(sticker); };
    hooks.account = [this]() { return m_myUid; };
    hooks.canSend = [this]() { return composerLockReason().isEmpty(); };
    m_stickerStore = registerService(new StickerStore(std::move(hooks), this));

    Models::EmojiCatalog::RecentStore store;
    store.load = []() { return AppSettings::value(QStringLiteral("emoji/recent")).toStringList(); };
    store.save = [](const QStringList& recent) { AppSettings::setValue(QStringLiteral("emoji/recent"), recent); };
    m_emojiCatalog = new Models::EmojiCatalog(std::move(store), this);
}

void ZaloClient::wireSuggestions() {
    ComposerSuggestions::Hooks hooks{baseHooks()};
    hooks.stickerStore = [this]() { return m_stickerStore; };
    hooks.currentThread = [this]() { return m_currentConvId; };
    hooks.displayName = [this](const QString& uid) { return displayNameOf(uid); };
    hooks.sendCard = [this](const QString& threadId, const QString& uid, const QString& name, const QString& phone) {
        sendContactCard(threadId, uid, name, phone);
    };
    m_suggestions = new ComposerSuggestions(std::move(hooks), this);
}

void ZaloClient::wirePinBoard() {
    PinBoard::Hooks hooks{baseHooks()};
    hooks.isGroup = [this](const QString& id) { return isGroupThread(id); };
    hooks.rawMessage = [this](const QString& msgId) { return rawMessage(msgId); };
    hooks.myUid = [this]() { return m_myUid; };
    hooks.myName = [this]() { return m_userName; };
    hooks.displayName = [this](const QString& uid) { return displayNameOf(uid); };
    m_pinBoard = registerService(new PinBoard(std::move(hooks), this));
    m_cloudItems = new Models::CloudItemsModel([this](const QString& kind) {
        return m_sharedMedia->cloudItems(kind);
    }, this);
    connect(m_pinBoard, &PinBoard::pinsChanged, this, &ZaloClient::pinnedMessageChanged);
}

void ZaloClient::wireSearchGroupPictures() {
    for (auto* model : {m_messageSearch, m_peopleSearch, m_hiddenSearch}) {
        model->setGroupPicture([this](Models::MessageSearchModel::Hit& hit) {
            const Profile group = m_groups.value(hit.convId);
            if (hit.avatar.isEmpty()) hit.avatar = group.avatar;
            if (hit.avatar.isEmpty()) hit.memberAvatars = m_conversationModel->memberAvatars(hit.convId);
            hit.memberCount = group.memberCount > 0 ? group.memberCount : m_conversationModel->conversation(hit.convId).memberCount;
        });
        connect(m_conversationModel, &Models::ConversationModel::memberAvatarsChanged, model, [this, model](const QString& convId) {
            if (model->count() > 0) model->setMemberAvatars(convId, m_conversationModel->memberAvatars(convId));
        });
    }
}

void ZaloClient::wireMessageSearch() {
    m_messageSearch = new Models::MessageSearchModel(
        Models::MessageSearchModel::Async{},
        [this](const QString& query, const StopFlag& stop, std::function<void(QVector<Models::MessageSearchModel::Hit>)> done) {
            if (!cacheUsable()) {
                done({});
                return;
            }
            const QString path = m_offlineStore->databasePath();
            const bool ftsUsable = m_offlineStore->ftsReady();
            runInBackground<QVector<Offline::ZaloOfflineStore::SearchHit>>(
                this, [path, query, ftsUsable, stop]() { return Offline::ZaloOfflineStore::searchMessagesAt(path, query, QString(), 80, ftsUsable, stop.get()); },
                [this, done](const QVector<Offline::ZaloOfflineStore::SearchHit>& found) {
                    QVector<Models::MessageSearchModel::Hit> out;
                    if (cacheUsable()) {
                        for (const auto& h : found) {
                            if (m_hiddenChats->contains(h.convId)) continue;
                            const Models::ConversationItem conv = m_conversationModel->conversation(h.convId);
                            if (conv.id.isEmpty()) continue;
                            out.append({h.msgId, h.convId, conv.name, conv.avatarUrl, conv.isGroup, h.senderName,
                                        searchHitText(h), h.ts});
                            if (out.size() >= 50) break;
                        }
                    }
                    done(std::move(out));
                });
        },
        this, 2);
}

void ZaloClient::wirePeopleSearch() {
    m_peopleSearch = new Models::MessageSearchModel([this, foldedNames = QHash<QString, QString>()](
                                                        const QString& query) mutable {
        QVector<Models::MessageSearchModel::Hit> out;
        const QStringList terms = foldTerms(query);
        if (terms.isEmpty()) return out;
        if (foldedNames.size() > m_users.size() + m_groups.size()) foldedNames.clear();
        auto add = [&](const QString& id, const Profile& p, bool isGroup, const QString& label) {
            if (id.isEmpty() || p.name.isEmpty() || id == m_myUid || m_hiddenChats->contains(id)) return;
            if (m_conversationModel->contains(id)) return;
            auto folded = foldedNames.constFind(p.name);
            if (folded == foldedNames.cend()) folded = foldedNames.insert(p.name, foldForSearch(p.name));
            if (!containsAllTerms(folded.value(), terms)) return;
            const QString sub = isGroup ? (p.memberCount > 0 ? L("Nhóm · %1 thành viên", "Group · %1 members").arg(p.memberCount)
                                                             : L("Nhóm", "Group"))
                                        : label;
            out.append({QString(), id, p.name, p.avatar, isGroup, QString(), sub, 0});
        };
        QSet<QString> seen;
        for (auto it = m_groups.cbegin(); it != m_groups.cend(); ++it) {
            seen.insert(it.key());
            add(it.key(), it.value(), true, QString());
        }
        for (const QString& uid : std::as_const(m_friendIds)) {
            seen.insert(uid);
            add(uid, m_users.value(uid), false, L("Bạn bè", "Friend"));
        }
        for (auto it = m_users.cbegin(); it != m_users.cend(); ++it) {
            if (seen.contains(it.key())) continue;
            add(it.key(), it.value(), false, L("Người dùng đã biết", "Known user"));
        }
        QVector<int> order(out.size());
        std::iota(order.begin(), order.end(), 0);
        const auto shownEnd = order.begin() + std::min<qsizetype>(order.size(), 30);
        std::partial_sort(order.begin(), shownEnd, order.end(), [&out](int a, int b) {
            const auto& x = out.at(a);
            const auto& y = out.at(b);
            if (x.isGroup != y.isGroup) return x.isGroup;
            const int byName = QString::localeAwareCompare(x.convName, y.convName);
            return byName != 0 ? byName < 0 : a < b;
        });
        QVector<Models::MessageSearchModel::Hit> shown;
        shown.reserve(shownEnd - order.begin());
        for (auto it = order.begin(); it != shownEnd; ++it) shown.append(std::move(out[*it]));
        return shown;
    }, this, 1);
}

void ZaloClient::wireHiddenChats() {
    m_hiddenChats = new HiddenChats(m_apiClient, this);
    m_hiddenChats->setHooks({[this]() { return m_isLoggedIn; },
                             [this](const QString& vi, const QString& en) { return L(vi, en); },
                             [this](const QString& error) { return friendlyError(error); }});
    connect(m_hiddenChats, &HiddenChats::threadsChanged, this, [this]() {
        m_conversationModel->setHiddenThreads(m_hiddenChats->threads());
        if (m_offlineStore && m_hiddenChats->contains(m_offlineStore->metaValue(QLatin1String(kLastChatMetaKey)))) {
            m_offlineStore->setMetaValue(QLatin1String(kLastChatMetaKey), QString());
        }
        emit conversationFlagsChanged();
        emit notificationSourcesChanged();
    });
    connect(m_hiddenChats, &HiddenChats::dropRequested, this, &ZaloClient::dropHiddenConversationsLocally);
    connect(m_hiddenChats, &HiddenChats::notice, this, &ZaloClient::notice);
    m_hiddenSearch = new Models::MessageSearchModel([this](const QString& query) {
        QVector<Models::MessageSearchModel::Hit> out;
        if (!m_hiddenChats->revealForQuery(query.trimmed())) return out;
        for (const QString& id : std::as_const(m_hiddenChats->threads())) {
            const Models::ConversationItem conv = m_conversationModel->conversation(id);
            const bool isGroup = conv.id.isEmpty() ? isGroupThread(id) : conv.isGroup;
            QString name = conv.name;
            if (name.isEmpty()) name = isGroup ? m_groups.value(id).name : displayNameOf(id);
            if (name.isEmpty()) name = isGroup ? L("Nhóm chưa đặt tên", "Unnamed group") : L("Người dùng Zalo", "Zalo user");
            out.append({QString(), id, name, conv.avatarUrl, isGroup, QString(), conv.lastMessage, conv.lastTs});
        }
        std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.ts > b.ts; });
        return out;
    }, this, 4);
    auto syncHiddenReveal = [this]() {
        m_conversationModel->setHiddenPinReveal(m_hiddenChats->revealForQuery(m_conversationModel->searchQuery().trimmed()));
    };
    connect(m_conversationModel, &Models::ConversationModel::filterChanged, this, syncHiddenReveal);
    connect(m_hiddenChats, &HiddenChats::pinChanged, this, syncHiddenReveal);
    connect(this, &ZaloClient::currentConversationChanged, this, [this]() {
        m_hiddenChats->relockUnless(m_currentConvId);
    });
}

void ZaloClient::wireRecentSearches() {
    using Models::RecentSearchModel;
    const auto nameOf = [this](const QString& id) {
        const QString listed = m_conversationModel->conversation(id).name;
        if (!listed.isEmpty()) return listed;
        return isGroupThread(id) ? m_groups.value(id).name : displayNameOf(id);
    };
    RecentSearchModel::Hooks hooks;
    hooks.load = [this]() {
        return cacheUsable() ? m_offlineStore->metaValue(Offline::ZaloOfflineStore::kRecentSearchesKey) : QString();
    };
    hooks.save = [this](const QString& saved) {
        if (cacheUsable()) m_offlineStore->setMetaValue(Offline::ZaloOfflineStore::kRecentSearchesKey, saved);
    };
    hooks.contact = [this, nameOf](const QString& id) {
        const Models::ConversationItem conv = m_conversationModel->conversation(id);
        RecentSearchModel::Contact contact;
        contact.name = nameOf(id);
        contact.isGroup = isGroupThread(id);
        const Profile known = contact.isGroup ? m_groups.value(id) : m_users.value(id);
        contact.avatar = conv.avatarUrl.isEmpty() ? known.avatar : conv.avatarUrl;
        if (!contact.isGroup) return contact;
        if (contact.avatar.isEmpty()) contact.memberAvatars = m_conversationModel->memberAvatars(id);
        contact.memberCount = known.memberCount > 0 ? known.memberCount : conv.memberCount;
        return contact;
    };
    hooks.hiddenChat = [this](const QString& id) { return m_hiddenChats->contains(id); };
    hooks.anyHidden = [this]() { return !m_hiddenChats->threads().isEmpty(); };
    hooks.secretKeyword = [this, nameOf](const QString& keyword) {
        if (HiddenChats::couldBePin(keyword)) return true;
        const QStringList terms = foldTerms(keyword);
        const QSet<QString>& hidden = m_hiddenChats->threads();
        return std::any_of(hidden.cbegin(), hidden.cend(), [&nameOf, &terms](const QString& id) {
            return containsAllTerms(foldForSearch(nameOf(id)), terms);
        });
    };
    m_recentSearches = new RecentSearchModel(std::move(hooks), this);
    connect(m_hiddenChats, &HiddenChats::threadsChanged, m_recentSearches, &RecentSearchModel::syncHidden);
    connect(m_hiddenChats, &HiddenChats::dropRequested, m_recentSearches, &RecentSearchModel::forgetHidden);
    connect(m_conversationModel, &Models::ConversationModel::memberAvatarsChanged, m_recentSearches, &RecentSearchModel::refreshSoon);
    for (const QAbstractItemModel* names : {static_cast<const QAbstractItemModel*>(m_conversationModel),
                                            static_cast<const QAbstractItemModel*>(m_contactModel)}) {
        connect(names, &QAbstractItemModel::dataChanged, m_recentSearches, &RecentSearchModel::refreshSoon);
        connect(names, &QAbstractItemModel::rowsInserted, m_recentSearches, &RecentSearchModel::refreshSoon);
        connect(names, &QAbstractItemModel::rowsRemoved, m_recentSearches, &RecentSearchModel::refreshSoon);
        connect(names, &QAbstractItemModel::modelReset, m_recentSearches, &RecentSearchModel::refreshSoon);
    }
}

void ZaloClient::wireReminders() {
    m_reminderDetailView = new Views::ReminderDetailView(this);
    ReminderBoard::Hooks reminderHooks{baseHooks()};
    reminderHooks.conversation = [this]() { return m_currentConvId; };
    reminderHooks.isGroup = [this](const QString& id) { return isGroupThread(id); };
    reminderHooks.messageText = [this](const QString& msgId) {
        const QVariantMap msg = m_messageModel->getMessageById(msgId);
        return msg.value("messageType").toString() == QLatin1String("text") ? msg.value("text").toString() : QString();
    };
    reminderHooks.displayName = [this](const QString& uid) { return displayNameOf(uid); };
    reminderHooks.avatar = [this](const QString& uid) { return avatarOf(uid); };
    m_reminderBoard = registerService(new ReminderBoard(std::move(reminderHooks), this));
    connect(m_reminderBoard, &ReminderBoard::detailChanged, this, [this]() { m_reminderDetailView->apply(m_reminderBoard->detail()); });
}

void ZaloClient::wireConversationChanges() {
    connect(this, &ZaloClient::currentConversationChanged, this, [this]() {
        m_pinBoard->setCurrent(currentConversationIsCloud() ? QString() : m_currentConvId);
        if (m_currentConvId == m_reminderBoard->loadedConversation()) return;
        m_suggestions->clearPhoneCard();
        m_reminderBoard->conversationOpened();
    });
    connect(this, &ZaloClient::currentConversationDetailsChanged, this, &ZaloClient::composerStateChanged);
    connect(this, &ZaloClient::currentConversationDetailsChanged, this, &ZaloClient::conversationStatusChanged);
    connect(this, &ZaloClient::currentConversationDetailsChanged, this, &ZaloClient::currentConversationBackgroundChanged);
    connect(this, &ZaloClient::currentConversationDetailsChanged, this, [this]() {
        if (m_settings->chatBackgroundMode() == QLatin1String("avatar") && !currentConversationIsGroup()) requestFullAvatar(m_currentConvId);
    });
    connect(this, &ZaloClient::loginStateChanged, this, [this, wasLoggedIn = false]() mutable {
        if (m_isLoggedIn) m_pinBoard->reload();
        if (m_isLoggedIn && !wasLoggedIn && !m_currentConvId.isEmpty()) m_reminderBoard->load();
        wasLoggedIn = m_isLoggedIn;
    });
}

void ZaloClient::wireMediaAndCalls(ZaloSession* session) {
    wireVoiceRecorder();
    wireDictation();
    wireNotifications();
    wireCalls(session);
}

void ZaloClient::wireVoiceRecorder() {
    m_voiceRecorder = new Media::VoiceRecorder(this);
    connect(m_voiceRecorder, &Media::VoiceRecorder::recordingChanged, this, [this]() {
        if (m_voiceRecorder->recording()) m_voiceTarget = m_currentConvId;
    });
    connect(m_voiceRecorder, &Media::VoiceRecorder::finished, this, [this](const QString& path, int durationMs) {
        if (m_dictation->takeClip(path)) return;
        if (Media::voiceClipAction(durationMs, m_voiceTarget, m_currentConvId) == Media::VoiceClipAction::Discard) {
            QFile::remove(path);
            emit notice(L("Đã đạt giới hạn 5 phút. Tin nhắn thoại chưa được gửi vì bạn đã chuyển cuộc trò chuyện.",
                          "The 5-minute limit was reached. The voice message wasn't sent because you switched conversations."));
            return;
        }
        sendVoiceMessage(m_voiceTarget, path, durationMs);
    });
    connect(this, &ZaloClient::currentConversationChanged, this, [this]() {
        if (m_voiceRecorder->recording() && m_currentConvId != m_voiceTarget) m_voiceRecorder->cancel();
    });
    connect(m_appLock, &Platform::AppLock::lockedChanged, this, [this]() {
        if (m_appLock->locked()) m_voiceRecorder->cancel();
        m_voicePlayback->setLocked(m_appLock->locked());
    });
    connect(this, &ZaloClient::loginStateChanged, this, [this]() {
        if (!m_isLoggedIn) m_voiceRecorder->cancel();
    });
    connect(m_voiceRecorder, &Media::VoiceRecorder::failed, this, [this](const QString& reason) {
        if (reason == QLatin1String("no_microphone")) emit notice(L("Không tìm thấy micro.", "No microphone found."));
        else if (reason == QLatin1String("no_multimedia"))
            emit notice(L("Máy này thiếu thành phần ghi âm nên chưa ghi âm được. Hãy cập nhật hoặc cài lại Zalos.",
                          "This computer is missing the recording component, so recording is unavailable. Update or reinstall Zalos."));
        else if (reason == QLatin1String("no_aac_encoder"))
            emit notice(L("Máy này chưa lưu được định dạng tin nhắn thoại nên chưa ghi âm được. Hãy cập nhật hoặc cài lại Zalos.",
                          "This computer can't save the voice message format, so recording is unavailable. Update or reinstall Zalos."));
        else {
            emit notice(L("Ghi âm thất bại. Vui lòng thử lại.", "Recording failed. Please try again."));
        }
    });
}

void ZaloClient::wireDictation() {
    VoiceDictation::Hooks hooks{baseHooks()};
    hooks.currentConversation = [this]() { return m_currentConvId; };
    hooks.prefersText = [this]() { return m_settings->voiceAsText(); };
    hooks.isGroup = [this](const QString& id) { return isGroupThread(id); };
    hooks.deliver = [this](const QString& convId, const QString& text) { deliverDictation(convId, text); };
    m_dictation = registerService(new VoiceDictation(std::move(hooks), m_voiceRecorder, m_voiceTranscriber, this));
    connect(m_settings, &AppPreferences::voiceAsTextChanged, m_dictation, &VoiceDictation::syncMode);
    connect(m_voiceRecorder, &Media::VoiceRecorder::startRefused, this, [this]() {
        emit notice(L("Chưa mở được micro. Hãy kiểm tra quyền dùng micro rồi thử lại.",
                      "The microphone couldn't be opened. Check the microphone permission and try again."));
    });
}

void ZaloClient::deliverDictation(const QString& convId, const QString& text) {
    if (convId == m_currentConvId) {
        emit dictatedTextReady(text);
        return;
    }
    const QString draft = draftFor(convId);
    setDraftWithMentions(convId, draft + Views::ChatComposerView::joinedSpeech(draft, text, {}), m_draftMentions.value(convId), m_draftStyles.value(convId));
    if (draftFor(convId) == draft) return;
    emit notice(L("Lời bạn vừa nói đã được thêm vào tin nhắn đang soạn trong cuộc trò chuyện trước.",
                  "What you just said was added to the unsent message in the previous chat."));
}

void ZaloClient::wireNotifications() {
    m_notifications = new Platform::DesktopNotifications(this);
    connect(m_notifications, &Platform::DesktopNotifications::actionInvoked, this, &ZaloClient::onNotificationAction);
    m_trayLossTimer = new QTimer(this);
    m_trayLossTimer->setSingleShot(true);
    connect(m_trayLossTimer, &QTimer::timeout, this, &ZaloClient::reportTrayLoss);
    connect(this, &ZaloClient::trayAvailableChanged, this, &ZaloClient::watchTrayLoss);
    connect(m_notifications, &Platform::DesktopNotifications::replied, this, [this](const QString& key, const QString& text) {
        if (!key.startsWith(QLatin1String("thread:")) || m_appLock->locked()) return;
        const QString convId = key.mid(7);
        const QString clean = text.trimmed();
        if (clean.isEmpty()) return;
        sendTextTo(convId, isGroupThread(convId), clean, {}, {}, {}, {}, 0);
        m_conversationActions->markThreadsRead({convId});
    });
}

void ZaloClient::wireRealtimeTimers(ZaloSession* session) {
    m_friendEventDebounce = new QTimer(this);
    m_friendEventDebounce->setSingleShot(true);
    m_friendEventDebounce->setInterval(1000);
    connect(m_friendEventDebounce, &QTimer::timeout, this, &ZaloClient::refreshContacts);

    m_cloudPushDebounce = new QTimer(this);
    m_cloudPushDebounce->setSingleShot(true);
    m_cloudPushDebounce->setInterval(1500);
    connect(m_cloudPushDebounce, &QTimer::timeout, this, &ZaloClient::refreshMyCloud);

    m_rebuildContactsTimer = new QTimer(this);
    m_rebuildContactsTimer->setSingleShot(true);
    m_rebuildContactsTimer->setInterval(40);
    connect(m_rebuildContactsTimer, &QTimer::timeout, this, &ZaloClient::rebuildContactsNow);

    connect(session, &ZaloSession::realtimeStateChanged, this, [this, session](bool connected) {
        m_isConnected = connected;
        m_offlineStore->setOfflineActive(!connected);
        if (connected && m_realtimeWasUp) resyncAfterReconnect();
        if (connected) m_realtimeWasUp = true;
        if (connected) m_readState->scheduleSync();
        if (connected) m_heldNotices->askAgain();
        if (connected) m_notifications->close(QLatin1String(kSessionExpiredNotice));
        if (connected) retryFailedImages();
        if (connected && !m_brokenMedia.isEmpty()) {
            m_brokenMedia.clear();
            ++m_brokenMediaRevision;
            emit brokenMediaChanged();
        }
        emit connectionStateChanged(connected);
        if (connected) {
            setSyncing(true);
            session->requestOldMessages(false);
            session->requestOldMessages(true);
            session->requestOldReactions(false);
            session->requestOldReactions(true);
            if (!m_currentConvId.isEmpty() && !m_historyLoaded.contains(m_currentConvId)) {
                fetchInitialConversationHistory(m_currentConvId, false);
            }
            const quint64 epoch = ++m_syncSettleEpoch;
            QTimer::singleShot(8000, this, [this, epoch]() { if (epoch == m_syncSettleEpoch) setSyncing(false); });
        }
    });
    connect(session, &ZaloSession::realtimeReplaced, this, [this]() {
        const QString text = L("Zalo đang được mở ở một trình duyệt hoặc máy tính khác nên kết nối tại đây đã tạm dừng.",
                               "Zalo was opened in another browser or computer, so this connection was paused.");
        emit notice(text);
        notifyWhenAway(QLatin1String(kTakeoverNotice), text);
    });
    connect(session, &ZaloSession::realtimePausedChanged, this, [this](bool paused) {
        if (!paused) m_notifications->close(QLatin1String(kTakeoverNotice));
        emit connectionPausedChanged();
    });
    connect(session, &ZaloSession::realtimeAuthRefused, this, [this](int) {
        const QString text = L("Phiên đăng nhập đã hết hạn. Vui lòng đăng nhập lại.",
                               "Your session has expired. Please sign in again.");
        emit notice(text);
        notifyWhenAway(QLatin1String(kSessionExpiredNotice), text);
    });
}

void ZaloClient::wireFiles() {
    FileTransfers::Hooks files{baseHooks()};
    files.network = [this]() { return m_apiClient ? m_apiClient->session() : nullptr; };
    files.isLocalEcho = [this](const QString& url) { return m_messageModel && m_messageModel->hasLocalEchoMediaUrl(url); };
    files.isFolder = [this](const QString& url) {
        const QVector<Models::MessageItem>& thread = m_messageModel->threadOf(m_currentConvId);
        return std::any_of(thread.cbegin(), thread.cend(), [&url](const Models::MessageItem& item) {
            return item.href() == url && item.extra().contains(FolderMessage::kFilesKey);
        });
    };
    files.openLocal = [this](const QString& path) { return m_links->openLocalFile(path); };
    m_files = registerService(new FileTransfers(std::move(files), m_mediaArchive, this));
    MediaSaver::Hooks media{baseHooks()};
    media.albumUrls = [this](const QString& msgId) { return m_messageModel->albumUrls(msgId); };
    media.messageItems = [this](const QStringList& ids) { return m_messageModel->saveItems(ids); };
    media.conversationName = [this]() { return m_currentConvName; };
    m_mediaSaver = new MediaSaver(std::move(media), m_files, this);
}

ServiceHooks ZaloClient::baseHooks() {
    ServiceHooks hooks;
    hooks.session = [this]() -> ZaloSession* {
        return m_isLoggedIn ? m_apiClient->session() : nullptr;
    };
    hooks.notice = [this](const QString& text) { emit notice(text); };
    hooks.friendlyError = [this](const QString& e, int code) { return friendlyError(e, code); };
    hooks.tr = [this](const QString& vi, const QString& en) { return L(vi, en); };
    return hooks;
}

}
