#include "zalo_client_internal.h"
#include "app_preferences.h"
#include "call/call_bridge.h"
#include "media/voice_playback.h"
#include "models/recent_search_model.h"
#include "models/rich_composer.h"
#include "base/text_fold.h"
#include "base/timers.h"
#include "views/social_views.h"
#include "network/message_translator.h"
#include "network/business_tools.h"
#include "network/error_catalog.h"
#include "network/group_admin.h"
#include "network/quick_messages.h"
#include "network/hidden_chats.h"
#include "network/label_manager.h"
#include "network/message_scheduler.h"
#include "bank_accounts.h"
#include "batch_scope.h"
#include "conversation_actions.h"
#include "presence.h"
#include "server_settings.h"
#include "file_transfers.h"
#include "friend_book.h"
#include "friend_requests.h"
#include "gif_library.h"
#include "composer_suggestions.h"
#include "link_opener.h"
#include "linked_devices.h"
#include "network/pin_board.h"
#include "poll_board.h"
#include "blocked_users.h"
#include "message_removal.h"
#include "people_finder.h"
#include "qr_login.h"
#include "reaction_board.h"
#include "read_state.h"
#include "shared_media.h"
#include "user_profile.h"
#include "reminder_board.h"
#include "network/sticker_store.h"
#include "network/update_controller.h"
#include "network/zalo_api_client.h"
#include "offline/data_transfer.h"
#include "offline/media_archive.h"
#include "platform/app_lock.h"
#include "platform/desktop_notifications.h"
#include "platform/language.h"
#include "platform/qr_image_provider.h"
#include "platform/screenshot_service.h"
#include "platform/storage_manager.h"
#include "platform/system_power_monitor.h"
#include "platform/ui_state.h"
#include "sync/mobile_history_sync.h"
#include <QGuiApplication>
#include <QNetworkInformation>
#include "base/app_settings.h"
#include <algorithm>
#include <optional>
#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {
constexpr qsizetype kMemberInfoBatch = 100;
}

ZaloClient::ZaloClient(QObject* parent)
    : QObject(parent) {
    s_instance = this;
    wireSettings();
    wireUiAndLogin();
    ZaloSession* session = m_apiClient->session();
    wireSession(session);
    wireHistorySync(session);
    wireServices();
    wireSocialServices();
    wireModals();
    wireMediaAndCalls(session);
    wireRealtimeTimers(session);
    connect(this, &ZaloClient::appLanguageChanged, this, &ZaloClient::composerSendHintChanged);
    startLogin();
}

void ZaloClient::startLogin() {
    loadSession();

    m_qrLogin->startTimer();

    m_apiClient->setLanguage(m_appLanguage);
    Offline::DataTransfer::setLanguage(m_appLanguage);
    if (m_apiClient->restoreSavedSession(m_appLanguage)) {
        m_restoringSession = true;
        m_isLoggingIn = true;
        m_loginStatusMessage = L("Đang kết nối tới máy chủ...", "Connecting to the server...");
        if (loadOfflineCache()) {
            m_isOfflineMode = true;
            emit offlineModeChanged();
            QMetaObject::invokeMethod(this, &ZaloClient::restoreLastChat, Qt::QueuedConnection);
        }
        emit restoringSessionChanged();
    } else {
        m_apiClient->generateQrToken();
    }
}

QString ZaloClient::friendlyError(const QString& error, int code) const {
    const bool en = m_appLanguage == QLatin1String("en");
    return ErrorCatalog::render(code, error, en);
}

void ZaloClient::failNotice(const QString& vi, const QString& en, const QString& error, int code) {
    emit notice(L(vi, en) + friendlyError(error, code));
}

bool ZaloClient::failNoticeIf(bool ok, const QString& vi, const QString& en, const QString& error, int code) {
    if (ok) return false;
    failNotice(vi, en, error, code);
    return true;
}

void ZaloClient::setLoginStatus(const QString& message, bool isError) {
    m_loginStatusMessage = message;
    m_hasLoginError = isError;
    emit loginStatusChanged();
}

void ZaloClient::setSyncing(bool syncing) {
    if (m_syncing == syncing) return;
    m_syncing = syncing;
    emit syncStateChanged();
}

void ZaloClient::loadSession() {
    AppSettings::Scope settings;
    m_userName = settings.value("auth/userName", "").toString();
    m_userPhone = settings.value("auth/userPhone", "").toString();
    m_userAvatar = settings.value("auth/userAvatar", "").toString();
    m_cachedUid = settings.value("auth/uid", "").toString();
    m_isLoggedIn = false;

    m_appLanguage = settings.value("settings/language", "en").toString();
    if (m_screenshot) m_screenshot->setLanguage(m_appLanguage);
    Platform::Language::instance().setEnglish(m_appLanguage == QLatin1String("en"));
    m_messageModel->setEnglish(m_appLanguage == QLatin1String("en"));
    m_conversationModel->setEnglish(m_appLanguage == QLatin1String("en"));

    m_conversationModel->setHideStrangers(m_settings->hideStrangers());
    m_composer->setCtrlEnterSends(m_settings->sendKey() == QLatin1String("ctrlEnter"));
    m_translator->restore(settings.value("settings/messageTranslation").toString(),
                          settings.value("settings/messageTranslationTarget").toString());
    m_updates->noteWhatsNewVersion(UpdateController::whatsNewFor(settings.value("settings/lastRunVersion").toString(), appVersion()));
    settings.setValue("settings/lastRunVersion", appVersion());
    m_hiddenChats->loadDismissedAt(settings.value("settings/hiddenUnreadDismissedAt", 0).toLongLong());

    m_currentConvId.clear();
    m_currentConvName.clear();
}

void ZaloClient::saveSession() {
    AppSettings::Scope settings;
    settings.setValue("auth/isLoggedIn", m_isLoggedIn);
    settings.setValue("auth/userName", m_userName);
    settings.setValue("auth/userPhone", m_userPhone);
    settings.setValue("auth/userAvatar", m_userAvatar);
    settings.setValue("auth/uid", m_isLoggedIn ? m_myUid : m_cachedUid);

    settings.setValue("settings/language", m_appLanguage);
}

void ZaloClient::syncFromBrowserSession() {
    m_isLoggingIn = true;
    emit loginStateChanged();
    setLoginStatus(L("Đang đọc phiên đăng nhập từ trình duyệt...", "Reading the sign-in session from your browser..."), false);
    m_apiClient->syncFromBrowserSession();
}

void ZaloClient::clearLoginError() {
    if (!m_hasLoginError && m_loginStatusMessage.isEmpty()) return;
    m_hasLoginError = false;
    m_loginStatusMessage.clear();
    emit loginStatusChanged();
}

void ZaloClient::onSessionLoggedIn() {
    ZaloSession* session = m_apiClient->session();
    m_restoreAttempts = 0;
    m_restoringSession = false;
    emit restoringSessionChanged();
    m_myUid = session->uid();
    m_stickerStore->pumpQueue();
    if (m_offlineStore && m_offlineStore->bindOwner(m_myUid)) {
        m_conversationModel->clearAll();
        m_messageModel->clearAll();
        m_rawMessages.clear();
        m_messageThread.clear();
        m_cacheMerged.clear();
        m_labelManager->reset();
        m_readState->resetPoints();
    }
    loadDrafts();
    m_friendBook->load();
    m_recentSearches->load();
    if (m_mediaArchive) m_mediaArchive->bindAccount(m_myUid);
    if (m_dataTransfer) m_dataTransfer->refreshEstimateAsync();
    m_cachedUid = m_myUid;
    m_isLoggedIn = true;
    m_isLoggingIn = false;
    QTimer::singleShot(15000, this, [this]() {
        releaseFreedMemory();
        startIdleMemoryTrim();
    });
    const bool wasOffline = m_isOfflineMode;
    m_isOfflineMode = false;
    if (wasOffline) emit offlineModeChanged();
    m_hasLoginError = false;
    m_loginStatusMessage = L("Đăng nhập thành công!", "Signed in successfully!");
    m_apiClient->cancelQrLogin();
    m_apiClient->persistSession();
    saveSession();

    emit loginStateChanged();
    emit loginStatusChanged();
    emit userProfileChanged();
    emit kikiStateChanged();

    m_calls->setLocalUser(m_myUid, m_userName, m_userAvatar);
    m_scheduler->setAccount(m_myUid);
    loadAccountData();
    loadLabels();
    loadAliases();
    m_readState->loadMarks();
    m_quickMessages->load();
    restoreSharedOrigins();
    m_serverSettings->loadServerSettings();
    m_hiddenChats->load();
    loadReadOnlyThreads();
    m_conversationActions->loadArchivedChats();
    m_conversationActions->loadAutoDeleteSettings();
    m_profileRefreshTimer->start();
    preloadRecentThreads();
    m_presence->resume();
    m_friendRequests->refresh();
    session->connectRealtime();
    if (!m_currentConvId.isEmpty() && !m_historyLoaded.contains(m_currentConvId)) {
        fetchInitialConversationHistory(m_currentConvId);
    }
}

void ZaloClient::onSessionLoginUnavailable(const QString& reason) {
    if (!m_restoringSession) {
        m_isLoggingIn = false;
        emit loginStateChanged();
        setLoginStatus(L("Không kết nối được tới máy chủ Zalo. Kiểm tra mạng và thử lại.",
                         "Couldn't reach Zalo's servers. Check your connection and try again."), true);
        return;
    }
    const int delay = qMin(30, 5 << qMin(m_restoreAttempts, 3));
    ++m_restoreAttempts;
    setLoginStatus(L("Chưa kết nối được máy chủ. Thử lại sau %1 giây...", "Can't reach the server. Retrying in %1 s...")
                       .arg(delay), !m_isOfflineMode);
    m_restoreRetryTimer->start(delay * 1000);
}

void ZaloClient::watchConnectivity() {
    m_reconnectProbeTimer = singleShotTimer(this, 2000, [this]() {
        if (!m_isLoggedIn && !m_restoringSession) return;
        retryFailedImages();
        syncOfflineData();
    });
    if (QNetworkInformation::loadBackendByFeatures(QNetworkInformation::Feature::Reachability)) {
        if (QNetworkInformation* info = QNetworkInformation::instance()) {
            connect(info, &QNetworkInformation::reachabilityChanged, this, &ZaloClient::scheduleReconnectProbe);
        }
    }
    if (qGuiApp) {
        connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state != Qt::ApplicationActive || !m_isLoggedIn || !m_apiClient) return;
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            if (now - m_lastPreconnectMs < 90000) return;
            m_lastPreconnectMs = now;
            m_apiClient->session()->preconnect();
        });
    }
    m_powerMonitor = new Platform::SystemPowerMonitor(this);
    connect(m_powerMonitor, &Platform::SystemPowerMonitor::prepareForSleep, this, &ZaloClient::onPrepareForSleep);
    connect(m_powerMonitor, &Platform::SystemPowerMonitor::networkManagerPropertiesChanged,
            this, &ZaloClient::onNetworkManagerChanged);
    m_powerMonitor->start();
}

void ZaloClient::onNetworkManagerChanged(const QString& interface, const QVariantMap& changed, const QStringList&) {
    if (interface != QLatin1String("org.freedesktop.NetworkManager")) return;
    for (const char* key : {"ActiveConnections", "ActivatingConnection", "PrimaryConnection", "Connectivity", "State"}) {
        if (changed.contains(QLatin1String(key))) {
            scheduleReconnectProbe();
            return;
        }
    }
}

void ZaloClient::onPrepareForSleep(bool sleeping) {
    if (sleeping) m_appLock->lockForSleep();
    else scheduleReconnectProbe();
}

void ZaloClient::forgetPasscodeAndLogout() {
    m_appLock->forgetPasscode();
    logout(true);
}

void ZaloClient::scheduleReconnectProbe() {
    if (!m_reconnectProbeTimer || (!m_isLoggedIn && !m_restoringSession)) return;
    m_reconnectProbeTimer->start();
}

void ZaloClient::leaveOfflineCache() {
    if (!m_isOfflineMode) return;
    m_isOfflineMode = false;
    m_conversationModel->clearAll();
    m_messageModel->clearAll();
    m_rawMessages.clear();
    m_messageThread.clear();
    m_cacheMerged.clear();
    m_readState->resetPoints();
    loadDrafts();
    openWelcomeScreen();
    emit offlineModeChanged();
}

void ZaloClient::onSavedSessionUnavailable() {
    if (!m_restoringSession) return;
    m_restoreRetryTimer->stop();
    m_restoreAttempts = 0;
    leaveOfflineCache();
    m_restoringSession = false;
    emit restoringSessionChanged();
    m_isLoggingIn = false;
    emit loginStateChanged();
    setLoginStatus(L("Không đọc được phiên đăng nhập đã lưu. Vui lòng đăng nhập lại.",
                     "The saved sign-in session couldn't be read. Please sign in again."), true);
    m_qrLogin->refresh();
}

void ZaloClient::onSessionLoginFailed(const QString& reason) {
    m_restoreRetryTimer->stop();
    m_restoreAttempts = 0;
    leaveOfflineCache();
    const bool wasRestoring = m_restoringSession;
    m_restoringSession = false;
    emit restoringSessionChanged();
    m_isLoggingIn = false;
    emit loginStateChanged();
    if (wasRestoring) {
        m_apiClient->forgetSession();
        setLoginStatus(L("Phiên đăng nhập đã hết hạn. Vui lòng đăng nhập lại.",
                         "Your session has expired. Please sign in again."), true);
    } else {
        setLoginStatus(L("Không thể xác thực phiên đăng nhập với máy chủ Zalo.",
                         "Couldn't verify the session with Zalo's servers."), true);
    }
    m_qrLogin->refresh();
}

void ZaloClient::clearMediaArchive() {
    if (m_mediaArchive) m_mediaArchive->clearArchive();
}

void ZaloClient::logout(bool clearMedia) {
    if (m_dataTransfer) m_dataTransfer->cancelAndWait();
    if (clearMedia) clearMediaArchive();
    if (m_mediaArchive) m_mediaArchive->unbindAccount();
    m_removal->commitPendingRecall();
    ++m_accountLoadGen;
    ++m_logoutGen;
    if (m_screenshot) m_screenshot->closePreview();
    if (m_historySync) m_historySync->cancel();
    for (SessionService* service : std::as_const(m_services)) service->reset();
    m_voicePlayback->reset();
    m_translator->reset();
    m_restoreRetryTimer->stop();
    m_seenBatchOpen = false;
    if (m_offlineStore) m_offlineStore->clearCache();
    if (m_apiClient && m_apiClient->session()) m_apiClient->session()->forgetQueueCursors();
    m_readState->reset();
    if (m_apiClient && m_isLoggedIn && m_apiClient->session()) {
        m_apiClient->session()->logOutServer([](bool, const QJsonValue&, const QString&, int) {});
    }
    m_calls->shutdown();
    if (m_apiClient) m_apiClient->forgetSession();
    const AccountState old = forgetAccountState();
    emit restoringSessionChanged();
    if (old.m_isOfflineMode) emit offlineModeChanged();
    if (old.m_syncing) emit syncStateChanged();
    if (old.m_loadingHistory) emit historyLoadingChanged();
    if (old.m_showSyncPrompt) emit syncPromptChanged();
    m_business->reset();
    m_ui->reset();
    if (m_offlineStore) m_offlineStore->setMetaValue(QLatin1String(kLastChatMetaKey), QString());
    m_suggestions->reset();
    m_hiddenChats->reset();
    m_recentSearches->reset();
    for (QTimer* timer : {m_compositeLookupTimer, m_profileRefreshTimer, m_userLookupTimer, m_groupLookupTimer,
                          m_controlRefreshTimer, m_labelDebounce, m_expiryTimer, m_reconnectProbeTimer,
                          m_friendEventDebounce, m_rebuildContactsTimer, m_cloudPushDebounce,
                          m_trimTimer, m_idleTrimTimer, m_memoryTrimTimer}) {
        if (timer) timer->stop();
    }
    m_pendingGroupLookups.clear();
    m_groupLookupInFlight.clear();
    m_controlRefreshPending = 0;
    m_scheduler->clear();
    m_notifications->closeAll();
    m_conversationModel->clearAll();
    m_messageModel->clearAll();
    m_contactModel->clearAll();
    Platform::QrImageProvider::clearRegistry();
    m_storage->cleanAvatarMemory();
    releaseFreedMemory();
    saveSession();
    m_qrLogin->refresh();
    emit loginStateChanged();
    emit userProfileChanged();
    emit currentConversationChanged();
    emit connectionStateChanged(false);
    emit kikiStateChanged();
}

AccountState ZaloClient::forgetAccountState() {
    m_groupMembersCache.clear();
    m_lastChatRestorePending = false;
    ++m_brokenMediaRevision;
    AccountState& current = *this;
    return std::exchange(current, AccountState());
}

void ZaloClient::loadAccountData(bool silent) {
    ZaloSession* session = m_apiClient->session();
    const quint64 gen = ++m_accountLoadGen;
    m_userLookupInFlight = false;
    m_compositeLookupInFlight = false;
    const bool showSync = !silent || m_conversationModel->rowCount() == 0;
    if (showSync) setSyncing(true);

    if (m_conversationModel->rowCount() == 0) loadOfflineCache();

    auto pendingJobs = std::make_shared<int>(4);
    auto finishJob = [this, pendingJobs, gen, showSync]() {
        if (gen != m_accountLoadGen) return;
        if (--(*pendingJobs) <= 0) {
            if (showSync) setSyncing(false);
            maybeOfferMobileSync();
        }
    };

    session->fetchAccountInfo([this, session, finishJob, gen, silent](bool ok, const QJsonValue& data, const QString&, int) {
        if (gen != m_accountLoadGen) return;
        if (ok) {
            const QString prevName = m_userName;
            const QString prevAvatar = m_userAvatar;
            const QString prevPhone = m_userPhone;
            const QJsonObject profile = pickOwnProfileObject(data);
            const QString name = pickName(profile);
            if (!name.isEmpty()) m_userName = name;
            const QString avatar = pickAvatar(profile);
            if (!avatar.isEmpty()) m_userAvatar = avatar;
            m_calls->setLocalUser(m_myUid, m_userName, m_userAvatar);
            QString rawPhone;
            for (const char* key : {"phoneNumber", "phone_number", "phone", "phoneNum"}) {
                const QString v = profile.value(key).toVariant().toString().trimmed();
                if (!v.isEmpty()) {
                    rawPhone = v;
                    break;
                }
            }
            if (!rawPhone.isEmpty()) m_userPhone = normalizeDisplayPhone(rawPhone);

            m_profile->setMine(profile);

            const QJsonValue bizVal = profile.value("bizPkg");
            if (bizVal.isObject()) {
                const QJsonObject bizObj = bizVal.toObject();
                const int pkgId = bizObj.value("pkgId").toVariant().toInt();
                m_business->setPackage(pkgId > 0, bizObj.value("label").toString(bizObj.value("name").toString()), pkgId);
            } else {
                m_business->setPackage(false, QString());
            }

            if ((m_userName.isEmpty() || m_userAvatar.isEmpty()) && !m_myUid.isEmpty()) {
                QPointer<ZaloClient> guard(this);
                session->fetchUserInfo({m_myUid}, [guard, gen](bool uOk, const QJsonValue& uData, const QString&, int) {
                    if (!guard || gen != guard->m_accountLoadGen || !uOk) return;
                    const QJsonObject changed = uData.toObject().value("changed_profiles").toObject();
                    QJsonObject p = changed.value(guard->m_myUid).toObject();
                    if (p.isEmpty()) p = changed.value(guard->m_myUid + QLatin1String("_0")).toObject();
                    if (p.isEmpty() && !changed.isEmpty()) p = changed.begin().value().toObject();
                    if (p.isEmpty()) return;
                    const QString fallbackName = pickName(p);
                    const QString fallbackAvatar = pickAvatar(p);
                    if (guard->m_userName.isEmpty() && !fallbackName.isEmpty()) {
                        guard->m_userName = fallbackName;
                    }
                    if (guard->m_userAvatar.isEmpty() && !fallbackAvatar.isEmpty()) {
                        guard->m_userAvatar = fallbackAvatar;
                    }
                    guard->m_profile->syncMine();
                    guard->m_calls->setLocalUser(guard->m_myUid, guard->m_userName, guard->m_userAvatar);
                    guard->saveSession();
                    emit guard->userProfileChanged();
                    emit guard->m_profile->changed();
                });
            }

            const bool profileChanged = (m_userName != prevName || m_userAvatar != prevAvatar || m_userPhone != prevPhone);
            if (!silent || profileChanged) saveSession();
            emit userProfileChanged();
            emit m_profile->changed();
        }
        finishJob();
    });

    session->fetchFriends([this, finishJob, gen](bool ok, const QJsonValue& data, const QString&, int) {
        if (gen != m_accountLoadGen) return;
        const QJsonArray friendList = data.toArray();
        if (ok && data.isArray()) m_friendsKnown = true;
        if (ok && data.isArray() && !friendList.isEmpty()) {
            QSet<QString> fresh;
            QJsonObject friendProfiles;
            for (const QJsonValue& v : friendList) {
                const QJsonObject u = v.toObject();
                const QString uid = idOf(u.value("userId"));
                if (uid.isEmpty()) continue;
                fresh.insert(uid);
                friendProfiles.insert(uid, u);
            }
            const QSet<QString> removed = m_friendIds - fresh;
            const QSet<QString> added = fresh - m_friendIds;
            m_friendIds = fresh;
            ProfileIngestOptions options;
            options.conversations = ProfileIngestOptions::Conversations::Always;
            options.stripDeviceSuffix = false;
            options.requireName = false;
            options.skipUnchanged = m_friendsIngested;
            QSet<QString> changedIds;
            {
                const ConversationBatch batch(m_conversationModel, m_offlineStore);
                const QSet<QString> resolved = ingestProfiles(friendProfiles, options, &changedIds);
                for (const QString& id : removed) persistProfile(id, false);
                if (options.skipUnchanged) {
                    for (const QString& id : added) {
                        if (!changedIds.contains(id)) persistProfile(id, false);
                    }
                }
                refreshGroupSenderPrefixes(options.skipUnchanged ? changedIds : resolved);
            }
            const bool contactsDirty = !options.skipUnchanged || !changedIds.isEmpty() || !removed.isEmpty()
                || !added.isEmpty();
            m_friendsIngested = true;
            m_friendBook->learnBirthdays(friendProfiles);
            if (contactsDirty) {
                m_groupMembersCache.clear();
                rebuildContacts();
            }
            const QString cloudId = myCloudId();
            if (!cloudId.isEmpty() && m_users.value(cloudId).avatar.isEmpty() && !m_unresolvedMembers.contains(cloudId)) {
                m_pendingUserLookups.insert(cloudId);
                m_userLookupTimer->start();
            }
        }
        finishJob();
    });

    session->fetchGroupIds([this, finishJob, gen](bool ok, const QJsonValue& data, const QString&, int) {
        if (gen != m_accountLoadGen) return;
        if (ok) {
            const QJsonObject gridMap = data.toObject().value("gridVerMap").toObject();
            QStringList changedIds;
            for (auto it = gridMap.constBegin(); it != gridMap.constEnd(); ++it) {
                const QString id = it.key();
                restoreDeletedGroupChat(id);
                m_groupIds.insert(id);
                const QString ver = it.value().toVariant().toString();
                if (ver.isEmpty() || !m_groups.contains(id) || m_groupVersions.value(id) != ver) {
                    changedIds << id;
                    if (!ver.isEmpty()) m_groupVersions.insert(id, ver);
                }
            }
            if (!changedIds.isEmpty()) loadGroupInfo(changedIds);
        }
        finishJob();
    });

    session->fetchPinnedConversations([this, finishJob, gen](bool ok, const QJsonValue& data, const QString&, int) {
        if (gen != m_accountLoadGen) return;
        if (ok) m_conversationActions->applyPinnedList(data.toObject().value("conversations").toArray());
        finishJob();
    });

    m_conversationActions->requestMuteSnapshot();
    m_blockList->refresh();
    if (!m_bankAccounts->loading()) m_bankAccounts->refresh();
}

void ZaloClient::loadGroupInfo(const QStringList& groupIds) {
    const quint64 gen = m_logoutGen;
    for (int i = 0; i < groupIds.size(); i += kGroupInfoBatch) {
        const QStringList batch = groupIds.mid(i, kGroupInfoBatch);
        m_apiClient->session()->fetchGroupInfo(batch, [this, batch, gen](bool ok, const QJsonValue& data, const QString&, int) {
            if (gen != m_logoutGen) return;
            for (const QString& id : batch) m_groupLookupInFlight.remove(id);
            if (ok) {
                applyGroupInfo(data.toObject().value("gridInfoMap").toObject());
            } else {
                for (const QString& id : batch) m_groupVersions.remove(id);
            }
        });
    }
}

void ZaloClient::applyGroupInfo(const QJsonObject& map) {
    std::optional<ConversationBatch> batch(std::in_place, m_conversationModel, m_offlineStore);
    for (auto it = map.begin(); it != map.end(); ++it) {
        if (isGroupChatDeleted(it.key())) continue;
        const QJsonObject g = it.value().toObject();
        QString avatar = g.value("avt").toString();
        if (avatar.isEmpty()) avatar = g.value("fullAvt").toString();
        const Profile fresh{g.value("name").toString(), avatar, g.value("totalMember").toInt()};
        const bool detailsChanged = !m_groups.contains(it.key()) || !m_groupIds.contains(it.key())
            || m_groups.value(it.key()).memberCount != fresh.memberCount;
        m_groups[it.key()] = fresh;
        rememberFullAvatar(it.key(), g.value("fullAvt").toString(), avatar);
        QString desc = g.value("desc").toString();
        if (desc.isEmpty()) desc = g.value("gdesc").toString();
        const QString pendingActor = m_pendingDescActors.take(it.key());
        if (m_groupDescs.value(it.key()) != desc) {
            m_groupDescs.insert(it.key(), desc);
            emit groupDescriptionChanged(it.key());
            if (!pendingActor.isEmpty())
                addSystemNotice(it.key(), true, L("%1 đã cập nhật mô tả nhóm", "%1 updated the group description").arg(pendingActor),
                                QDateTime::currentMSecsSinceEpoch());
        }
        m_groupIds.insert(it.key());
        m_groupAdmin->rememberSettings(it.key(), g.value("setting").toObject());
        m_groupAdmin->rememberGroupMeta(it.key(), g.value("type").toInt(1), g.value("subType").toInt(0),
                                        g.value("maxMember").toInt(0));
        m_groupAdmin->rememberPendingApprove(it.key(), g.value("pendingApprove"));
        if (m_conversationModel->contains(it.key())) applyProfileToConversation(it.key(), detailsChanged);
        persistProfile(it.key(), true);

        GroupRoster roster;
        for (const QJsonValue& v : g.value("memVerList").toArray()) {
            QString id = v.toString();
            const int sep = id.lastIndexOf('_');
            if (sep > 0) id.truncate(sep);
            if (!id.isEmpty()) roster.members << id;
        }
        if (roster.members.isEmpty()) {
            for (const QJsonValue& v : g.value("memberIds").toArray()) roster.members << idOf(v);
        }
        for (const QJsonValue& v : g.value("adminIds").toArray()) roster.admins.insert(idOf(v));
        roster.creator = idOf(g.value("creatorId"));
        if (!roster.creator.isEmpty() && !roster.members.contains(roster.creator)) roster.members.prepend(roster.creator);
        if (!roster.members.isEmpty()) {
            roster.indexMembers();
            if (it.key() != m_currentConvId && !avatar.isEmpty() && !m_wantedRosters.contains(it.key())) roster.members = QStringList();
            m_groupRosters.insert(it.key(), roster);
            m_groupMembersCache.remove(it.key());
            emit groupMembersChanged(it.key());
            dropLockedDraft(it.key());
            if (it.key() == m_currentConvId) emit composerStateChanged();
            if (m_receiptRosters.remove(it.key())) fetchThreadReceipts(it.key());
        }
        updateGroupComposite(it.key());
    }
    batch.reset();
    rebuildContacts();
}

void ZaloClient::requestGroupRoster(const QString& groupId) {
    m_wantedRosters.insert(groupId);
    if (!m_isLoggedIn || m_groupLookupInFlight.contains(groupId)) return;
    m_groupLookupInFlight.insert(groupId);
    loadGroupInfo({groupId});
}

void ZaloClient::updateGroupComposite(const QString& groupId) {
    if (!m_groups.value(groupId).avatar.isEmpty()) {
        m_conversationModel->setMemberAvatars(groupId, {});
        return;
    }
    const QStringList roster = m_groupRosters.value(groupId).members;
    if (roster.isEmpty()) return;
    QVariantList members;
    bool missing = false;
    for (const QString& id : roster) {
        const bool isMe = !m_myUid.isEmpty() && id == m_myUid;
        const QString avatar = isMe ? m_userAvatar : m_users.value(id).avatar;
        const QString name = isMe ? m_userName : displayNameOf(id);
        if (avatar.isEmpty() && name.isEmpty() && !isMe && !m_compositeAsked.contains(id)) {
            m_compositeLookups.insert(id);
            missing = true;
        }
        members.append(QVariantMap{{"avatar", avatar}, {"name", name}});
        if (members.size() >= 4) break;
    }
    m_conversationModel->setMemberAvatars(groupId, members);
    if (missing && !m_compositeLookupTimer->isActive()) m_compositeLookupTimer->start();
}

QSet<QString> ZaloClient::ingestProfiles(const QJsonObject& profiles, const ProfileIngestOptions& options,
                                         QSet<QString>* changed) {
    QSet<QString> ingested;
    for (auto it = profiles.begin(); it != profiles.end(); ++it) {
        QString uid = it.key();
        if (options.stripDeviceSuffix && uid.endsWith(QLatin1String("_0"))) uid.chop(2);
        if (options.skipExisting && !m_users.value(uid).name.isEmpty()) continue;
        const QJsonObject p = it.value().toObject();
        const bool myDocuments = options.myDocumentsAlias && uid == myCloudId();
        const QString name = myDocuments ? L("My Documents", "My Documents") : pickName(p);
        if (options.requireName && name.isEmpty()) continue;
        const QString avatar = p.value("avatar").toString();
        const auto previous = m_users.constFind(uid);
        const bool sameProfile = previous != m_users.cend() && previous->name == name && previous->avatar == avatar;
        const bool wasOfficial = m_officialIds.contains(uid);
        const bool couldCall = !m_inactiveIds.contains(uid) && !m_blockList->contains(uid);
        ingested.insert(uid);
        m_users[uid] = {name, avatar, 0};
        if (myDocuments && avatar.isEmpty()) m_unresolvedMembers.insert(uid);
        noteAccountFlags(uid, p);
        const bool sameStanding = wasOfficial == m_officialIds.contains(uid);
        const bool canCall = !m_inactiveIds.contains(uid) && !m_blockList->contains(uid);
        const bool unchanged = sameProfile && sameStanding;
        if (!unchanged && changed) changed->insert(uid);
        if (options.skipUnchanged && unchanged) continue;
        const bool applyConversation = options.conversations == ProfileIngestOptions::Conversations::Always
            || (options.conversations == ProfileIngestOptions::Conversations::IfPresent && m_conversationModel->contains(uid));
        if (applyConversation) applyProfileToConversation(uid, !sameStanding || couldCall != canCall);
        persistProfile(uid, false);
    }
    return ingested;
}

void ZaloClient::lookupCompositeMembers() {
    if (!m_isLoggedIn || m_compositeLookupInFlight || m_compositeLookups.isEmpty()) return;
    constexpr int kMaxCompositeRetries = 3;
    QStringList batch;
    for (auto it = m_compositeLookups.begin(); it != m_compositeLookups.end() && batch.size() < 100;) {
        batch << *it;
        m_compositeAsked.insert(*it);
        it = m_compositeLookups.erase(it);
    }
    m_compositeLookupInFlight = true;
    const quint64 gen = m_accountLoadGen;
    m_apiClient->session()->fetchGroupMembersInfo(batch, [this, gen, batch](bool ok, const QJsonValue& data, const QString&, int) {
        if (gen != m_accountLoadGen) return;
        m_compositeLookupInFlight = false;
        if (ok) {
            std::optional<ConversationBatch> rows(std::in_place, m_conversationModel, m_offlineStore);
            ProfileIngestOptions options;
            options.skipExisting = true;
            const QSet<QString> named = ingestProfiles(data.toObject().value("profiles").toObject(), options);
            refreshGroupSenderPrefixes(named);
            for (auto g = m_groupRosters.cbegin(); g != m_groupRosters.cend(); ++g) {
                bool affected = false;
                for (const QString& id : g->members) {
                    if (named.contains(id)) {
                        affected = true;
                        break;
                    }
                }
                if (!affected) continue;
                m_groupMembersCache.remove(g.key());
                if (m_groups.value(g.key()).avatar.isEmpty()) updateGroupComposite(g.key());
            }
            rows.reset();
            m_messageModel->refreshSenders();
        }
        for (const QString& id : batch) {
            if (!displayNameOf(id).isEmpty()) {
                m_compositeRetries.remove(id);
                continue;
            }
            const int attempts = ++m_compositeRetries[id];
            if (attempts > kMaxCompositeRetries) continue;
            m_compositeAsked.remove(id);
            m_compositeLookups.insert(id);
        }
        if (!m_compositeLookups.isEmpty() && !m_compositeLookupTimer->isActive()) m_compositeLookupTimer->start();
    });
}

QVariantList ZaloClient::groupMembers(const QString& groupId) {
    if (groupId.isEmpty()) return {};
    const GroupRoster roster = m_groupRosters.value(groupId);
    if (roster.members.isEmpty()) {
        requestGroupRoster(groupId);
        return {};
    }
    if (const QVariantList* cached = m_groupMembersCache.object(groupId)) return *cached;
    QVariantList owner, admins, members;
    bool missing = false;
    for (const QString& id : roster.members) {
        const bool isMe = !m_myUid.isEmpty() && id == m_myUid;
        const QString name = isMe ? m_userName : displayNameOf(id);
        const QString realName = isMe ? m_userName : m_users.value(id).name;
        if (realName.isEmpty() && !isMe) missing = true;
        const QString role = id == roster.creator ? QStringLiteral("owner")
                             : roster.admins.contains(id) ? QStringLiteral("admin") : QStringLiteral("member");
        const QVariantMap entry{{QStringLiteral("id"), id}, {QStringLiteral("name"), name},
                                {QStringLiteral("realName"), realName},
                                {QStringLiteral("foldedName"), foldForSearch(name)},
                                {QStringLiteral("avatar"), isMe ? m_userAvatar : m_users.value(id).avatar},
                                {QStringLiteral("role"), role}, {QStringLiteral("isMe"), isMe}};
        (role == "owner" ? owner : role == "admin" ? admins : members).append(entry);
    }
    if (missing) resolveGroupMembers(groupId);
    const QVariantList result = owner + admins + members;
    const int cost = qBound(kGroupMembersCacheRows / kGroupMembersCacheGroups, int(result.size()), kGroupMembersCacheRows);
    m_groupMembersCache.insert(groupId, new QVariantList(result), cost);
    return result;
}

QString ZaloClient::myGroupRole(const QString& groupId) const {
    const auto it = m_groupRosters.constFind(groupId);
    if (it == m_groupRosters.cend() || m_myUid.isEmpty()) return {};
    if (it->creator == m_myUid) return QStringLiteral("owner");
    if (it->admins.contains(m_myUid)) return QStringLiteral("admin");
    return it->hasMember(m_myUid) ? QStringLiteral("member") : QString();
}

void ZaloClient::resolveGroupMembers(const QString& groupId) {
    if (!m_isLoggedIn || m_memberLookupInFlight.contains(groupId)) return;
    QStringList unknown;
    for (const QString& id : m_groupRosters.value(groupId).members) {
        if (id != m_myUid && m_users.value(id).name.isEmpty() && !m_unresolvedMembers.contains(id)) unknown << id;
    }
    if (unknown.isEmpty()) return;
    m_memberLookupInFlight.insert(groupId);
    fetchMemberBatch(groupId, unknown, 0, {});
}

void ZaloClient::fetchMemberBatch(const QString& groupId, const QStringList& ids, qsizetype done, const QJsonObject& found) {
    const quint64 gen = m_logoutGen;
    QPointer<ZaloClient> self(this);
    const QStringList batch = ids.mid(done, kMemberInfoBatch);
    m_apiClient->session()->fetchGroupMembersInfo(batch, [self, gen, groupId, ids, found, done, asked = done + batch.size()](
                                                             bool ok, const QJsonValue& data, const QString&, int) {
        if (!self || gen != self->m_logoutGen) return;
        const bool finished = !ok || asked >= ids.size();
        QJsonObject profiles = found;
        if (ok) {
            const QJsonObject page = data.toObject().value("profiles").toObject();
            for (auto it = page.begin(); it != page.end(); ++it) profiles.insert(it.key(), it.value());
        }
        if (!finished && done > 0) {
            self->fetchMemberBatch(groupId, ids, asked, profiles);
            return;
        }
        const qsizetype answered = ok ? asked : done;
        bool learned = false;
        if (!profiles.isEmpty()) self->ingestMemberProfiles(profiles);
        for (const QString& id : ids.first(answered)) {
            if (self->m_users.value(id).name.isEmpty()) self->m_unresolvedMembers.insert(id);
            else learned = true;
        }
        const bool mayAskAgain = finished && ok && learned;
        if (mayAskAgain) self->m_memberLookupInFlight.remove(groupId);
        if (ok || !profiles.isEmpty()) {
            self->updateGroupComposite(groupId);
            emit self->groupMembersChanged(groupId);
        }
        if (!finished) self->fetchMemberBatch(groupId, ids, asked, {});
        else if (!mayAskAgain) self->m_memberLookupInFlight.remove(groupId);
    });
}

QList<Views::GroupInviteTarget> ZaloClient::groupsForInvite(const QString& userId) const {
    QList<Views::GroupInviteTarget> rows;
    rows.reserve(m_groupIds.size());
    for (const QString& id : m_groupIds) {
        const Profile p = m_groups.value(id);
        if (p.name.isEmpty()) continue;
        const auto roster = m_groupRosters.constFind(id);
        const bool isMember = roster != m_groupRosters.cend() && roster->hasMember(userId);
        rows.append({id, p.name, p.avatar, int(p.memberCount), isMember, foldForSearch(p.name)});
    }
    return sortedByName(std::move(rows), &Views::GroupInviteTarget::name);
}

void ZaloClient::loadInviteGroups(Views::GroupInviteModel* model, const QString& userId) const {
    if (model) model->setRows(groupsForInvite(userId));
}

QVariantMap ZaloClient::nextVoiceAfter(const QString& msgId) const {
    const QString conv = threadOfMessage(msgId);
    if (conv.isEmpty()) return {};
    bool after = false;
    for (const auto& m : m_messageModel->threadOf(conv)) {
        if (after && m.type() == Models::MessageType::Voice && !m.isRecalled && !m.href().isEmpty())
            return {{QStringLiteral("id"), m.id}, {QStringLiteral("url"), m.href()}};
        if (m.id == msgId) after = true;
    }
    return {};
}

void ZaloClient::setScrollAnchor(const QString& convId, const QString& msgId) {
    if (convId.isEmpty()) return;
    m_scrollAnchors.remove(convId);
    if (msgId.isEmpty() || !m_settings->rememberScrollPosition()) return;
    m_scrollAnchors.insert(convId, msgId);
    while (m_scrollAnchors.size() > kMaxScrollAnchors) m_scrollAnchors.removeOldest();
}

QString ZaloClient::scrollAnchor(const QString& convId) const {
    return m_settings->rememberScrollPosition() ? m_scrollAnchors.value(convId) : QString();
}

bool ZaloClient::kikiAvailable() const {
    return (m_apiClient && m_apiClient->session())
        ? m_apiClient->session()->kikiAssistantConfig().value(QStringLiteral("enable")).toVariant().toBool()
        : false;
}

QString ZaloClient::kikiUrl() const {
    return (m_apiClient && m_apiClient->session())
        ? m_apiClient->session()->kikiAssistantConfig().value(QStringLiteral("h5_url")).toString()
        : QString();
}

void ZaloClient::setKikiState(const QString& state) {
    if (m_kikiState == state) return;
    m_kikiState = state;
    emit kikiStateChanged();
}

void ZaloClient::openKiki() {
    if (m_kikiState == QLatin1String("loading")) return;
    ZaloSession* session = m_apiClient ? m_apiClient->session() : nullptr;
    const QString domain = kikiUrl().trimmed();
    if (!session || !kikiAvailable() || domain.isEmpty()) {
        setKikiState(QStringLiteral("error"));
        return;
    }
    QPointer<ZaloClient> self(this);
    const quint64 gen = m_logoutGen;
    const bool sent = session->requestInAppLink(domain, [self, gen](ZaloSession::InAppLinkResult result, int, const QString& url) {
        if (!self || gen != self->m_logoutGen) return;
        if (result == ZaloSession::InAppLinkResult::Ok && self->m_links->openExternalUrl(url)) {
            self->setKikiState(QStringLiteral("idle"));
            return;
        }
        const bool offline = result == ZaloSession::InAppLinkResult::TimedOut && !self->m_isConnected;
        self->setKikiState(offline ? QStringLiteral("offline") : QStringLiteral("error"));
    });
    setKikiState(sent ? QStringLiteral("loading") : QStringLiteral("offline"));
}

QHash<QString, QJsonArray> ZaloClient::deliveredCandidates(const QJsonArray& msgs, bool isGroup) const {
    QHash<QString, QJsonArray> out;
    for (const QJsonValue& v : msgs) {
        const QJsonObject m = v.toObject();
        const QString from = idOf(m.value("uidFrom"));
        if (from.isEmpty() || from == "0" || from == m_myUid) continue;
        const QString type = m.value("msgType").toString();
        if (type == QLatin1String("chat.delete") || type == QLatin1String("group.poll")) continue;
        if (!MessageRemoval::undoTargetOf(m).isEmpty()) continue;
        if (idOf(m.value("msgId")).isEmpty()) continue;
        out[isGroup ? idOf(m.value("idTo")) : from].append(m);
    }
    return out;
}

void ZaloClient::sendDeliveredReceipts(const QJsonArray& msgs, bool isGroup) {
    if (!m_isLoggedIn || m_settings->blockDelivered()) return;
    const auto byThread = deliveredCandidates(msgs, isGroup);
    for (auto it = byThread.cbegin(); it != byThread.cend(); ++it) {
        m_apiClient->session()->sendDelivered(it.key(), isGroup, it.value(), [](bool, const QJsonValue&, const QString&, int) {});
    }
}

void ZaloClient::resolveUnknownUsers() {
    if (m_pendingUserLookups.isEmpty() || m_userLookupInFlight) return;
    QStringList ids;
    for (auto it = m_pendingUserLookups.begin(); it != m_pendingUserLookups.end() && ids.size() < 100;) {
        ids << *it;
        it = m_pendingUserLookups.erase(it);
    }
    m_userLookupInFlight = true;
    const quint64 gen = m_accountLoadGen;
    m_apiClient->session()->fetchUserInfo(ids, [this, ids, gen](bool ok, const QJsonValue& data, const QString&, int) {
        if (gen != m_accountLoadGen) return;
        m_userLookupInFlight = false;
        if (!m_pendingUserLookups.isEmpty()) m_userLookupTimer->start();
        QSet<QString> resolved;
        if (ok) {
            ProfileIngestOptions options;
            options.conversations = ProfileIngestOptions::Conversations::Always;
            options.myDocumentsAlias = true;
            resolved = ingestAndRefresh(data.toObject().value("changed_profiles").toObject(), options);
        }
        QStringList missing;
        for (const QString& id : ids) {
            if (!resolved.contains(id) && displayNameOf(id).isEmpty() && !m_unresolvedMembers.contains(id)) {
                missing << id;
            }
        }
        if (missing.isEmpty() || !m_isLoggedIn || !m_apiClient->session()) return;
        m_apiClient->session()->fetchMiniProfiles(missing, [this, missing, gen](bool okMini, const QJsonValue& dataMini,
                                                                                const QString&, int) {
            if (gen != m_accountLoadGen) return;
            const QSet<QString> miniResolved = okMini ? ingestMiniProfiles(dataMini) : QSet<QString>();
            QStringList stillMissing;
            for (const QString& id : missing) {
                if (!miniResolved.contains(id) && displayNameOf(id).isEmpty() && !m_unresolvedMembers.contains(id)) {
                    stillMissing << id;
                }
            }
            if (stillMissing.isEmpty() || !m_isLoggedIn || !m_apiClient->session()) return;
            m_apiClient->session()->fetchGroupMembersInfo(stillMissing, [this, stillMissing, gen](bool ok2, const QJsonValue& d2,
                                                                                        const QString&, int) {
                if (gen != m_accountLoadGen || !ok2) return;
                ingestMemberProfiles(d2.toObject().value("profiles").toObject(), stillMissing);
            });
        });
    });
}

QSet<QString> ZaloClient::ingestMiniProfiles(const QJsonValue& data) {
    const QJsonObject root = data.toObject();
    QJsonObject profiles = root.value("profiles").toObject();
    if (profiles.isEmpty()) profiles = root.value("changed_profiles").toObject();
    if (profiles.isEmpty()) profiles = root.value("data").toObject();
    if (profiles.isEmpty()) return {};
    return ingestMemberProfiles(profiles);
}

QSet<QString> ZaloClient::ingestMemberProfiles(const QJsonObject& profiles, const QStringList& asked) {
    ProfileIngestOptions options;
    options.conversations = ProfileIngestOptions::Conversations::IfPresent;
    const QSet<QString> resolved = ingestAndRefresh(profiles, options);
    for (const QString& id : asked) {
        if (displayNameOf(id).isEmpty()) m_unresolvedMembers.insert(id);
    }
    return resolved;
}

QSet<QString> ZaloClient::ingestAndRefresh(const QJsonObject& profiles, const ProfileIngestOptions& options) {
    QSet<QString> resolved;
    {
        const ConversationBatch batch(m_conversationModel, m_offlineStore);
        resolved = ingestProfiles(profiles, options);
        refreshGroupSenderPrefixes(resolved);
    }
    const auto cachedGroups = m_groupMembersCache.keys();
    for (const QString& groupId : cachedGroups) {
        const QStringList members = m_groupRosters.value(groupId).members;
        if (std::any_of(members.cbegin(), members.cend(), [&resolved](const QString& id) { return resolved.contains(id); })) {
            m_groupMembersCache.remove(groupId);
        }
    }
    m_messageModel->refreshSenders();
    return resolved;
}

void ZaloClient::queueUnknownSenders(int first, int last) {
    bool queued = false;
    QSet<QString> checked;
    auto maybeQueue = [&](const QString& uid) {
        if (uid.isEmpty() || uid == QLatin1String("0") || uid == QLatin1String("-1")
            || uid == QLatin1String("system") || uid == m_myUid) return;
        if (checked.contains(uid)) return;
        checked.insert(uid);
        if (!displayNameOf(uid).isEmpty() || m_groupIds.contains(uid) || m_unresolvedMembers.contains(uid)) return;
        m_pendingUserLookups.insert(uid);
        queued = true;
    };
    const auto& thread = m_messageModel->threadOf(m_currentConvId);
    for (int row = qMax(0, first); row <= last && row < thread.size(); ++row) {
        const auto& item = thread.at(row);
        maybeQueue(item.senderId);
        for (const auto& men : item.mentions()) {
            maybeQueue(men.uid);
        }
        if (!m_rawMessages.isEmpty()) {
            const auto raw = m_rawMessages.constFind(item.id);
            if (raw != m_rawMessages.constEnd() && !raw->isEmpty()) {
                maybeQueue(idOf(raw->value("quote").toObject().value("ownerId")));
            }
        }
    }
    if (queued && m_isLoggedIn) m_userLookupTimer->start();
}

void ZaloClient::rebuildContacts() {
    if (m_friendIds.size() + m_groups.size() <= 50) {
        if (m_rebuildContactsTimer) m_rebuildContactsTimer->stop();
        rebuildContactsNow();
        return;
    }
    if (m_rebuildContactsTimer && !m_rebuildContactsTimer->isActive())
        m_rebuildContactsTimer->start();
}

void ZaloClient::rebuildContactsNow() {
    QVector<Models::ContactItem> items;
    items.reserve(m_friendIds.size() + m_groups.size());
    for (const QString& uid : m_friendIds) {
        const Profile p = m_users.value(uid);
        Models::ContactItem c;
        c.id = uid;
        c.name = displayNameOf(uid);
        c.avatarUrl = p.avatar;
        c.isOnline = m_presence->isOnline(uid);
        c.category = "friends";
        items.append(c);
    }
    for (auto it = m_groups.cbegin(); it != m_groups.cend(); ++it) {
        Models::ContactItem c;
        c.id = it.key();
        c.name = it->name;
        c.avatarUrl = it->avatar;
        c.isGroup = true;
        c.memberCount = it->memberCount;
        c.isOnline = m_presence->isOnline(c.id);
        c.category = "groups";
        items.append(c);
    }
    if (m_conversationModel) {
        const QString cloudId = myCloudId();
        for (const Models::ConversationItem& conv : m_conversationModel->conversations()) {
            if (conv.id == cloudId || m_friendIds.contains(conv.id)) continue;
            Models::ContactItem c;
            c.id = conv.id;
            c.name = !conv.name.trimmed().isEmpty() ? conv.name : displayNameOf(conv.id);
            c.avatarUrl = conv.avatarUrl;
            c.isOnline = m_presence->isOnline(conv.id);
            if (c.name.trimmed().isEmpty() && !conv.isGroup) {
                c.name = L("Người dùng Zalo", "Zalo user");
                c.category = "deleted";
            } else if (m_conversationModel->isOfficialConversation(conv)) {
                c.category = "oa";
            } else if (!m_settings->hideStrangers() && m_conversationModel->isStrangerConversation(conv)) {
                c.category = "strangers";
            } else {
                continue;
            }
            items.append(c);
        }
    }
    for (Models::ContactItem c : m_friendRequests->incoming()) {
        c.isOnline = m_presence->isOnline(c.id);
        items.append(c);
    }
    m_contactModel->setContacts(items);
    syncFriendContext();
}

void ZaloClient::refreshContacts() {
    if (!m_isLoggedIn) return;
    loadAccountData();
}

void ZaloClient::ensureConversation(const QString& threadId, bool isGroup) {
    if (threadId.isEmpty() || m_conversationModel->contains(threadId) || isGroupChatDeleted(threadId)) return;
    Models::ConversationItem item;
    item.id = threadId;
    item.isGroup = isGroup;
    item.isMuted = m_conversationActions->isMuted(threadId);
    item.isOnline = !isGroup && m_presence->isOnline(threadId);
    item.category = "priority";
    if (isGroup) {
        const Profile g = m_groups.value(threadId);
        item.name = g.name;
        item.avatarUrl = g.avatar;
        item.memberCount = g.memberCount;
        if (!m_groups.contains(threadId) && !m_groupLookupInFlight.contains(threadId)) {
            m_pendingGroupLookups.insert(threadId);
            if (m_groupLookupTimer && !m_groupLookupTimer->isActive()) m_groupLookupTimer->start();
            else if (!m_groupLookupTimer) loadGroupInfo({threadId});
        }
    } else {
        const Profile u = m_users.value(threadId);
        item.name = threadId == myCloudId() ? L("My Documents", "My Documents") : displayNameOf(threadId);
        item.avatarUrl = u.avatar;
        if (!m_users.contains(threadId)
            || (threadId == myCloudId() && m_users.value(threadId).avatar.isEmpty() && !m_unresolvedMembers.contains(threadId))) {
            m_pendingUserLookups.insert(threadId);
            m_userLookupTimer->start();
        }
    }
    m_conversationModel->upsertConversation(item);
    if (m_offlineStore) {
        m_offlineStore->saveConversation(item);
    }
    if (isGroup && m_groups.contains(threadId) && item.avatarUrl.isEmpty()) {
        if (m_groupRosters.value(threadId).members.isEmpty()) requestGroupRoster(threadId);
        else updateGroupComposite(threadId);
    }
}

void ZaloClient::applyProfileToConversation(const QString& id, bool detailsChanged) {
    const bool isGroup = m_groups.contains(id);
    Profile p = isGroup ? m_groups.value(id) : m_users.value(id);
    if (!isGroup) p.name = displayNameOf(id);
    const bool changed = m_conversationModel->updateProfile(id, p.name, p.avatar, isGroup ? p.memberCount : -1);
    if (changed && m_offlineStore) {
        m_offlineStore->saveConversation(m_conversationModel->conversation(id));
    }
    if (id != m_currentConvId) return;
    const auto show = [&detailsChanged](QString& shown, const QString& value) {
        if (value.isEmpty() || shown == value) return;
        shown = value;
        detailsChanged = true;
    };
    show(m_currentConvName, p.name);
    show(m_currentConvAvatar, p.avatar);
    if (changed || detailsChanged) emit currentConversationDetailsChanged();
}

QString ZaloClient::resolvedSenderName(const Models::MessageItem& item) const {
    if (item.isMine) return m_userName;
    const QString alias = m_aliases.value(item.senderId);
    if (!alias.isEmpty()) return alias;
    if (!item.senderName.isEmpty()) return item.senderName;
    return displayNameOf(item.senderId);
}

QString ZaloClient::previewPrefixFor(const Models::MessageItem& item, bool isGroup) const {
    if (item.isMine) return L("Bạn: ", "You: ");
    if (isGroup && item.type() != Models::MessageType::System) {
        const QString name = resolvedSenderName(item);
        if (!name.isEmpty()) return name + QStringLiteral(": ");
    }
    return QString();
}

void ZaloClient::refreshGroupSenderPrefixes(const QSet<QString>& uids) {
    if (uids.isEmpty() || m_lastGroupSender.isEmpty()) return;
    for (auto it = m_lastGroupSender.cbegin(); it != m_lastGroupSender.cend(); ++it) {
        if (!uids.contains(it.value().uid)) continue;
        const QString& convId = it.key();
        const auto conv = m_conversationModel->conversation(convId);
        if (conv.id.isEmpty() || !conv.isGroup || conv.lastTs != it.value().ts) continue;
        const QString name = displayNameOf(it.value().uid);
        if (name.isEmpty()) continue;
        m_conversationModel->setSenderPrefix(convId, name + QStringLiteral(": "));
        if (m_offlineStore) m_offlineStore->saveConversation(m_conversationModel->conversation(convId));
    }
}

void ZaloClient::setHiddenThreadsForTesting(const QSet<QString>& ids) {
    m_hiddenChats->setThreads(ids);
}

void ZaloClient::setHiddenPinHashForTesting(const QString& hash) {
    m_hiddenChats->applyRemotePin(hash);
}

int ZaloClient::stickerRevision() const {
    return m_stickerStore->revision();
}

bool ZaloClient::isConversationHidden(const QString& id) const {
    return m_hiddenChats->contains(id);
}

void ZaloClient::handleDeliveredTsReceipt(const QString& threadId, qint64 ts, bool isGroup) {
    if (threadId.isEmpty() || ts <= 0) return;
    QString msgId = m_messageModel->latestOwnMessageIdAtOrBefore(threadId, ts);
    if (msgId.isEmpty() && cacheUsable()) {
        msgId = m_offlineStore->latestOwnMessageIdAtOrBefore(threadId, ts);
    }
    if (!msgId.isEmpty()) handleDeliveredReceipt(threadId, msgId, isGroup);
}

}
