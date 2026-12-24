#pragma once

#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

#include <QCache>
#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <functional>
#include <QPointer>
#include <QRect>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantMap>
#include <memory>

class QNetworkAccessManager;

#include "models/conversation_model.h"
#include "models/message_model.h"
#include "models/contact_model.h"
#include "offline/offline_store.h"
#include "network/in_flight_keys.h"
#include "network/bounded_hash.h"

Q_MOC_INCLUDE("call/call_bridge.h")
Q_MOC_INCLUDE("media/voice_playback.h")
Q_MOC_INCLUDE("media/voice_recorder.h")
Q_MOC_INCLUDE("models/cloud_items_model.h")
Q_MOC_INCLUDE("models/emoji_catalog.h")
Q_MOC_INCLUDE("models/message_search_model.h")
Q_MOC_INCLUDE("models/poll_view.h")
Q_MOC_INCLUDE("models/rich_composer.h")
Q_MOC_INCLUDE("network/bank_directory.h")
Q_MOC_INCLUDE("network/business_tools.h")
Q_MOC_INCLUDE("network/group_admin.h")
Q_MOC_INCLUDE("network/hidden_chats.h")
Q_MOC_INCLUDE("network/label_manager.h")
Q_MOC_INCLUDE("network/message_translator.h")
Q_MOC_INCLUDE("network/pin_board.h")
Q_MOC_INCLUDE("network/sticker_store.h")
Q_MOC_INCLUDE("network/update_controller.h")
Q_MOC_INCLUDE("network/zalo_api_client.h")
Q_MOC_INCLUDE("offline/data_transfer.h")
Q_MOC_INCLUDE("offline/media_archive.h")
Q_MOC_INCLUDE("platform/app_lock.h")
Q_MOC_INCLUDE("platform/screenshot_service.h")
Q_MOC_INCLUDE("platform/shortcut_map.h")
Q_MOC_INCLUDE("platform/storage_manager.h")
Q_MOC_INCLUDE("platform/ui_state.h")
Q_MOC_INCLUDE("views/bank_views.h")
Q_MOC_INCLUDE("views/chat_controller_views.h")
Q_MOC_INCLUDE("views/chat_pin_views.h")
Q_MOC_INCLUDE("views/chat_reaction_views.h")
Q_MOC_INCLUDE("views/notification_center_views.h")
Q_MOC_INCLUDE("views/file_state_views.h")
Q_MOC_INCLUDE("views/label_views.h")
Q_MOC_INCLUDE("views/social_views.h")

namespace Zalos::Core::Call { class CallBridge; }
namespace Zalos::Core::Media { class VoiceRecorder; class VoicePlayback; }
namespace Zalos::Core::Models { class PollView; class PollVoteDraft; class RichComposer; class MessageSearchModel; class CloudItemsModel; class EmojiCatalog; }
namespace Zalos::Core::Offline { class MediaArchive; class DataTransfer; }
namespace Zalos::Core::Platform {
class DesktopNotifications; class SystemTrayController; class BackgroundPortal; class PrintPortal; class SoundEngine;
class AppLock; class ShortcutMap; class StorageManager; class ScreenshotService; class UiState;
}
namespace Zalos::Core::Views {
class LabelRowsView; class ShortcutKeysView; class ConversationMenuState; class ConversationBulkState; class BankAccountListView; class QrCodeView;
class SocialViews; class SocialUserView; class PinDetailView; class ReminderDetailView; class ReactionDetailView;
class FileStateView; class ChatController; class NotificationCenterModel;
}
namespace Zalos::Core::Sync { class MobileHistorySync; }
namespace Zalos::Core::Network {
class ZaloApiClient; class GroupAdmin; class LabelManager; class StickerStore; class PinBoard; class HiddenChats;
class BusinessTools; class BankDirectory; class MessageTranslator; class UpdateController;
class ZaloSession;
struct DeepLink;
struct ServiceHooks;
}


namespace Zalos::Core::Network {


class ZaloClient : public QObject {
    Q_OBJECT

    Q_PROPERTY(Zalos::Core::Offline::ZaloOfflineStore* offlineStore READ offlineStore CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Network::ZaloApiClient* apiClient READ apiClient CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Call::CallBridge* calls READ calls CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Media::VoiceRecorder* voiceRecorder READ voiceRecorder CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Platform::ShortcutMap* shortcuts READ shortcuts CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Platform::AppLock* appLock READ appLock CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Platform::StorageManager* storage READ storage CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Offline::MediaArchive* mediaArchive READ mediaArchive CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Offline::DataTransfer* dataTransfer READ dataTransfer CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Network::GroupAdmin* groupAdmin READ groupAdmin CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Network::LabelManager* labels READ labels CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Views::LabelRowsView* labelRows READ labelRows CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Views::ShortcutKeysView* screenshotShortcut READ screenshotShortcut CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Views::ShortcutKeysView* chatSearchShortcut READ chatSearchShortcut CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Views::BankAccountListView* bankAccountList READ bankAccountList CONSTANT FINAL)
    Q_PROPERTY(bool bankAccountsLoading READ bankAccountsLoading NOTIFY bankDataChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::SocialViews* social READ social CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Platform::UiState* ui READ ui CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Platform::ScreenshotService* screenshot READ screenshot CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Network::BusinessTools* business READ business CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Network::BankDirectory* bankDirectory READ bankDirectory CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Network::MessageTranslator* translator READ translator CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Network::StickerStore* stickers READ stickers CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Models::EmojiCatalog* emojis READ emojis CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Network::PinBoard* pins READ pins CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Models::MessageSearchModel* messageSearch READ messageSearch CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Models::MessageSearchModel* peopleSearch READ peopleSearch CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Models::MessageSearchModel* hiddenSearch READ hiddenSearch CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Models::CloudItemsModel* cloudItems READ cloudItems CONSTANT FINAL)
    Q_PROPERTY(bool sidebarLookupBusy READ sidebarLookupBusy NOTIFY sidebarLookupChanged FINAL)
    Q_PROPERTY(QString sidebarLookupError READ sidebarLookupError NOTIFY sidebarLookupChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::SocialUserView* sidebarLookupUser READ sidebarLookupUser CONSTANT FINAL)
    Q_PROPERTY(bool sidebarLookupHasResult READ sidebarLookupHasResult NOTIFY sidebarLookupChanged FINAL)
    Q_PROPERTY(Zalos::Core::Network::HiddenChats* hiddenChats READ hiddenChats CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Models::RichComposer* composer READ composer CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Views::ChatController* chatController READ chatController CONSTANT FINAL)
    Q_PROPERTY(bool showSyncPrompt READ showSyncPrompt NOTIFY syncPromptChanged FINAL)

    Q_PROPERTY(bool isLoggedIn READ isLoggedIn NOTIFY loginStateChanged FINAL)
    Q_PROPERTY(bool isRestoringSession READ isRestoringSession NOTIFY restoringSessionChanged FINAL)
    Q_PROPERTY(QString currentUserName READ currentUserName NOTIFY userProfileChanged FINAL)
    Q_PROPERTY(QString myUid READ myUid NOTIFY userProfileChanged FINAL)
    Q_PROPERTY(QString currentUserPhone READ currentUserPhone NOTIFY userProfileChanged FINAL)
    Q_PROPERTY(QString currentUserAvatar READ currentUserAvatar NOTIFY userProfileChanged FINAL)
    Q_PROPERTY(bool isOfflineMode READ isOfflineMode NOTIFY offlineModeChanged FINAL)
    Q_PROPERTY(bool isLoggingIn READ isLoggingIn NOTIFY loginStateChanged FINAL)
    Q_PROPERTY(bool hasLoginError READ hasLoginError NOTIFY loginStatusChanged FINAL)
    Q_PROPERTY(QString loginStatusMessage READ loginStatusMessage NOTIFY loginStatusChanged FINAL)
    Q_PROPERTY(QString qrImageUrl READ qrImageUrl NOTIFY qrCodeChanged FINAL)
    Q_PROPERTY(int qrSecondsRemaining READ qrSecondsRemaining NOTIFY qrTimerTick FINAL)
    Q_PROPERTY(int qrSize READ qrSize NOTIFY qrMatrixChanged FINAL)
    Q_PROPERTY(QVariantList qrMatrix READ qrMatrix NOTIFY qrMatrixChanged FINAL)
    Q_PROPERTY(QString qrRenderedUrl READ qrRenderedUrl NOTIFY qrMatrixChanged FINAL)
    Q_PROPERTY(int qrLoginStep READ qrLoginStep NOTIFY qrLoginStepChanged FINAL)
    Q_PROPERTY(QString scannedUserName READ scannedUserName NOTIFY qrLoginStepChanged FINAL)
    Q_PROPERTY(QString scannedUserAvatar READ scannedUserAvatar NOTIFY qrLoginStepChanged FINAL)

    Q_PROPERTY(QString currentConversationId READ currentConversationId NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(QString currentConversationName READ currentConversationName NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(QString currentConversationAvatar READ currentConversationAvatar NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(bool currentConversationIsGroup READ currentConversationIsGroup NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(bool currentConversationIsCloud READ currentConversationIsCloud NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(bool currentConversationIsOfficial READ currentConversationIsOfficial NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(bool currentConversationIsDeleted READ currentConversationIsDeleted NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(bool currentConversationCanCall READ currentConversationCanCall NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(bool currentConversationCanCreateGroup READ currentConversationCanCreateGroup NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(bool currentConversationCanShareContact READ currentConversationCanShareContact NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(QString composerLockReason READ composerLockReason NOTIFY composerStateChanged FINAL)
    Q_PROPERTY(bool composerLockDeletable READ composerLockDeletable NOTIFY composerStateChanged FINAL)
    Q_PROPERTY(int strangerRank READ strangerRank NOTIFY composerStateChanged FINAL)
    Q_PROPERTY(int currentConversationMemberCount READ currentConversationMemberCount NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(int currentGroupPendingCount READ currentGroupPendingCount NOTIFY currentGroupPendingCountChanged FINAL)
    Q_PROPERTY(bool currentConversationPinned READ currentConversationPinned NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(bool currentConversationMuted READ currentConversationMuted NOTIFY currentConversationChanged FINAL)
    Q_PROPERTY(bool currentConversationIsOnline READ currentConversationIsOnline NOTIFY conversationStatusChanged FINAL)
    Q_PROPERTY(bool isLoadingHistory READ isLoadingHistory NOTIFY historyLoadingChanged FINAL)
    Q_PROPERTY(bool isSyncing READ isSyncing NOTIFY syncStateChanged FINAL)
    Q_PROPERTY(QString myCloudId READ myCloudId NOTIFY userProfileChanged FINAL)
    Q_PROPERTY(QString myCloudAvatar READ myCloudAvatar NOTIFY userProfileChanged FINAL)
    Q_PROPERTY(QString currentConversationStatus READ currentConversationStatus NOTIFY conversationStatusChanged FINAL)
    Q_PROPERTY(bool currentConversationIsTyping READ currentConversationIsTyping NOTIFY conversationStatusChanged FINAL)
    Q_PROPERTY(bool currentConversationHasPresence READ currentConversationHasPresence NOTIFY conversationStatusChanged FINAL)
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY connectionStateChanged FINAL)
    Q_PROPERTY(QStringList currentMentionIds READ currentMentionIds NOTIFY currentMentionsChanged FINAL)
    Q_PROPERTY(QString pendingDeleteConversation READ pendingDeleteConversation NOTIFY pendingDeleteChanged FINAL)
    Q_PROPERTY(int pendingDeleteCount READ pendingDeleteCount NOTIFY pendingDeleteChanged FINAL)
    Q_PROPERTY(QString pendingRecallMessage READ pendingRecallMessage NOTIFY pendingRecallChanged FINAL)
    Q_PROPERTY(int composerUrgency READ composerUrgency WRITE setComposerUrgency NOTIFY composerUrgencyChanged FINAL)
    Q_PROPERTY(QVariantList gifResults READ gifResults NOTIFY gifResultsChanged FINAL)
    Q_PROPERTY(bool gifLoading READ gifLoading NOTIFY gifResultsChanged FINAL)
    Q_PROPERTY(QVariantList gifCategories READ gifCategories NOTIFY gifCategoriesChanged FINAL)
    Q_PROPERTY(QString downloadDirectory READ downloadDirectory NOTIFY settingsChanged FINAL)
    Q_PROPERTY(int brokenMediaRevision READ brokenMediaRevision NOTIFY brokenMediaChanged FINAL)
    Q_PROPERTY(int stickerRevision READ stickerRevision NOTIFY stickerRevisionChanged FINAL)
    Q_PROPERTY(bool isIncomingCallActive READ isIncomingCallActive NOTIFY incomingCallStateChanged FINAL)
    Q_PROPERTY(QString incomingCallerName READ incomingCallerName NOTIFY incomingCallStateChanged FINAL)
    Q_PROPERTY(Zalos::Core::Models::ConversationModel* conversationModel READ conversationModel CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Models::MessageModel* messageModel READ messageModel CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Models::ContactModel* contactModel READ contactModel CONSTANT FINAL)
    Q_PROPERTY(QString appLanguage READ appLanguage WRITE setAppLanguage NOTIFY appLanguageChanged FINAL)

    Q_PROPERTY(qint64 pollDialogId READ pollDialogId NOTIFY pollDialogChanged FINAL)
    Q_PROPERTY(bool pollDialogVoters READ pollDialogVoters NOTIFY pollDialogChanged FINAL)
    Q_PROPERTY(QString currentNavigationTab READ currentNavigationTab WRITE setCurrentNavigationTab NOTIFY navigationTabChanged FINAL)

    Q_PROPERTY(bool hasPinnedMessage READ hasPinnedMessage NOTIFY pinnedMessageChanged FINAL)
    Q_PROPERTY(QString currentPinnedMessageText READ currentPinnedMessageText NOTIFY pinnedMessageChanged FINAL)

    Q_PROPERTY(QString profileUserId READ profileUserId NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(bool profileIsSelf READ profileIsSelf NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(bool profileIsOnline READ profileIsOnline NOTIFY conversationStatusChanged FINAL)
    Q_PROPERTY(QString profileDisplayName READ profileDisplayName NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(QString profileZaloName READ profileZaloName NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(QString profileAvatar READ profileAvatar NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(QString profileFullAvatar READ profileFullAvatar NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(bool profileFeedBlocked READ profileFeedBlocked NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(QVariantList stickerSuggestions READ stickerSuggestions NOTIFY stickerSuggestionsChanged FINAL)
    Q_PROPERTY(QString phoneCardUid READ phoneCardUid NOTIFY phoneCardSuggestionChanged FINAL)
    Q_PROPERTY(QString phoneCardName READ phoneCardName NOTIFY phoneCardSuggestionChanged FINAL)
    Q_PROPERTY(QString phoneCardAvatar READ phoneCardAvatar NOTIFY phoneCardSuggestionChanged FINAL)
    Q_PROPERTY(QString profileCover READ profileCover NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(int profileGender READ profileGender NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(QString profileDob READ profileDob NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(QString profileBio READ profileBio NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(QString profilePhone READ profilePhone NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(bool profileIsFriend READ profileIsFriend NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(int profileFriendRequestState READ profileFriendRequestState NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(bool profileIsOfficial READ profileIsOfficial NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(bool profileIsBlocked READ profileIsBlocked NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(bool profileIsInactive READ profileIsInactive NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(bool currentConversationBlocked READ currentConversationBlocked NOTIFY composerStateChanged FINAL)
    Q_PROPERTY(bool profileLoading READ profileLoading NOTIFY currentProfileChanged FINAL)

    Q_PROPERTY(int mobileSyncState READ mobileSyncState NOTIFY mobileSyncStateChanged FINAL)
    Q_PROPERTY(QString mobileSyncStatus READ mobileSyncStatus NOTIFY mobileSyncStateChanged FINAL)
    Q_PROPERTY(int mobileSyncProgress READ mobileSyncProgress NOTIFY mobileSyncProgressChanged FINAL)

    Q_PROPERTY(QVariantMap replyTarget READ replyTarget NOTIFY replyTargetChanged FINAL)
    Q_PROPERTY(QVariantList scheduledMessages READ scheduledMessages NOTIFY scheduledMessagesChanged FINAL)
    Q_PROPERTY(bool historyExhausted READ historyExhausted NOTIFY historyLoadingChanged FINAL)
    Q_PROPERTY(bool notifyNewMessage READ notifyNewMessage WRITE setNotifyNewMessage NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool notifyReactions READ notifyReactions WRITE setNotifyReactions NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool notifyFriendRequests READ notifyFriendRequests WRITE setNotifyFriendRequests NOTIFY settingsChanged FINAL)
    Q_PROPERTY(int unreadFriendRequestCount READ unreadFriendRequestCount NOTIFY unreadFriendRequestCountChanged FINAL)
    Q_PROPERTY(int currentUnreadReactionCount READ currentUnreadReactionCount NOTIFY unreadReactionsChanged FINAL)
    Q_PROPERTY(QString currentUnreadReactionIcon READ currentUnreadReactionIcon NOTIFY unreadReactionsChanged FINAL)
    Q_PROPERTY(bool notifySound READ notifySound WRITE setNotifySound NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool notifyWhileOpen READ notifyWhileOpen WRITE setNotifyWhileOpen NOTIFY settingsChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::NotificationCenterModel* notificationCenter READ notificationCenter CONSTANT FINAL)
    Q_PROPERTY(bool antiPeeking READ antiPeeking WRITE setAntiPeeking NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool hideStrangers READ hideStrangers WRITE setHideStrangers NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool rememberScrollPosition READ rememberScrollPosition WRITE setRememberScrollPosition NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString defaultReaction READ defaultReaction WRITE setDefaultReaction NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString defaultReactionEmoji READ defaultReactionEmoji NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool defaultReactionIsCustom READ defaultReactionIsCustom NOTIFY settingsChanged FINAL)
    Q_PROPERTY(int interfaceScale READ interfaceScale WRITE setInterfaceScale NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool interfaceScaleRestartRequired READ interfaceScaleRestartRequired NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool customWindowFrame READ customWindowFrame WRITE setCustomWindowFrame NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool customWindowFrameActive READ customWindowFrameActive CONSTANT FINAL)
    Q_PROPERTY(bool windowFrameRestartRequired READ windowFrameRestartRequired NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString ownMessageSide READ ownMessageSide WRITE setOwnMessageSide NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString chatBackgroundMode READ chatBackgroundMode WRITE setChatBackgroundMode NOTIFY settingsChanged FINAL)
    Q_PROPERTY(qreal chatBackgroundOpacity READ chatBackgroundOpacity WRITE setChatBackgroundOpacity NOTIFY chatBackgroundOpacityChanged FINAL)
    Q_PROPERTY(QString chatBackgroundImage READ chatBackgroundImage NOTIFY chatBackgroundImageChanged FINAL)
    Q_PROPERTY(QString currentConversationBackground READ currentConversationBackground NOTIFY currentConversationBackgroundChanged FINAL)
    Q_PROPERTY(QString callBackgroundAvatar READ callBackgroundAvatar NOTIFY callBackgroundAvatarChanged FINAL)
    Q_PROPERTY(bool showLabelFolders READ showLabelFolders WRITE setShowLabelFolders NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString labelFolderStyle READ labelFolderStyle WRITE setLabelFolderStyle NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString labelFolderBadge READ labelFolderBadge WRITE setLabelFolderBadge NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool labelFolderShowCount READ labelFolderShowCount WRITE setLabelFolderShowCount NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString conversationLabelStyle READ conversationLabelStyle WRITE setConversationLabelStyle NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString currentDeviceSummary READ currentDeviceSummary CONSTANT FINAL)
    Q_PROPERTY(bool composerCompact READ composerCompact WRITE setComposerCompact NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString sendKey READ sendKey WRITE setSendKey NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString composerSendHint READ composerSendHint NOTIFY composerSendHintChanged FINAL)
    Q_PROPERTY(QString mapProvider READ mapProvider WRITE setMapProvider NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool showBusinessButton READ showBusinessButton WRITE setShowBusinessButton NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool showKikiButton READ showKikiButton WRITE setShowKikiButton NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool hardwareAcceleration READ hardwareAcceleration WRITE setHardwareAcceleration NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool hardwareAccelerationRestartRequired READ hardwareAccelerationRestartRequired NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool hardwareAccelerationFailed READ hardwareAccelerationFailed NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString renderBackendChoice READ renderBackendChoice WRITE setRenderBackendChoice NOTIFY settingsChanged FINAL)
    Q_PROPERTY(int vulkanSupport READ vulkanSupport NOTIFY vulkanSupportChanged FINAL)
    Q_PROPERTY(int vulkanIssue READ vulkanIssue NOTIFY vulkanSupportChanged FINAL)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT FINAL)
    Q_PROPERTY(QString qtRuntimeVersion READ qtRuntimeVersion CONSTANT FINAL)
    Q_PROPERTY(QString rendererBackend READ rendererBackend NOTIFY appLanguageChanged FINAL)
    Q_PROPERTY(bool softwareRenderer READ softwareRenderer CONSTANT FINAL)
    Q_PROPERTY(bool multimediaAvailable READ multimediaAvailable CONSTANT FINAL)
    Q_PROPERTY(QString platformName READ platformName CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Network::UpdateController* updates READ updates CONSTANT FINAL)
    Q_PROPERTY(bool startHiddenInTray READ startHiddenInTray WRITE setStartHiddenInTray NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool closeToTray READ closeToTray WRITE setCloseToTray NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool trayMonochrome READ trayMonochrome WRITE setTrayMonochrome NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool startWithSystem READ startWithSystem WRITE setStartWithSystem NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool trayAvailable READ trayAvailable NOTIFY trayAvailableChanged FINAL)
    Q_PROPERTY(bool launchHidden READ launchHidden CONSTANT FINAL)

    Q_PROPERTY(bool blockTyping READ blockTyping WRITE setBlockTyping NOTIFY privacySettingsChanged FINAL)
    Q_PROPERTY(bool blockDelivered READ blockDelivered WRITE setBlockDelivered NOTIFY privacySettingsChanged FINAL)
    Q_PROPERTY(bool blockSeen READ blockSeen WRITE setBlockSeen NOTIFY privacySettingsChanged FINAL)

    Q_PROPERTY(QString selectedRingtone READ selectedRingtone WRITE setSelectedRingtone NOTIFY soundSettingsChanged FINAL)
    Q_PROPERTY(QString selectedRingback READ selectedRingback WRITE setSelectedRingback NOTIFY soundSettingsChanged FINAL)
    Q_PROPERTY(QString selectedNotiSound READ selectedNotiSound WRITE setSelectedNotiSound NOTIFY soundSettingsChanged FINAL)
    Q_PROPERTY(bool isPreviewPlaying READ isPreviewPlaying NOTIFY previewPlayingChanged FINAL)
    Q_PROPERTY(QString currentPreviewSound READ currentPreviewSound NOTIFY previewPlayingChanged FINAL)
    Q_PROPERTY(QString currentPreviewType READ currentPreviewType NOTIFY previewPlayingChanged FINAL)

    Q_PROPERTY(QVariantList quickMessages READ quickMessages NOTIFY quickMessagesChanged FINAL)
    Q_PROPERTY(Zalos::Core::Media::VoicePlayback* voicePlayback READ voicePlayback CONSTANT FINAL)

    Q_PROPERTY(bool showOnlineStatus READ showOnlineStatus NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool displaySeenStatus READ displaySeenStatus NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool kikiAvailable READ kikiAvailable NOTIFY kikiStateChanged FINAL)
    Q_PROPERTY(QString kikiUrl READ kikiUrl NOTIFY kikiStateChanged FINAL)
    Q_PROPERTY(QString kikiState READ kikiState NOTIFY kikiStateChanged FINAL)
    Q_PROPERTY(bool displayOnRecommendFriend READ displayOnRecommendFriend NOTIFY serverSettingsChanged FINAL)

    Q_PROPERTY(QVariantList groupInvites READ groupInvites NOTIFY groupInvitesChanged FINAL)
    Q_PROPERTY(bool groupInvitesLoading READ groupInvitesLoading NOTIFY groupInvitesChanged FINAL)
    Q_PROPERTY(QVariantList friendRecommendations READ friendRecommendations NOTIFY friendRecommendationsChanged FINAL)
    Q_PROPERTY(bool recommendationsLoading READ recommendationsLoading NOTIFY friendRecommendationsChanged FINAL)
    Q_PROPERTY(QVariantList profileRelatedGroups READ profileRelatedGroups NOTIFY currentProfileChanged FINAL)
    Q_PROPERTY(QVariantList linkedDevices READ linkedDevices NOTIFY linkedDevicesChanged FINAL)
    Q_PROPERTY(QVariantList otherLinkedDeviceRows READ otherLinkedDeviceRows NOTIFY linkedDevicesChanged FINAL)
    Q_PROPERTY(QString currentLinkedDeviceTimeText READ currentLinkedDeviceTimeText NOTIFY linkedDevicesChanged FINAL)
    Q_PROPERTY(QVariantList defaultReactionPickerRows READ defaultReactionPickerRows CONSTANT FINAL)
    Q_PROPERTY(bool linkedDevicesLoading READ linkedDevicesLoading NOTIFY linkedDevicesChanged FINAL)
    Q_PROPERTY(QVariantList blockedUsers READ blockedUsers NOTIFY blockedUsersChanged FINAL)
    Q_PROPERTY(QVariantList cachedSystemSounds READ cachedSystemSounds NOTIFY systemSoundsChanged FINAL)
    Q_PROPERTY(bool addFriendViaPhone READ addFriendViaPhone NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool addFriendViaQr READ addFriendViaQr NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool addFriendViaGroup READ addFriendViaGroup NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool receiveStrangerMessage READ receiveStrangerMessage NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool acceptStrangerCall READ acceptStrangerCall NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(int viewBirthday READ viewBirthday NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool splitPriorityInbox READ splitPriorityInbox WRITE setSplitPriorityInbox NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(QVariantList reminders READ reminders NOTIFY remindersChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::ReminderDetailView* reminderDetail READ reminderDetail CONSTANT FINAL)
    Q_PROPERTY(QVariantList sentFriendRequests READ sentFriendRequests NOTIFY sentFriendRequestsChanged FINAL)
    Q_PROPERTY(bool sentRequestsLoading READ sentRequestsLoading NOTIFY sentFriendRequestsChanged FINAL)
    Q_PROPERTY(QVariantList myAvatarHistory READ myAvatarHistory NOTIFY myAvatarHistoryChanged FINAL)

public:
    QVariantList sentFriendRequests() const { return m_sentFriendRequests; }
    bool sentRequestsLoading() const { return m_sentRequestsLoading; }
    QVariantList myAvatarHistory() const { return m_myAvatarHistory; }
    static inline ZaloClient* s_instance = nullptr;
    explicit ZaloClient(QObject* parent = nullptr);

    bool isLoggedIn() const { return m_isLoggedIn; }
    bool isRestoringSession() const { return m_restoringSession; }
    QString currentUserName() const { return m_userName; }
    QString currentUserPhone() const { return m_userPhone; }
    QString currentUserAvatar() const { return m_userAvatar; }
    bool isOfflineMode() const { return m_isOfflineMode; }
    bool isLoggingIn() const { return m_isLoggingIn; }
    bool hasLoginError() const { return m_hasLoginError; }
    QString loginStatusMessage() const { return m_loginStatusMessage; }
    QString qrImageUrl() const { return m_qrImageUrl; }
    int qrSecondsRemaining() const { return m_qrSecondsRemaining; }
    int qrSize() const { return m_qrSize; }
    QVariantList qrMatrix() const { return m_qrMatrix; }
    QString qrRenderedUrl() const { return m_qrRenderedUrl; }
    int qrLoginStep() const { return m_qrLoginStep; }
    QString scannedUserName() const { return m_scannedUserName; }
    QString scannedUserAvatar() const { return m_scannedUserAvatar; }

    QString currentConversationId() const { return m_currentConvId; }
    QString currentConversationName() const { return m_currentConvName; }
    QString currentConversationAvatar() const { return m_currentConvAvatar; }
    QString currentConversationBackground() const;
    QString callBackgroundAvatar() const;
    QString fullAvatarOf(const QString& userId) const;
    void requestFullAvatar(const QString& userId);
    bool currentConversationIsGroup() const;
    bool currentConversationIsCloud() const;
    bool currentConversationIsOfficial() const;
    bool currentConversationIsDeleted() const;
    bool currentConversationCanCall() const;
    bool currentConversationCanCreateGroup() const;
    bool currentConversationCanShareContact() const;
    bool isOfficialOrSystemAccount(const QString& id, const QString& name) const;
    QString composerLockReason() const;
    QString composerLockReasonFor(const QString& convId) const;
    bool composerLockDeletable() const { return m_readOnlyThreads.contains(m_currentConvId); }
    int strangerRank() const { return m_strangerRanks.value(m_currentConvId).rank; }
    bool isThreadReadOnly(const QString& id) const { return m_readOnlyThreads.contains(id); }
    int currentConversationMemberCount() const;
    int currentGroupPendingCount() const;
    bool currentConversationPinned() const;
    bool currentConversationMuted() const;
    bool currentConversationIsOnline() const;
    bool isLoadingHistory() const { return m_loadingHistory; }
    bool isSyncing() const { return m_syncing; }
    QString myCloudId() const;
    QString myCloudAvatar() const;
    QString currentConversationStatus() const;
    bool currentConversationIsTyping() const;
    bool currentConversationHasPresence() const;
    Call::CallBridge* calls() const { return m_calls; }
    Media::VoiceRecorder* voiceRecorder() const { return m_voiceRecorder; }
    Platform::ShortcutMap* shortcuts() const { return m_shortcuts; }
    Platform::AppLock* appLock() const { return m_appLock; }
    Platform::StorageManager* storage() const { return m_storage; }
    Offline::MediaArchive* mediaArchive() const { return m_mediaArchive; }
    Offline::DataTransfer* dataTransfer() const { return m_dataTransfer; }
    GroupAdmin* groupAdmin() const { return m_groupAdmin; }
    LabelManager* labels() const { return m_labelManager; }
    Zalos::Core::Views::LabelRowsView* labelRows() const { return m_labelRows; }
    Zalos::Core::Views::ShortcutKeysView* screenshotShortcut() const { return m_screenshotShortcut; }
    Zalos::Core::Views::ShortcutKeysView* chatSearchShortcut() const { return m_chatSearchShortcut; }
    Zalos::Core::Views::BankAccountListView* bankAccountList() const { return m_bankAccountList; }
    bool bankAccountsLoading() const { return m_bankAccountsRequestsInFlight > 0; }
    Zalos::Core::Views::SocialViews* social() const { return m_social; }
    Q_INVOKABLE Zalos::Core::Views::ConversationMenuState* menuStateOf(const QString& convId);
    Q_INVOKABLE Zalos::Core::Views::ConversationBulkState* bulkStateOf(const QStringList& ids);
    Q_INVOKABLE QStringList selectableConversationIds(const QStringList& ids) const;
    Platform::UiState* ui() const { return m_ui; }
    Platform::ScreenshotService* screenshot() const { return m_screenshot; }
    BusinessTools* business() const { return m_business; }
    StickerStore* stickers() const { return m_stickerStore; }
    Models::EmojiCatalog* emojis() const { return m_emojiCatalog; }
    PinBoard* pins() const { return m_pinBoard; }
    Models::MessageSearchModel* messageSearch() const { return m_messageSearch; }
    Models::MessageSearchModel* peopleSearch() const { return m_peopleSearch; }
    Models::MessageSearchModel* hiddenSearch() const { return m_hiddenSearch; }
    Models::CloudItemsModel* cloudItems() const { return m_cloudItems; }
    HiddenChats* hiddenChats() const { return m_hiddenChats; }
    static bool isReparsedOnLoad(const QString& msgType);
    Offline::ZaloOfflineStore::ArchivedFn archivedUrl() const;
    static bool isGoneError(const QString& error);
    static bool pathWithinRoots(const QString& path, const QStringList& roots);
    static bool storeOnlyIngest(bool resident, bool cacheUsable, bool phoneImport);
    QString myUid() const { return m_myUid; }
    Models::RichComposer* composer() const { return m_composer; }
    Zalos::Core::Views::ChatController* chatController() const { return m_chatController; }
    bool showSyncPrompt() const { return m_showSyncPrompt; }
    Q_INVOKABLE void acceptSyncPrompt();
    Q_INVOKABLE void dismissSyncPrompt(bool permanently);
    bool shouldOfferMobileSync() const;
    void maybeOfferMobileSync();
    Q_INVOKABLE void selectAdjacentConversation(int delta);
    Q_INVOKABLE void openPinnedConversation(int n);
    void sendVoiceMessage(const QString& convId, const QString& filePath, int durationMs);
    Q_INVOKABLE void startVoiceCall();
    Q_INVOKABLE void startVideoCall();
    Q_INVOKABLE void startCallWithUser(const QString& userId, const QString& name, const QString& avatar, bool isVideo);
    Q_INVOKABLE void startGroupCall(bool isVideo = false);
    Q_INVOKABLE void startGroupCallWith(const QString& groupId, const QStringList& memberIds);
    bool isConnected() const { return m_isConnected; }

    bool isIncomingCallActive() const { return m_incomingCallActive; }
    QString incomingCallerName() const { return m_incomingCallerName; }

    Models::ConversationModel* conversationModel() const { return m_conversationModel; }
    Models::MessageModel* messageModel() const { return m_messageModel; }
    Models::ContactModel* contactModel() const { return m_contactModel; }

    QString appLanguage() const { return m_appLanguage; }
    Q_INVOKABLE void setAppLanguage(const QString& lang);

    Q_INVOKABLE void openConversationWithContact(const QString& id, const QString& name, const QString& avatarUrl);
    Q_INVOKABLE void openContactAtRow(int row);
    Q_INVOKABLE void openConversationAtRow(int row);
    Offline::ZaloOfflineStore* offlineStore() const { return m_offlineStore; }
    static constexpr int kCacheParseVersion = 9;
    ZaloApiClient* apiClient() const { return m_apiClient; }



    QString profileUserId() const;
    bool profileIsSelf() const;
    bool profileIsOnline() const;
    QString profileDisplayName() const;
    QString profileZaloName() const;
    QString profileAvatar() const;
    QString profileFullAvatar() const { return m_activeProfileFullAvatar; }
    bool profileFeedBlocked() const { return m_feedBlockedIds.contains(m_activeProfile.userId); }
    QVariantList stickerSuggestions() const { return m_stickerSuggestions; }
    Q_INVOKABLE void setProfileFeedBlocked(bool blocked);
    Q_INVOKABLE void updateStickerSuggestions(const QString& draft);
    static QString stickerSuggestionKeyword(const QString& draft);
    static QString composerPhoneCandidate(const QString& draft);
    QString phoneCardUid() const { return m_phoneCard.value("uid").toString(); }
    QString phoneCardName() const { return m_phoneCard.value("name").toString(); }
    QString phoneCardAvatar() const { return m_phoneCard.value("avatar").toString(); }
    Q_INVOKABLE void updatePhoneCardSuggestion(const QString& draft);
    Q_INVOKABLE bool sendPhoneCardSuggestion();
    Q_INVOKABLE void dismissPhoneCardSuggestion();
    QString profileCover() const;
    int profileGender() const;
    QString profileDob() const;
    QString profileBio() const;
    QString profilePhone() const;
    bool profileIsFriend() const;
    int profileFriendRequestState() const { return m_activeProfile.friendRequestState; }
    static int friendRequestStateOf(const QJsonObject& status);
    bool profileIsOfficial() const;
    static bool isOfficialAccountForTesting(const QJsonObject& user);
    bool isOfficialIdForTesting(const QString& id) const { return m_officialIds.contains(id); }
    bool profileIsBlocked() const;
    bool profileIsInactive() const;
    bool currentConversationBlocked() const;
    static QString undoTargetOf(const QJsonObject& msg);
    static QString backgroundOf(const QJsonObject& profile);
    void noteAccountFlagsForTesting(const QString& uid, const QJsonObject& profile) { noteAccountFlags(uid, profile); }
    int residentThreadCountForTesting() const { return int(m_residentThreads.size()); }
    int reactionCacheCountForTesting() const { return int(m_reactions.size()); }
    int reactionClearMarkCountForTesting() const { return int(m_reactionClearedTs.size()); }
    int groupMembersCacheCountForTesting() const { return int(m_groupMembersCache.count()); }
    bool groupMembersCachedForTesting(const QString& groupId) const { return m_groupMembersCache.contains(groupId); }
    int rawMessageCountForTesting() const { return int(m_rawMessages.size()); }
    Q_INVOKABLE void trimMemoryForBackground();
    Q_INVOKABLE void requestMemoryTrim();
    void setWindowVisible(bool visible);
    void setWindowViewing(bool viewing);
    bool windowViewingForTesting() const { return m_windowViewing; }
    bool profileLoading() const;




    Q_INVOKABLE void openForwardModal(const QString& msgId, const QString& previewText = QString());
    Q_INVOKABLE void openShareModal(const QString& msgId, const QString& previewText = QString());
    Q_INVOKABLE void shareMessage(const QString& targetThreadId, const QString& msgId);
    Q_INVOKABLE void openShareCard(const QString& userId, const QString& name);
    Q_INVOKABLE void openSendCardPicker();
    Q_INVOKABLE QVariantList friendsForCard(const QString& query = QString(), const QString& excludeGroupId = QString()) const;
    Q_INVOKABLE QVariantList conversationsForForward(const QString& query = QString()) const;
    Q_INVOKABLE void forwardMessage(const QString& targetThreadId, const QString& msgId);

    Q_INVOKABLE void createPoll(const QString& groupId, const QString& question, const QStringList& options,
                                const QVariantMap& settings);
    Q_INVOKABLE QString pollDraftError(const QString& question, const QStringList& options) const;
    Q_INVOKABLE void submitPollChoices(qint64 pollId, const QVariantList& selectedIds, const QStringList& newOptions,
                                       const QVariantList& newVoted);
    Q_INVOKABLE void submitPollDraft(qint64 pollId, Zalos::Core::Models::PollVoteDraft* draft);
    Q_INVOKABLE void openPollDialog(qint64 pollId, const QString& groupId, bool voters = false);
    Q_INVOKABLE void closePollDialog();
    Q_INVOKABLE QVariantMap pollView(qint64 pollId) const;
    Q_INVOKABLE Zalos::Core::Models::PollView* pollObject(qint64 pollId);
    qint64 pollDialogId() const { return m_pollDialogId; }
    bool pollDialogVoters() const { return m_pollDialogVoters; }
    using PersonLookup = std::function<QPair<QString, QString>(const QString& uid)>;
    static QVariantMap buildPollView(const QJsonObject& detail, const QString& myUid, bool canManage, qint64 nowMs,
                                     const PersonLookup& person);
    static QString pollDraftCode(const QString& question, const QStringList& options);
    static QString pollTemplateText(const QString& raw);
    Q_INVOKABLE void sharePoll(qint64 pollId);
    Q_INVOKABLE void lockPoll(qint64 pollId);

    Q_INVOKABLE void changeGroupName(const QString& groupId, const QString& newName);
    Q_INVOKABLE QString groupDescription(const QString& groupId) const { return m_groupDescs.value(groupId); }
    Q_INVOKABLE void changeGroupDescription(const QString& groupId, const QString& desc);
    Q_INVOKABLE void addMemberToGroup(const QString& groupId, const QString& memberId);
    Q_INVOKABLE void addMembersToGroup(const QString& groupId, const QStringList& memberIds);
    Q_INVOKABLE void removeMemberFromGroup(const QString& groupId, const QString& memberId);
    Q_INVOKABLE void leaveGroup(const QString& groupId, bool silent = false);
    Q_INVOKABLE void leaveGroupWithOwner(const QString& groupId, const QString& newOwnerId, bool silent = false);

    Q_INVOKABLE bool tryPasteClipboardImage();
    Q_INVOKABLE bool pasteClipboardToDraft();
    Q_INVOKABLE QVariantList takePendingDraftAttachments();
    Q_INVOKABLE QVariantMap fileInfoForUrl(const QString& fileUrlOrPath);
    Q_INVOKABLE QVariantList fileInfosForUrls(const QVariantList& fileUrls);

    bool hasPinnedMessage() const;
    QString currentPinnedMessageText() const;
    Q_INVOKABLE void pinMessage(const QString& msgId);
    Q_INVOKABLE void unpinMessage();

    Q_INVOKABLE void changeFriendAlias(const QString& friendId, const QString& newAlias);
    Q_INVOKABLE void sendContactCard(const QString& targetThreadId, const QString& contactId, const QString& contactName, const QString& phone = QString());

    int mobileSyncState() const { return m_mobileSyncState; }
    QString mobileSyncStatus() const { return m_mobileSyncStatus; }
    int mobileSyncProgress() const { return m_mobileSyncProgress; }
    Q_INVOKABLE void requestMobileSync();
    Q_INVOKABLE void cancelMobileSync();

    QString currentNavigationTab() const { return m_currentNavigationTab; }
    Q_INVOKABLE void setCurrentNavigationTab(const QString& tab);

    bool notifyNewMessage() const { return m_notifyNewMessage; }
    bool notifyReactions() const { return m_notifyReactions; }
    Q_INVOKABLE void setNotifyReactions(bool on);
    bool notifyFriendRequests() const { return m_notifyFriendRequests; }
    Q_INVOKABLE void setNotifyFriendRequests(bool on);
    Q_INVOKABLE void openFriendRequests();
    int unreadFriendRequestCount() const { return m_unreadFriendRequestCount; }
    Q_INVOKABLE void markFriendRequestsSeen();
    int currentUnreadReactionCount() const { return int(m_currentUnreadReactionIds.size()); }
    Q_INVOKABLE bool hasUnreadReaction(const QString& msgId) const { return m_currentUnreadReactionIds.contains(msgId); }
    QString currentUnreadReactionIcon() const { return m_currentUnreadReactionIcon; }
    Q_INVOKABLE QString nextUnreadReactionMsgId() const;
    Q_INVOKABLE void markReactionsSeen(const QString& msgId);
    Q_INVOKABLE void markReactionsSeenLater(const QString& msgId);
    void setNotifyNewMessage(bool val);

    bool notifySound() const { return m_notifySound; }
    bool antiPeeking() const { return m_antiPeeking; }
    Q_INVOKABLE void setAntiPeeking(bool val);
    bool hideStrangers() const { return m_hideStrangers; }
    Q_INVOKABLE void setHideStrangers(bool val);
    bool rememberScrollPosition() const { return m_rememberScrollPosition; }
    Q_INVOKABLE void setRememberScrollPosition(bool val);
    static constexpr int kMaxScrollAnchors = 30;
    bool splitPriorityInbox() const { return m_serverSettings.value(QStringLiteral("archivedChatStatus"), 1) != 0; }
    void setSplitPriorityInbox(bool enabled);
    QVariantMap replyTarget() const { return m_replyTarget; }
    QVariantList scheduledMessages() const;
    bool historyExhausted() const { return m_historyExhausted.contains(m_currentConvId); }
    void setNotifySound(bool val);
    bool notifyWhileOpen() const { return m_notifyWhileOpen; }
    void setNotifyWhileOpen(bool val);
    Zalos::Core::Views::NotificationCenterModel* notificationCenter() const { return m_notificationCenter; }

    QString ownMessageSide() const { return m_ownMessageSide; }
    void setOwnMessageSide(const QString& side);
    QString chatBackgroundMode() const { return m_chatBackgroundMode; }
    void setChatBackgroundMode(const QString& mode);
    qreal chatBackgroundOpacity() const { return m_chatBackgroundOpacity; }
    void setChatBackgroundOpacity(qreal opacity);

    QString chatBackgroundImage() const { return m_chatBackgroundImage; }
    Q_INVOKABLE void setChatBackgroundImage(const QString& urlOrPath);
    Q_INVOKABLE void clearChatBackgroundImage();
    bool showLabelFolders() const { return m_showLabelFolders; }
    QString labelFolderStyle() const { return m_labelFolderStyle; }
    void setLabelFolderStyle(const QString& style);
    QString labelFolderBadge() const { return m_labelFolderBadge; }
    void setLabelFolderBadge(const QString& badge);
    QString conversationLabelStyle() const { return m_conversationLabelStyle; }
    void setConversationLabelStyle(const QString& style);
    bool labelFolderShowCount() const { return m_labelFolderShowCount; }
    void setLabelFolderShowCount(bool val);
    QString currentDeviceSummary() const;
    bool composerCompact() const { return m_composerCompact; }
    Q_INVOKABLE void setComposerCompact(bool val);
    QString sendKey() const { return m_sendKey; }
    void setSendKey(const QString& key);
    QString composerSendHint() const;
    QString mapProvider() const { return m_mapProvider; }
    Q_INVOKABLE void setMapProvider(const QString& provider);
    void setShowLabelFolders(bool val);
    bool showBusinessButton() const { return m_showBusinessButton; }
    void setShowBusinessButton(bool val);
    bool showKikiButton() const { return m_showKikiButton; }
    void setShowKikiButton(bool val);
    bool hardwareAcceleration() const { return m_hardwareAcceleration; }
    void setHardwareAcceleration(bool val);
    bool hardwareAccelerationRestartRequired() const {
        return m_hardwareAcceleration != m_startupHardwareAcceleration || m_renderBackendChoice != m_startupRenderBackendChoice;
    }
    bool hardwareAccelerationFailed() const { return m_hardwareAccelerationFailed; }
    QString renderBackendChoice() const { return m_renderBackendChoice; }
    void setRenderBackendChoice(const QString& choice);
    int vulkanSupport() const { return m_vulkanSupport; }
    int vulkanIssue() const { return m_vulkanIssue; }
    Q_INVOKABLE void probeVulkanSupport();
    static void disableVulkanProbeForTesting();
    void finishVulkanProbeForTesting(int issue) { finishVulkanProbe(issue); }
    void showRendererFallbackNotice(const QString& kind);
    Q_INVOKABLE void restartApp();
    QString defaultReaction() const { return m_defaultReaction; }
    QString defaultReactionEmoji() const;
    bool defaultReactionIsCustom() const;
    void setDefaultReaction(const QString& key);
    Q_INVOKABLE QVariantList defaultReactionOptions() const;
    QVariantList defaultReactionPickerRows() const;
    int interfaceScale() const { return m_interfaceScale; }
    void setInterfaceScale(int pct);
    bool interfaceScaleRestartRequired() const { return false; }
    static int normalizeInterfaceScale(int pct);
    Q_INVOKABLE int stepInterfaceScale(int delta);
    Q_INVOKABLE int resetInterfaceScale();
    bool customWindowFrame() const { return m_customWindowFrame; }
    void setCustomWindowFrame(bool on);
    bool customWindowFrameActive() const { return m_startupCustomWindowFrame; }
    bool windowFrameRestartRequired() const { return m_customWindowFrame != m_startupCustomWindowFrame; }

    QString appVersion() const;
    QString qtRuntimeVersion() const;
    QString rendererBackend() const;
    bool softwareRenderer() const;
    bool multimediaAvailable() const;
    QString platformName() const;

    UpdateController* updates() const { return m_updates; }
    bool startHiddenInTray() const { return m_startHiddenInTray; }
    void setStartHiddenInTray(bool val);
    bool closeToTray() const { return m_closeToTray; }
    void setCloseToTray(bool val);
    bool trayMonochrome() const { return m_trayMonochrome; }
    void setTrayMonochrome(bool val);
    bool startWithSystem() const;
    void setStartWithSystem(bool val);
    bool trayAvailable() const;
    bool launchHidden() const { return m_launchHidden; }
    void setLaunchHidden(bool hidden) { m_launchHidden = hidden; }
    static QString autostartFilePath();

    bool blockTyping() const { return m_blockTyping; }
    void setBlockTyping(bool val);

    bool blockDelivered() const { return m_blockDelivered; }
    void setBlockDelivered(bool val);

    bool blockSeen() const { return m_blockSeen; }
    void setBlockSeen(bool val);

    QString selectedRingtone() const { return m_selectedRingtone; }
    void setSelectedRingtone(const QString& val);

    QString selectedRingback() const { return m_selectedRingback; }
    void setSelectedRingback(const QString& val);

    QString selectedNotiSound() const { return m_selectedNotiSound; }
    void setSelectedNotiSound(const QString& val);

    Q_INVOKABLE QString customSoundLabel(const QString& key) const;
    Q_INVOKABLE QString soundKeyFromFileUrl(const QString& fileUrl) const;

    bool isPreviewPlaying() const { return m_isPreviewPlaying; }
    QString currentPreviewSound() const { return m_currentPreviewSound; }
    QString currentPreviewType() const { return m_currentPreviewType; }

    Q_INVOKABLE void playSoundPreview(const QString& soundType, const QString& soundKey);
    Q_INVOKABLE void stopSoundPreview();

    Q_INVOKABLE void syncFromBrowserSession();
    Q_INVOKABLE void cancelQrScan();
    Q_INVOKABLE void refreshQrCode();
    Q_INVOKABLE void clearLoginError();
    Q_INVOKABLE void logout(bool clearMedia = false);
    Q_INVOKABLE void forgetPasscodeAndLogout();

    int applyCorrectedSenders(const QHash<QString, QString>& senders);
    QJsonArray withoutServerCopies(const QJsonArray& messages, bool isGroup, int* dropped);
    void applyAliasesForTesting(const QHash<QString, QString>& aliases) { applyAliases(aliases); }
    void applyGroupInfoForTesting(const QJsonObject& gridInfoMap) { applyGroupInfo(gridInfoMap); }
    void setProfileRelatedGroupsForTesting(const QVariantList& groups) { m_profileRelatedGroups = groups; emit currentProfileChanged(); }
    bool isCacheMergePendingForTesting(const QString& convId) const { return m_cacheMergeWaiters.contains(convId); }
    Models::MessageItem toMessageItemForTesting(const QJsonObject& msg, bool isGroup) const {
        QString thread, preview;
        return toMessageItem(msg, isGroup, &thread, &preview);
    }
    QHash<QString, QJsonArray> deliveredCandidatesForTesting(const QJsonArray& msgs, bool isGroup) const {
        return deliveredCandidates(msgs, isGroup);
    }
    void setMyUidForTesting(const QString& uid) { m_myUid = uid; }
    void stageConversationDeletesForTesting(const QStringList& ids) { stageConversationDeletes(ids); }
    void setMobileSyncStateForTesting(int state, const QString& status, int progress) { setMobileSyncState(state, status, progress); }
    void setHiddenThreadsForTesting(const QSet<QString>& ids);
    void setHiddenPinHashForTesting(const QString& hash);
    void handleGroupControlForTesting(const QString& act, const QJsonObject& data) { handleGroupControl(act, data); }
    void reloadReadOnlyForTesting() { loadReadOnlyThreads(); }
    void setFriendsForTesting(const QSet<QString>& ids) { m_friendIds = ids; m_friendsKnown = true; syncFriendContext(); }
    QString friendlyErrorForTesting(const QString& error, int code) const { return friendlyError(error, code); }
    void purgeExpiredForTesting() { purgeExpiredMessages(); }
    void setUserForTesting(const QString& uid, const QString& name, const QString& avatar) {
        m_users[uid] = {name, avatar, 0};
        m_messageModel->refreshSenders();
    }
    void setGroupForTesting(const QString& gid, const QString& name, const QString& avatar) {
        m_groups[gid] = {name, avatar, 0};
        m_groupIds.insert(gid);
    }
    bool isUserLookupPendingForTesting(const QString& uid) const { return m_pendingUserLookups.contains(uid); }
    void handleSyncControlForTesting(const QString& actType, const QString& act, const QJsonValue& data, bool replayed = false) {
        handleSyncControl(actType, act, data, replayed);
    }
    quint64 muteSyncEpochForTesting() const { return m_muteSyncEpoch; }
    bool isThreadMutedForTesting(const QString& threadId) { return isThreadMuted(threadId); }
    void handleReactionsForTesting(const QJsonArray& reactions, bool isGroup, bool live = false) {
        handleReactions(reactions, isGroup, live);
    }
    Platform::DesktopNotifications* notificationsForTesting() const { return m_notifications; }
    void reloadDraftsForTesting() { loadDrafts(); }
    void resolveUnknownUsersForTesting() { resolveUnknownUsers(); }
    Sync::MobileHistorySync* historySyncForTesting() const { return m_historySync; }
    bool openOfflineCacheForTesting(const QString& uid) {
        m_cachedUid = uid;
        return loadOfflineCache();
    }
    qulonglong readPointForTesting(const QString& convId) { return readPointOf(convId); }
    bool historyRequestedForTesting(const QString& convId) const { return m_historyLoaded.contains(convId); }
    void ingestPreloadForTesting(const QJsonObject& response) { ingestPreloadedThreads(response); }
    void setLoggedInForTesting(bool loggedIn) {
        m_isLoggedIn = loggedIn;
        m_restoringSession = false;
        emit restoringSessionChanged();
        emit loginStateChanged();
    }
    void setOnlineIdsForTesting(const QSet<QString>& ids) {
        m_onlineIds = ids;
        m_conversationModel->setOnlineIds(ids);
        m_contactModel->setOnlineIds(ids);
        emit conversationStatusChanged();
    }
    void applyServerSettingsForTesting(const QJsonValue& data) { applyServerSettings(data); }

    Q_INVOKABLE QVariantList groupMembers(const QString& groupId);
    Q_INVOKABLE QString myGroupRole(const QString& groupId) const;
    Q_INVOKABLE void setGroupDeputy(const QString& groupId, const QString& memberId, bool add);
    Q_INVOKABLE void transferGroupOwner(const QString& groupId, const QString& memberId);
    Q_INVOKABLE void disperseGroup(const QString& groupId);
    Q_INVOKABLE void refreshPoll(qint64 pollId, bool force = false);
    Q_INVOKABLE void sendMessageWithMentions(const QString& text, const QVariantList& mentions);
    Q_INVOKABLE bool sendComposedMessage(const QString& text, const QVariantList& mentions, const QVariantList& styles);
    Q_INVOKABLE bool textFitsOneMessage(const QString& text, const QVariantList& styles) const;
    QVariantList quickMessages() const { return m_quickMessages; }
    Q_INVOKABLE void loadQuickMessages();
    Q_INVOKABLE void createQuickMessage(const QString& keyword, const QString& title);
    Q_INVOKABLE void updateQuickMessage(qint64 id, const QString& keyword, const QString& title);
    Q_INVOKABLE void deleteQuickMessage(qint64 id);

    bool showOnlineStatus() const { return m_serverSettings.value("show_online_status", 1) != 0; }
    bool displaySeenStatus() const { return m_serverSettings.value("display_seen_status", 1) != 0; }
    bool displayOnRecommendFriend() const { return m_serverSettings.value("display_on_recommend_friend", 1) != 0; }
    bool addFriendViaPhone() const { return m_serverSettings.value("add_friend_via_phone", 1) != 0; }
    bool addFriendViaQr() const { return m_serverSettings.value("add_friend_via_qr", 1) != 0; }
    bool addFriendViaGroup() const { return m_serverSettings.value("add_friend_via_group", 1) != 0; }
    bool receiveStrangerMessage() const { return m_serverSettings.value("receive_message", 1) == 1; }
    bool acceptStrangerCall() const {
        const int v = m_serverSettings.value("accept_stranger_call", 3);
        return v != 0 && v != 2;
    }
    int viewBirthday() const { return m_serverSettings.value("view_birthday", 1); }
    bool kikiAvailable() const;
    QString kikiUrl() const;
    QString kikiState() const { return m_kikiState; }
    Q_INVOKABLE void openKiki();
    Q_INVOKABLE void loadServerSettings();
    Q_INVOKABLE void setServerSetting(const QString& type, int value);

    QVariantList reminders() const { return m_reminders; }
    Q_INVOKABLE void loadReminders();
    Q_INVOKABLE void createReminder(const QString& title, qint64 startTimeMs, const QString& emoji, int repeat);
    Q_INVOKABLE void remindMessage(const QString& msgId, const QString& preset);
    Q_INVOKABLE bool reminderPresetAvailable(const QString& preset) const;
    Q_INVOKABLE void removeReminder(const QString& reminderId);
    Q_INVOKABLE void editReminder(const QString& reminderId, const QString& title, qint64 startTimeMs, const QString& emoji, int repeat);
    Q_INVOKABLE void openReminderDetail(const QString& reminderId);
    Q_INVOKABLE void closeReminderDetail();
    Q_INVOKABLE void respondReminder(int response);
    Q_INVOKABLE void editNote(const QString& topicId, const QString& title);
    Zalos::Core::Views::ReminderDetailView* reminderDetail() const { return m_reminderDetailView; }
    static QVariantMap reminderFromJson(const QJsonObject& reminder);
    Q_INVOKABLE void createNote(const QString& title);
    Media::VoicePlayback* voicePlayback() const { return m_voicePlayback; }

    Q_INVOKABLE void openWelcomeScreen();
    Q_INVOKABLE void selectConversation(const QString& id, const QString& name, const QString& avatar);
    Q_INVOKABLE void setDraft(const QString& convId, const QString& text);
    Q_INVOKABLE QString draftFor(const QString& convId) const;
    Q_INVOKABLE void sendMessage(const QString& text);
    Q_INVOKABLE void resendFailedText(const QString& localId, const QString& text);
    Q_INVOKABLE void sendAttachment(const QString& type, const QString& name, const QString& url);
    bool testE2EEDecryption();

    Q_INVOKABLE void openSettings(const QString& initialTab = "appearance");
    Q_INVOKABLE void openUserProfile();
    Q_INVOKABLE void viewProfile(const QString& userId);
    Q_INVOKABLE QString userCover(const QString& userId) const { return m_userCovers.value(userId); }
    Q_INVOKABLE void requestUserCover(const QString& userId);
    Q_INVOKABLE void closeUserProfile();
    Q_INVOKABLE void updateMyProfile(const QString& name, int gender, const QString& dob, const QString& bio);
    Q_INVOKABLE void loadMyQr();
    Q_INVOKABLE bool saveMyQrPng();
    Q_INVOKABLE bool shareMyQr();
    QImage myQrImage();
    Q_PROPERTY(Zalos::Core::Views::QrCodeView* myQr READ myQr CONSTANT FINAL)
    Zalos::Core::Views::QrCodeView* myQr();
    Q_INVOKABLE void blockUser(const QString& userId);
    Q_INVOKABLE void unblockUser(const QString& userId);
    Q_INVOKABLE void removeFriend(const QString& userId);

    Q_INVOKABLE void sendProductToCurrentChat(const QString& name, const QString& price, const QString& description, const QString& imageUrl);
    Q_INVOKABLE void findUserByPhone(const QString& phone);
    Q_INVOKABLE void findUserByUsername(const QString& username);
    Q_INVOKABLE QVariantList searchLocalPeople(const QString& query) const;
    bool sidebarLookupBusy() const { return m_sidebarLookupBusy; }
    QString sidebarLookupError() const { return m_sidebarLookupError; }
    Zalos::Core::Views::SocialUserView* sidebarLookupUser() const { return m_sidebarLookupUser; }
    bool sidebarLookupHasResult() const { return m_sidebarLookupHasResult; }
    Q_INVOKABLE void lookupSidebarUser(const QString& query);
    Q_INVOKABLE void clearSidebarLookup();
    Q_INVOKABLE void sendFriendRequest(const QString& uid, const QString& message);
    Q_INVOKABLE void createGroup(const QString& name, const QStringList& members);
    Q_INVOKABLE void openMyCloud();
    Q_INVOKABLE void openMessagesTab();
    QString lastChatId() const { return m_lastChatId; }
    Q_INVOKABLE QVariantList cloudSharedItems(const QString& kind = QStringLiteral("all")) const;
    QVariantList cloudSharedItemsUnkeyed(const QString& kind) const;
    Q_INVOKABLE void loadOlderMessages();
    Q_INVOKABLE void refreshContacts();

    Q_INVOKABLE void sendFile(const QString& fileUrlOrPath, const QString& caption = QString());
    Q_INVOKABLE void sendPhotoAlbum(const QStringList& fileUrls);
    void sendFileWithAlbum(const QString& fileUrlOrPath, const QString& caption, const QJsonObject& album);
    void sendFileToWithAlbum(const QString& convId, bool isGroup, const QString& fileUrlOrPath, const QString& caption, const QJsonObject& album);
    Q_INVOKABLE void sendFileToConversation(const QString& convId, const QString& fileUrlOrPath);
    Q_INVOKABLE bool copyMyQrImage();
    Q_INVOKABLE bool canModerateCurrent() const;
    Q_INVOKABLE void deleteMessageForEveryone(const QString& msgId);
    Q_INVOKABLE void deleteMessagesForMe(const QStringList& msgIds);
    Q_INVOKABLE void deleteCloudItems(const QStringList& msgIds);
    Q_INVOKABLE QString copyMessages(const QStringList& msgIds);
    Q_INVOKABLE void openForwardModalMulti(const QStringList& msgIds);
    Q_INVOKABLE void forwardMessagesTo(const QString& targetThreadId);
    void forwardMessageIdsTo(const QString& targetThreadId, const QStringList& ids);
    Q_INVOKABLE void sendForwardToMany(const QStringList& targets);
    Q_INVOKABLE void loadGifs(const QString& keyword);
    Q_INVOKABLE QString gifKeyword() const { return m_gifKeyword; }
    Q_INVOKABLE void loadGifCategories();
    QVariantList gifCategories() const { return m_gifCategories; }
    static QVariantList gifCategoriesFromJson(const QJsonObject& data);
    Q_INVOKABLE void sendGifFromUrl(const QString& url);
    Q_INVOKABLE void setComposerUrgency(int urgency);
    int composerUrgency() const { return m_composerUrgency; }
    QVariantList gifResults() const { return m_gifResults; }
    bool gifLoading() const { return m_gifLoading; }
    Q_INVOKABLE void sendStickerItem(qint64 stickerId, qint64 cateId, int type);
    Q_INVOKABLE QString stickerThumb(const QString& stickerId) const;
    Q_INVOKABLE void prefetchStickers(const QVariantList& stickers);
    int stickerRevision() const;
    Q_INVOKABLE void reactToMessage(const QString& msgId, const QString& reactionKey);
    Q_INVOKABLE void changeMyAvatar(const QString& fileUrlOrPath);
    Q_INVOKABLE void changeGroupAvatar(const QString& groupId, const QString& fileUrlOrPath);
    Q_INVOKABLE QVariantList reactionList() const;
    Q_INVOKABLE Zalos::Core::Views::PinDetailView* pinDetailView(const QString& topicId);
    Q_INVOKABLE int pinPreviewCount(const QString& topicId) const;
    Q_INVOKABLE QString pinPreviewUrl(const QString& topicId) const;
    Q_INVOKABLE Zalos::Core::Views::ReactionDetailView* reactionDetailView(const QString& msgId);
    Q_INVOKABLE QString primaryShortcutKey(const QString& command) const;
    Q_INVOKABLE void markMediaBrokenLater(const QString& url);
    Q_INVOKABLE void loadSystemSoundsAsync();
    QVariantList cachedSystemSounds() const { return m_cachedSystemSounds; }
    Q_INVOKABLE bool canRecall(const QString& msgId) const;
    Q_INVOKABLE static bool isServerMessageId(const QString& msgId);
    Q_INVOKABLE void recallMessage(const QString& msgId);
    Q_INVOKABLE void deleteMessageForMe(const QString& msgId);
    Q_INVOKABLE void copyText(const QString& text);
    Q_INVOKABLE void requestConversationHits(const QString& query);
    Q_INVOKABLE int msgIndexIn(const QVariantList& rows, const QString& msgId) const;
    Q_INVOKABLE QVariantMap cloudSharedSummary() const;
    Q_INVOKABLE void requestReveal(const QString& msgId);
    Q_INVOKABLE QString quoteFallbackId(const QString& replyId, const QString& quoteId) const;
    enum class RevealResult { Shown, Missing, TooFar };
    static constexpr int kMaxRevealGap = 1500;
    void revealMessageAsync(const QString& msgId, std::function<void(RevealResult)> done);
    void deleteLocalHistoryAsync(const QString& convId, const QString& lastMsgId, bool wholeConversation,
                                 std::function<void(bool)> done);
    void incomingUnreadAsync(const QStringList& convIds, std::function<void(QHash<QString, int>)> done);
    void applyUnreadCount(const QString& convId, int unread);
    QString revealTooFarText() const;
    Q_INVOKABLE void openMessageFromSearch(const QString& convId, const QString& msgId);
    Q_INVOKABLE void openSearchResult(const QString& id, const QString& name, const QString& avatar, bool isGroup);
    Q_INVOKABLE bool openFirstPeopleHit();
    Q_INVOKABLE void markMediaBroken(const QString& url);
    Q_INVOKABLE bool isMediaBroken(const QString& url) const { return !url.isEmpty() && m_brokenMedia.contains(url); }
    Q_INVOKABLE bool isMediaTooLarge(const QString& url) const;
    Q_INVOKABLE void noteMediaFailure(const QString& url);
    Q_INVOKABLE bool isImageFailureTransient(const QString& url) const;
    Q_INVOKABLE void retryMedia(const QString& url);
    int brokenMediaRevision() const { return m_brokenMediaRevision; }
    Q_INVOKABLE QVariantMap reactionDetails(const QString& msgId) const;
    Q_INVOKABLE void removeMyReaction(const QString& msgId);
    Q_INVOKABLE QString displayNameOf(const QString& uid) const;
    Q_INVOKABLE QString seenNamesText(const QStringList& uids) const;
    Q_INVOKABLE QString avatarOf(const QString& uid) const;
    Q_INVOKABLE void showNotice(const QString& text) { emit notice(text); }
    Q_INVOKABLE void openLink(const QString& url, const QString& title = QString(), const QString& thumb = QString());
    Q_INVOKABLE QString mapUrlFor(const QString& provider, double lat, double lng, const QString& label = QString()) const;
    Q_INVOKABLE void openLocationInMap(const QString& provider, double lat, double lng,
                                       const QString& label = QString(), const QString& fallbackHref = QString());
    bool openDeepLink(const QString& url);
    Q_INVOKABLE bool openExternalUrl(const QString& url);
    Q_INVOKABLE QString linkifyText(const QString& text) const;
    static QUrl externalUrl(const QString& url);
    static QString forwardableLocalPath(const QString& mediaUrl);
    static QString linkHrefOf(const QJsonObject& obj, const QJsonObject& params);
    Q_INVOKABLE QVariantMap qrModules(const QString& text) const;
    static bool isAppOnlyLink(const QString& url);
    Q_INVOKABLE QVariantList groupsForInvite(const QString& userId) const;
    Q_INVOKABLE QVariantList groupComposite(const QString& groupId, int revision = 0) const {
        Q_UNUSED(revision);
        return m_conversationModel->memberAvatars(groupId);
    }
    Q_INVOKABLE void saveMediaTo(const QString& url, const QString& destinationFileUrl);
    Q_INVOKABLE void savePhotoTo(const QString& url, const QString& destinationFileUrl);
    Q_INVOKABLE void saveAlbum(const QString& msgId);
    Q_INVOKABLE void saveMediaBatch(const QVariantList& items);
    Q_INVOKABLE void copyImage(const QString& url);
    Q_INVOKABLE void openFileMessage(const QString& url, const QString& fileName);
    Q_INVOKABLE void downloadFileMessage(const QString& url, const QString& fileName);
    Q_INVOKABLE void cancelFileDownload(const QString& url);
    Q_INVOKABLE Zalos::Core::Views::FileStateView* fileStateView(const QString& url);
    Q_INVOKABLE void revealFile(const QString& path);
    Q_INVOKABLE void setDownloadDirectory(const QString& urlOrPath);
    QString downloadDirectory() const;
    Q_INVOKABLE void setScrollAnchor(const QString& convId, const QString& msgId);
    Q_INVOKABLE QString scrollAnchor(const QString& convId) const;
    QVariantMap nextVoiceAfter(const QString& msgId) const;
    Q_INVOKABLE void prepareVideoPlayback(const QString& url);
    Q_INVOKABLE static bool isVideoFileName(const QString& nameOrUrl);
    Q_INVOKABLE QString suggestedMediaFileName(const QString& url) const;
    QString suggestedPhotoFileName(const QString& url) const;
    Q_INVOKABLE QString suggestedMediaSaveUrl(const QString& url) const;
    Q_INVOKABLE QString suggestedPhotoSaveUrl(const QString& url) const;
    Q_INVOKABLE QString downloadFileUrl(const QString& fileName) const;
    Q_INVOKABLE QString timestampedDownloadFileUrl(const QString& fileName) const;
    Q_INVOKABLE QString editedMediaSaveUrl(const QString& url) const;
    Q_INVOKABLE QString annotatedImageTempPath() const;
    Q_INVOKABLE QString doodleTempPath() const;
    Q_INVOKABLE QString blankDrawingUrl(const QString& colorHex = QStringLiteral("#FFFFFF")) const;
    Q_INVOKABLE void cropDrawingBackground(const QString& sourceUrl, qreal x, qreal y, qreal w, qreal h);
    Q_INVOKABLE void notifyTyping();
    Q_INVOKABLE void acceptFriendRequest(const QString& uid);
    Q_INVOKABLE void rejectFriendRequest(const QString& uid);
    Q_INVOKABLE void refreshFriendRequests();
    Q_INVOKABLE void refreshSentFriendRequests();
    Q_INVOKABLE void cancelSentFriendRequest(const QString& uid);
    Q_INVOKABLE void forwardMessageToMany(const QStringList& targetThreadIds, const QString& msgId);
    bool forwardTextToMany(const QStringList& targets, const QString& msgId);
    void forwardMessageSequentially(const QStringList& targets, const QString& msgId);
    Q_INVOKABLE void loadMyAvatarHistory();
    Q_INVOKABLE void reuseMyAvatar(const QString& photoId);
    Q_INVOKABLE void deleteMyAvatar(const QString& photoId);

    Q_INVOKABLE void pinConversation(const QString& id);
    Q_INVOKABLE void muteConversation(const QString& id);
    Q_INVOKABLE void muteConversationFor(const QString& id, int seconds);
    Q_INVOKABLE void toggleUnreadMark(const QString& id);
    Q_INVOKABLE void markConversationRead(const QString& convId);
    Q_INVOKABLE QVariantList labelMemberCandidates() const;
    Q_INVOKABLE QVariantList conversationStorageRows() const;
    Q_INVOKABLE void clearConversationMedia(const QStringList& ids);
    Q_INVOKABLE void markLabelConversationsRead(int labelId);
    Q_INVOKABLE int markAllConversationsRead();
    Q_INVOKABLE void consumeMention(const QString& msgId);
    QStringList currentMentionIds() const { return m_currentMentionIds; }
    Q_INVOKABLE bool isMarkedUnread(const QString& id) const { return m_markedUnread.contains(id); }
    Q_INVOKABLE void deleteConversation(const QString& id);
    Q_INVOKABLE void deleteConversationWithUndo(const QString& id);
    Q_INVOKABLE void pinConversations(const QStringList& ids, bool pin);
    Q_INVOKABLE void markConversationsRead(const QStringList& ids);
    Q_INVOKABLE void markConversationsUnread(const QStringList& ids);
    Q_INVOKABLE void muteConversationsFor(const QStringList& ids, int seconds);
    Q_INVOKABLE void archiveConversations(const QStringList& ids, bool archive);
    Q_INVOKABLE void labelConversations(const QStringList& ids, int labelId);
    Q_INVOKABLE void deleteConversationsWithUndo(const QStringList& ids);
    Q_INVOKABLE void undoDeleteConversation();
    Q_INVOKABLE void commitPendingDelete();
    Q_INVOKABLE void undoRecallMessage();
    Q_INVOKABLE void commitPendingRecall();
    QString pendingRecallMessage() const { return m_pendingRecallId; }
    QString pendingDeleteConversation() const { return m_pendingDeleteItems.isEmpty() ? QString() : m_pendingDeleteItems.constFirst().id; }
    int pendingDeleteCount() const { return static_cast<int>(m_pendingDeleteItems.size()); }
    Q_INVOKABLE void hideConversation(const QString& id, bool hide);
    Q_INVOKABLE bool isConversationHidden(const QString& id) const;
    Q_INVOKABLE void archiveConversation(const QString& id, bool archive);
    Q_INVOKABLE void setHiddenPin(const QString& pin, const QString& thenHideId = QString());
    Q_INVOKABLE bool canHideConversation(const QString& id) const;
    Q_INVOKABLE bool needsHiddenPin(const QString& id) const;
    Q_INVOKABLE void openHiddenConversation(const QString& id, const QString& msgId = QString());
    Q_INVOKABLE void requestHiddenFlow(const QString& flow, const QString& id = QString(), bool bypass = false);
    Q_INVOKABLE bool isConversationArchived(const QString& id) const { return m_archivedThreads.contains(id); }
    Q_INVOKABLE void setConversationAutoDelete(const QString& id, qint64 ttl);
    Q_INVOKABLE qint64 conversationAutoDelete(const QString& id) const { return m_autoDeleteTtl.value(id, 0); }

    Q_INVOKABLE void setReplyTarget(const QString& msgId);
    Q_INVOKABLE void clearReplyTarget();
    Q_INVOKABLE QString stepReplyTarget(int direction);

    Q_INVOKABLE bool scheduleMessage(const QString& text, qint64 sendAtMs);
    Q_INVOKABLE void cancelScheduledMessage(const QString& id);

    void triggerSimulatedIncomingCall(const QString& callerName = "Người gọi Zalo");
    void setTrayAvailableForTesting(int mode) { m_trayAvailableOverride = mode; emit settingsChanged(); }
    void triggerNotificationActionForTesting(const QString& key, const QString& action, const QString& token = {}) {
        onNotificationAction(key, action, token);
    }
    Q_INVOKABLE void answerCall(bool withCamera = true);
    Q_INVOKABLE void declineCall();
    Q_INVOKABLE void requestScreenshot(bool hideWindow = false);
    Q_INVOKABLE void printMedia(const QString& url);
    Q_INVOKABLE QVariantMap windowGeometry() const;
    Q_INVOKABLE void saveWindowGeometry(int x, int y, int width, int height, bool maximized);
    Q_INVOKABLE void notifyWindowVisibility(bool visible);
    Q_INVOKABLE void hideWindowToTray();

    Q_INVOKABLE QString cachedVideoThumbnail(const QString& key) const;
    Q_INVOKABLE void syncOfflineData();

    Q_INVOKABLE QVariantMap parseBinNetPayload(const QByteArray& payload);

    QVariantList groupInvites() const { return m_groupInvites; }
    bool groupInvitesLoading() const { return m_groupInvitesLoading; }
    QVariantList friendRecommendations() const { return m_friendRecommendations; }
    bool recommendationsLoading() const { return m_recommendationsLoading; }
    QVariantList profileRelatedGroups() const { return m_profileRelatedGroups; }
    QVariantList linkedDevices() const { return m_linkedDevices; }
    bool linkedDevicesLoading() const { return m_linkedDevicesLoading; }
    QVariantList blockedUsers() const { return m_blockedUsers; }
    Q_INVOKABLE void refreshGroupInvites();
    Q_INVOKABLE void joinGroupInvite(const QString& groupId);
    Q_INVOKABLE void deleteGroupInvite(const QString& groupId, bool blockFuture = false);
    Q_INVOKABLE void refreshFriendRecommendations();
    Q_INVOKABLE void refreshLinkedDevices(bool force = false);
    QVariantList otherLinkedDeviceRows() const;
    QString currentLinkedDeviceTimeText() const;
    void setLinkedDevicesForTesting(const QVariantList& devices);
    Q_INVOKABLE void refreshBlockedUsers();
    Q_INVOKABLE void scanAndOpenUrl(const QString& url);
    Q_INVOKABLE void reportAbuse(const QString& threadId, bool isGroup, int reason = 0, const QString& content = QString());
    Q_INVOKABLE void upgradeGroupToCommunity(const QString& groupId);
    Q_INVOKABLE void refreshBankAccounts();
    Q_INVOKABLE bool hasBankAccount(int binBank, const QString& numAccBank, int excludeAccountId = 0) const;
    void setBankAccountsForTesting(const QVariantList& accounts);
    Q_INVOKABLE void createBankAccount(int binBank, const QString& numAccBank, const QString& nameAccBank);
    Q_INVOKABLE void sendBankCard(int binBank, const QString& numAccBank, const QString& nameAccBank);
    Q_INVOKABLE void updateBankAccount(int accountId, int binBank, const QString& numAccBank, const QString& nameAccBank);
    Q_INVOKABLE void deleteBankAccount(int accountId, bool isDefault);
    Q_INVOKABLE int bankHintCount(const QString& text) const;
    BankDirectory* bankDirectory() const { return m_bankDirectory; }
    MessageTranslator* translator() const { return m_translator; }
    Q_INVOKABLE void fetchConversationSharedMedia(const QString& convId);
    Q_INVOKABLE QVariantList sharedItemsForConversation(const QString& convId, const QString& kind, int limit = 60);
    static QString bankShortNameForBin(int bin);

signals:
    void currentMentionsChanged();
    void userInputReceived();
    void swipeBackRequested();
    void interfaceZoomRequested(int delta);
    void pendingDeleteChanged();
    void pendingRecallChanged();
    void composerUrgencyChanged();
    void gifResultsChanged();
    void gifCategoriesChanged();
    void drawingBackgroundReady(const QString& url);
    void windowActivationRequested(const QString& activationToken);
    void hideWindowRequested();
    void syncPromptChanged();
    void groupMembersChanged(const QString& groupId);
    void quickMessagesChanged();
    void serverSettingsChanged();
    void kikiStateChanged();
    void sentFriendRequestsChanged();
    void myAvatarHistoryChanged();
    void conversationFlagsChanged();
    void hiddenFlowRequested(const QString& flow, const QString& convId, const QString& convName, bool bypass);
    void remindersChanged();
    void reminderDetailChanged();
    void notificationSourcesChanged();
    void loginStateChanged();
    void restoringSessionChanged();
    void userProfileChanged();
    void profileUpdateFinished(bool ok);
    void offlineModeChanged();
    void loginStatusChanged();
    void qrCodeChanged();
    void qrTimerTick();
    void qrMatrixChanged();
    void appOnlyLinkRequested(const QString& url, const QString& title, const QString& thumb);
    void qrLoginStepChanged();

    void currentConversationChanged();
    void currentGroupPendingCountChanged();
    void unreadReactionsChanged();
    void reactionJumpRequested(const QString& msgId);
    void composerStateChanged();
    void appLanguageChanged();
    void composerSendHintChanged();
    void connectionStateChanged(bool connected);
    void stickerRevisionChanged();
    void brokenMediaChanged();
    void mediaTooLargeChanged(const QString& url);
    void videoPlaybackReady(const QString& originalUrl, const QString& localFileUrl, const QString& error);
    void revealRequested(const QString& msgId);
    void revealFinished(const QString& msgId, int outcome);
    void conversationHitsReady(const QVariantList& hits);
    void messageSent(const QString& text);
    void incomingCallStateChanged(bool active);
    void clipboardAttachmentsReady(const QVariantList& items);
    void systemSoundsChanged();

    void currentProfileChanged();
    void stickerSuggestionsChanged();
    void phoneCardSuggestionChanged();
    void pollDialogChanged();
    void pinnedMessageChanged();
    void mobileSyncStateChanged();
    void mobileSyncProgressChanged();
    void navigationTabChanged();
    void settingsChanged();
    void chatBackgroundOpacityChanged();
    void vulkanSupportChanged();
    void trayAvailableChanged();
    void restartRequested();
    void memoryTrimRequested();
    void privacySettingsChanged();
    void soundSettingsChanged();
    void previewPlayingChanged();
    void historyLoadingChanged();
    void syncStateChanged();
    void userSearchFinished(bool ok, const QVariantMap& profile, const QString& message);
    void sidebarLookupChanged();
    void friendRequestFinished(bool ok, const QString& message);
    void groupCreateFinished(bool ok, const QString& message);
    void groupMembersAddFinished(bool ok, const QString& message);
    void notice(const QString& message);
    void textTooLong();
    void conversationStatusChanged();
    void currentConversationBackgroundChanged();
    void callBackgroundAvatarChanged();
    void userCoverChanged(const QString& userId);
    void groupDescriptionChanged(const QString& groupId);
    void chatBackgroundImageChanged();
    void replyTargetChanged();
    void scheduledMessagesChanged();
    void requestHideForScreenshot();
    void requestRestoreAfterScreenshot();
    void friendRequestsOpened();
    void unreadFriendRequestCountChanged();
    void friendRequestArrived(const QString& uid, const QString& name, const QString& avatar, const QString& message);
    void groupInvitesChanged();
    void friendRecommendationsChanged();
    void linkedDevicesChanged();
    void bankDataChanged();
    void forwardResult(const QString& threadId, bool ok);
    void blockedUsersChanged();
    void sharedMediaUpdated(const QString& convId);

private Q_SLOTS:
    void onPrepareForSleep(bool sleeping);
    void onNetworkManagerChanged(const QString& interface, const QVariantMap& changed, const QStringList& invalidated);

private:
    friend class MessageParser;
    friend class Views::NotificationCenterModel;

    struct Profile {
        QString name;
        QString avatar;
        int memberCount{0};
    };

    struct ProfileIngestOptions {
        enum class Conversations { Skip, IfPresent, Always };
        Conversations conversations{Conversations::Skip};
        bool stripDeviceSuffix{true};
        bool requireName{true};
        bool skipExisting{false};
        bool myDocumentsAlias{false};
        bool skipUnchanged{false};
    };

    void runDeepLink(const DeepLink& link);
    void resolveQrProfileLink(const QString& url);
    void fetchMyQrImage(const QString& url);
    void flushPendingDeepLink();
    void openUserFromLookup(bool ok, const QJsonValue& data, int code, bool openChat, bool byPhone);
    void notifyIncomingCallDbus(const QString& callerName);
    void notifyIncomingFriendRequest(const QString& uid, const QString& name, const QString& avatar, const QString& message);
    void saveSession();
    void setPref(const QString& key, const QVariant& value, void (ZaloClient::*notify)());
    void loadSession();
    void generateQrMatrix();
    QString L(const QString& vi, const QString& en) const { return m_appLanguage == "en" ? en : vi; }
    QString searchHitText(const Offline::ZaloOfflineStore::SearchHit& hit) const;
    void noticeCallUnavailable(const QString& reason);
    bool openLocalFile(const QString& path);
    static bool isRiskyToOpen(const QString& path);
    QString nextOpenFailureFile();
    void watchOpenFailure(const QString& failureFile, const QUrl& url);
    void reportOpenFailure(const QUrl& url);
    quint64 m_openSeq = 0;
    static constexpr int kScanUrlWaitMs = 2500;
    void setLoginStatus(const QString& message, bool isError);
    QString friendlyError(const QString& error, int code = 0) const;
    void failNotice(const QString& vi, const QString& en, const QString& error, int code = 0);
    bool failNoticeIf(bool ok, const QString& vi, const QString& en, const QString& error, int code = 0);
    void setUserBlocked(const QString& userId, bool block);
    void applyLocalBlocked(const QString& userId, bool blocked);
    void wireUiAndLogin();
    void wireSession(ZaloSession* session);
    void wireHistorySync(ZaloSession* session);
    void wireServices();
    void wireSocialServices();
    void wireMediaAndCalls(ZaloSession* session);
    void wireRealtimeTimers(ZaloSession* session);
    void startLogin();
    ServiceHooks baseHooks();

    void onSessionLoggedIn();
    void onSessionLoginFailed(const QString& reason);
    void onSessionLoginUnavailable(const QString& reason);
    void onSavedSessionUnavailable();
    void leaveOfflineCache();
    void watchConnectivity();
    void scheduleReconnectProbe();
    void loadAccountData(bool silent = false);
    void preloadRecentThreads();
    void handleSyncControl(const QString& actType, const QString& act, const QJsonValue& data, bool replayed);
    void requestMuteSnapshot(int attempt = 0);
    void handleGroupControl(const QString& act, const QJsonObject& data);
    void markThreadReadOnly(const QString& id, const QString& reason, qint64 ts);
    void purgeExpiredMessages();
    void migrateCachedParses();
    void noteAccountFlags(const QString& uid, const QJsonObject& profile);
    void openRemoteFile(const QString& url, const QString& fileName, const QString& goneText, bool openAfter);
    enum class DownloadOrigin { Message, Internal };
    using DownloadCanceller = std::function<void()>;
    DownloadCanceller downloadToFile(const QString& url, const QString& path, DownloadOrigin origin,
                                     std::function<void(const QString& error)> done,
                                     std::function<void(qint64, qint64)> progress = {});
    struct PhotoExport {
        QString error;
        QString path;
        bool keptOriginal{false};
    };
    void exportPhoto(const QString& url, const QString& path, std::function<void(const PhotoExport&)> done);
    struct MediaBatch;
    void runMediaBatch(const std::shared_ptr<MediaBatch>& batch);
    void finishMediaBatch(const MediaBatch& batch);
    bool isOwnLocalFile(const QString& path, const QString& url) const;
    void queueUnknownSenders(int first, int last);
    void scheduleExpiry();
    void loadReadOnlyThreads();
    void saveReadOnlyThreads() const;
    void refreshStrangerRank(const QString& convId);
    void syncFriendContext();
    QString ttlText(qint64 ttlMs) const;
    void handleRemoteDeletes(const QJsonArray& entries, const QString& actor, bool isGroup);
    void addSystemNotice(const QString& threadId, bool isGroup, const QString& text, qint64 ts,
                         const QVariantMap& extra = {});
    void loadAliases(int page = 1, QHash<QString, QString> collected = {});
    void applyAliases(const QHash<QString, QString>& complete);
    void applyGroupInfo(const QJsonObject& gridInfoMap);
    void callLogItem(const QJsonObject& obj, bool missed, Models::MessageItem* item, QString* label) const;
    void resolveGroupMembers(const QString& groupId);
    QHash<QString, QJsonArray> deliveredCandidates(const QJsonArray& msgs, bool isGroup) const;
    void sendDeliveredReceipts(const QJsonArray& msgs, bool isGroup);
    void loadUnreadMarks();
    void resyncAfterReconnect();
    void backfillReceipts();
    void refreshMyCloud();
    bool loadOfflineCache();
    void hydrateProfilesFromStore();
    bool hydrateConversations();
    void mergeCachedThread(const QString& convId);
    void mergeCachedThreadAsync(const QString& convId, std::function<void()> done = {});
    void finishSelectConversation(const QString& id);
    bool claimCacheMerge(const QString& convId);
    void applyCachedFirstPage(const QString& convId, QVector<Models::MessageItem> rows,
                              const QHash<QString, QJsonObject>& raws);
    void mergeCacheRows(const QString& convId, QVector<Models::MessageItem> rows, const QHash<QString, QJsonObject>& raws);
    bool loadOlderFromCache(const QString& convId);
    static constexpr int kCachePageRows = 200;
    QJsonObject rawMessage(const QString& msgId) const;
    void persistMessage(const QString& convId, const QString& msgId);
    void revalidateReplyTarget();
    void forgetRecalledContent(const QString& msgId);
    bool cacheUsable() const;
    bool isThreadResident(const QString& convId) const;
    void touchResidentThread(const QString& convId);
    void evictColdThreads(int maxResident = 12);
    void rememberMessageId(const QString& msgId);
    void releaseFreedMemory();
    void refreshPhoneImportedThreads();
    void startIdleMemoryTrim();
    void fetchBytes(const QString& url, std::function<void(const QByteArray& data, const QString& error)> done);
    void fetchRemoteBytes(const QUrl& url, std::function<void(const QByteArray& data, const QString& error)> done);
    void applyStrangerRank(const QString& id, const QJsonObject& data);
    void persistProfile(const QString& id, bool isGroup);
    QSet<QString> ingestProfiles(const QJsonObject& profiles, const ProfileIngestOptions& options,
                                 QSet<QString>* changed = nullptr);
    void ingestPreloadedThreads(const QJsonObject& response);
    struct UnreadHint {
        qulonglong newest{0};
        int count{0};
    };
    QHash<QString, UnreadHint> unreadHintsOf(const QJsonArray& msgs, bool isGroup) const;
    void markPreloadPending(const QJsonArray& msgs, bool isGroup, const QHash<QString, UnreadHint>& hints);
    void applyUnreadHints(const QHash<QString, UnreadHint>& hints);
    void settleOwnReplies(const QHash<QString, qulonglong>& newest);
    void applyReadPoints(const QJsonArray& clearUnreads);
    qulonglong readPointOf(const QString& convId);
    bool advanceReadPoint(const QString& convId, const QString& msgId);
    void resetReadPoints();
    void scheduleReadPointSync(int delayMs = 4000);
    void syncReadPoints();
    bool isThreadMuted(const QString& threadId);
    void showMessageNotification(const QString& threadId, const QString& title, const QString& body);
    void onNotificationAction(const QString& key, const QString& action, const QString& activationToken);
    void openConversationById(const QString& id);
    void markThreadRead(const QString& convId);
    void collectCurrentMentions(const QString& convId, int unreadCount);
    void loadDrafts();
    void dropLockedDraft(const QString& convId);
    void sendSeenFor(const QString& convId, bool isGroup);
    Models::MessageItem newLocalOutgoingItem(qint64 now);
    struct PendingText {
        QString localId;
        QString cliMsgId;
        QString text;
        QJsonArray mentions;
        QJsonArray styles;
        QJsonObject quoted;
    };
    bool sendTextTo(const QString& convId, bool isGroup, const QString& cleanText, const QJsonArray& mentions,
                    const QJsonObject& quoted, const QJsonArray& styles = QJsonArray(),
                    const QVariantMap& quoteView = QVariantMap(), int urgency = -1);
    void sendTextChain(const QString& convId, bool isGroup, QVector<PendingText> queue);
    void sendPlainChain(const QString& convId, bool isGroup, QStringList parts,
                        std::function<void(bool, const QString&)> done);
    void sendTextNow(const QString& convId, bool isGroup, const QString& text, const QJsonArray& mentions,
                     const QJsonObject& quoted,
                     const QString& localId, const QString& cliMsgId, const QJsonArray& styles = QJsonArray(),
                     std::function<void()> next = {});
    void noticeTextTooLong();
    void loadGroupInfo(const QStringList& groupIds);
    void sendForward(const QString& targetThreadId, const QString& msgId, bool notifySuccess,
                     std::function<void(bool ok)> done = {}, bool share = false);
    void rememberSharedOrigin(const QString& serverId, const QVariantMap& origin);
    void restoreSharedOrigins();
    void startContactCard(const QString& targetThreadId, const QString& contactId, const QString& contactName,
                          const QString& phone, std::function<void(bool ok)> done);
    void updateGroupComposite(const QString& groupId);
    void lookupCompositeMembers();
    void resolveUnknownUsers();
    QSet<QString> ingestMiniProfiles(const QJsonValue& data);
    void handleIncomingMessages(const QJsonArray& messages, bool isGroup, bool isOld);
    Models::MessageItem toMessageItem(const QJsonObject& msg, bool isGroup, QString* threadId, QString* preview) const;
    QString quotePreviewText(const QJsonObject& quote) const;
    QString fillHighlights(const QString& text, const QJsonArray& highlights) const;
    static bool isQuietMessageType(const QString& msgType);
    void ensureConversation(const QString& threadId, bool isGroup);
    void applyProfileToConversation(const QString& id);
    QString resolvedSenderName(const Models::MessageItem& item) const;
    QString previewPrefixFor(const Models::MessageItem& item, bool isGroup) const;
    void refreshGroupSenderPrefixes(const QSet<QString>& uids);
    void rebuildContacts();
    void rebuildContactsNow();
    void setSyncing(bool syncing);

    void handleReactions(const QJsonArray& reactions, bool isGroup, bool live = false);
    QString messageSnippet(const QString& convId, const QString& msgId) const;
    void showReactionNotification(const QString& convId, const QString& msgId, const QString& uid, const QString& icon);
    void refreshUnreadReactions();
    void refreshReactionSummary(const QString& convId, const QString& msgId);
    void handleTyping(const QString& threadId, const QString& userId, bool isGroup);
    void handleSeen(const QString& threadId, const QString& msgId, const QString& userId, bool isGroup);
    void handleDeliveredReceipt(const QString& threadId, const QString& msgId, bool isGroup);
    void handleDeliveredTsReceipt(const QString& threadId, qint64 ts, bool isGroup);
    void sendSeenForCurrent();
    void refreshPresence();
    void handlePresencePush(const QString& userId, qint64 lastOnline, int online);
    void loadLabels();
    void dropHiddenConversationsLocally(const QSet<QString>& ids);
    void loadArchivedChats();
    void loadAutoDeleteSettings();
    void resolveSticker(const QString& convId, const QString& msgId, qint64 stickerId);
    void resolveZInstantBankCard(const QString& convId, const QString& msgId, const QString& dataUrl);
    QString lookupSavedBankHolder(int binBank, const QString& accNum) const;
    void backfillBankCardHolders();
    void resolveDeferredContent(const QString& convId, const Models::MessageItem& item, const QJsonObject& raw);
    QString threadOfMessage(const QString& msgId) const;
    bool isGroupThread(const QString& threadId) const;
    using BulkStepDone = std::function<void(bool ok, const QString& error, int code)>;
    BulkStepDone bulkTally(int total, const QString& vi, const QString& en);
    bool requireOnlineForBulk();
    void setMuteWithResult(const QString& id, int seconds, BulkStepDone done);
    void setUnreadMarkWithResult(const QString& id, bool unread, BulkStepDone done);
    void archiveConversationWithResult(const QString& id, bool archive, BulkStepDone done);
    void stageConversationDeletes(const QStringList& ids);
    void pumpDeleteQueue();
    void handleMobileSyncControl(const QJsonObject& content);
    void setMobileSyncState(int state, const QString& status, int progress = 0);
    void trimMessageCaches();

    QHash<QString, QJsonObject> m_rawMessages;
    QHash<QString, QString> m_messageThread;
    QHash<QString, QVector<Offline::ZaloOfflineStore::ReactionEvent>> m_reactions;
    BoundedHash<QString, qint64> m_reactionClearedTs;
    QHash<QString, QStringList> m_reactionProbes;
    bool m_reactionProbeScheduled{false};
    QHash<QString, int> m_ingestDrops;
    bool m_phoneImporting{false};
    QVector<Offline::ZaloOfflineStore::ReactionEvent>& eventsOf(const QString& msgId);
    void refreshReactionSummaries(const QString& convId, const QStringList& ids);
    void flushReactionProbes();
    void pruneReactionCache();
    bool addReactionEvent(const QString& msgId, const QString& uid, const QString& icon, const QString& eventId, qint64 ts);
    void dropPendingReaction(const QString& msgId, const QString& icon);
    void clearReactionsOf(const QString& msgId, const QString& uid, qint64 clearTs = 0);
    BoundedSet<QString> m_brokenMedia;
    int m_brokenMediaRevision{0};
    QSet<QString> m_onlineIds;
    QSet<QString> m_officialIds;
    QSet<QString> m_inactiveIds;
    QSet<QString> m_blockedIds;
    QSet<QString> m_feedBlockedIds;
    QString m_activeProfileFullAvatar;
    void loadFullProfileAvatar(const QString& userId);
    void loadProfileFriendRequestState(const QString& userId);
    void setProfileFriendRequestState(const QString& userId, int state);
    QVariantList m_stickerSuggestions;
    quint64 m_stickerSuggestSeq{0};
    QString m_stickerSuggestDraft;
    QTimer* m_stickerSuggestTimer{nullptr};
    QVariantMap m_phoneCard;
    QString m_phoneCardDraftPhone;
    QHash<QString, QVariantMap> m_phoneCardCache;
    QSet<QString> m_phoneCardDismissed;
    bool m_phoneCardLimited{false};
    QTimer* m_phoneCardTimer{nullptr};
    void runPhoneCardLookup();
    void setPhoneCard(const QVariantMap& card);
    void runStickerSuggestions();
    static constexpr qint64 kMinPlausibleEpochMs = 946684800000LL;
    QSet<QString> m_seenSent;
    QSet<QString> m_seenInFlight;
    QHash<QString, qint64> m_typingUntil;
    QHash<QString, QString> m_typingUser;
    bool m_userLookupInFlight{false};
    qint64 m_currentLastOnline{0};
    qint64 m_lastTypingSent{0};
    quint64 m_localSeq{0};
    QTimer* m_presenceTimer{nullptr};
    bool m_windowVisible{true};
    bool m_windowViewing{true};
    QTimer* m_typingTimer{nullptr};
    QVector<Models::ContactItem> m_friendRequests;
    bool m_friendRequestsSeeded{false};
    QSet<QString> m_knownFriendRequestIds;
    QSet<QString> m_pendingFriendRequestNotifyUids;
    QSet<QString> m_seenFriendRequestIds;
    bool m_seenFriendRequestsLoaded{false};
    int m_unreadFriendRequestCount{0};
    void loadSeenFriendRequests();
    void saveSeenFriendRequests() const;
    void recomputeUnreadFriendRequests();
    QVariantList m_sentFriendRequests;
    QVariantList m_myAvatarHistory;
    Platform::SoundEngine* m_sound{nullptr};
    Call::CallBridge* m_calls{nullptr};
    QPointer<Platform::SystemTrayController> m_boundTray;
    QString m_lastCallPhase;
    void syncCallTrayState();

    QHash<QString, Profile> m_users;
    QHash<QString, QString> m_userCovers;
    QHash<QString, QString> m_fullAvatars;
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
    struct StrangerRank {
        int rank{0};
        QString title;
        QString text;
    };
    BoundedHash<QString, StrangerRank> m_strangerRanks;
    bool m_friendsKnown{false};
    bool m_friendsIngested{false};
    HiddenChats* m_hiddenChats{nullptr};
    QTimer* m_expiryTimer{nullptr};
    QSet<QString> m_archivedThreads;
    QHash<QString, quint64> m_archiveOpGen;
    QHash<QString, qint64> m_autoDeleteTtl;
    QSet<QString> m_historyLoaded;
    QString m_myUid;
    Views::QrCodeView* m_myQr{nullptr};
    bool m_restoringSession{false};
    int m_restoreAttempts{0};
    qint64 m_lastClientId{0};
    QString m_cachedUid;
    QSet<QString> m_cacheMerged;
    QSet<QString> m_phoneImportedResident;
    QHash<QString, qint64> m_cacheFloor;
    struct CachePagingKey {
        quint64 logoutGen{0};
        quint64 seq{0};
    };
    QHash<QString, CachePagingKey> m_cachePagingInFlight;
    quint64 m_cachePagingSeq{0};
    quint64 m_selectionSeq{0};
    QHash<QString, QVector<std::function<void()>>> m_cacheMergeWaiters;
    QStringList m_residentThreads;
    QSet<QString> m_recentIds;
    QSet<QString> m_preloadPendingIds;
    QStringList m_recentIdOrder;
    QTimer* m_trimTimer{nullptr};
    QTimer* m_idleTrimTimer{nullptr};
    QHash<QString, qint64> m_muteUntil;
    quint64 m_muteSyncEpoch{0};
    QSet<QString> m_markedUnread;
    struct GroupRoster {
        QStringList members;
        QSet<QString> admins;
        QString creator;
    };
    QHash<QString, GroupRoster> m_groupRosters;
    QHash<QString, QString> m_groupVersions;
    static constexpr int kGroupMembersCacheGroups = 4;
    mutable QCache<QString, QVariantList> m_groupMembersCache{kGroupMembersCacheGroups};
    QSet<QString> m_memberLookupInFlight;
    QSet<QString> m_compositeLookups;
    QTimer* m_compositeLookupTimer{nullptr};
    bool m_compositeLookupInFlight{false};
    QHash<QString, int> m_compositeRetries;
    BoundedSet<QString> m_compositeAsked;
    BoundedSet<QString> m_unresolvedMembers;
    BoundedHash<qint64, qint64> m_pollFetchedAt;
    BoundedHash<qint64, QJsonObject> m_pollDetails;
    BoundedHash<qint64, QString> m_pollGroups;
    qint64 m_pollDialogId{0};
    QString m_pollDialogGroupId;
    bool m_pollDialogVoters{false};
    Zalos::Core::Views::LabelRowsView* m_labelRows{nullptr};
    Zalos::Core::Views::ShortcutKeysView* m_screenshotShortcut{nullptr};
    Zalos::Core::Views::ShortcutKeysView* m_chatSearchShortcut{nullptr};
    Zalos::Core::Views::ConversationMenuState* m_menuState{nullptr};
    Zalos::Core::Views::ConversationBulkState* m_bulkState{nullptr};
    Zalos::Core::Views::BankAccountListView* m_bankAccountList{nullptr};
    Zalos::Core::Views::SocialViews* m_social{nullptr};
    Zalos::Core::Views::PinDetailView* m_pinDetailView{nullptr};
    Zalos::Core::Views::ReactionDetailView* m_reactionDetailView{nullptr};
    BoundedHash<qint64, Models::PollView*> m_pollObjects;
    void refreshPollObject(qint64 pollId);
    void storePollDetail(qint64 pollId, const QJsonObject& detail);
    bool canManagePoll(qint64 pollId, const QJsonObject& detail) const;
    QString pollErrorText(const QString& prefix, const QString& err, int code) const;
    QVariantList m_quickMessages;
    QHash<QString, int> m_serverSettings;
    void applyServerSettings(const QJsonValue& data);
    QVariantList m_reminders;
    QString m_remindersConvId;
    QVariantMap m_reminderDetail;
    Zalos::Core::Views::ReminderDetailView* m_reminderDetailView{nullptr};
    Zalos::Core::Views::NotificationCenterModel* m_notificationCenter{nullptr};
    void mergeReminderDetail(const QVariantMap& fields);
    void loadReminderResponses(const QString& reminderId);
    QHash<QString, QString> m_aliases;
    bool m_realtimeWasUp{false};
    QTimer* m_labelDebounce{nullptr};
    QTimer* m_readPointSyncTimer{nullptr};
    bool m_readPointSyncPending{false};
    QElapsedTimer m_readPointSyncFirstAsk;
    QElapsedTimer m_tooLongNotice;
    QTimer* m_memoryTrimTimer{nullptr};
    QHash<QString, qulonglong> m_readPoints;
    bool m_readPointsLoaded{false};
    int m_readPointSyncInFlight{0};
    int m_readPointSyncRetries{0};
    QTimer* m_profileRefreshTimer{nullptr};
    QTimer* m_friendEventDebounce{nullptr};
    QTimer* m_cloudPushDebounce{nullptr};
    QTimer* m_rebuildContactsTimer{nullptr};
    QSet<QString> m_historyExhausted;
    struct CloudPageState {
        QString lastMsgId;
        bool useOld{false};
        bool initialized{false};
        bool cloudFailed{false};
    };
    QHash<QString, CloudPageState> m_cloudPageState;
    void fetchInitialConversationHistory(const QString& id);
    void fetchCloudHistoryPage(const QString& convId, bool isGroup, bool isMyCloud, const QString& cursor,
                               bool useOld, bool initialOpen, bool allowOldFollowup);
    QVariantMap m_replyTarget;
    class MessageScheduler* m_scheduler{nullptr};
    Platform::DesktopNotifications* m_notifications{nullptr};
    QHash<QString, QString> m_notifiedMsgIds;
    QStringList m_currentMentionIds;
    bool m_seenBatchOpen{false};
    int m_composerUrgency{0};
    QHash<QString, int> m_pendingUrgency;
    QVariantList m_gifResults;
    QString m_gifKeyword;
    QVariantList m_gifCategories;
    bool m_gifCategoriesRequested{false};
    bool m_gifLoading{false};
    quint64 m_gifSeq{0};
    QHash<QString, QString> m_scrollAnchors;
    QStringList m_scrollAnchorOrder;
    QHash<QString, double> m_downloadProgress;
    QHash<QString, DownloadCanceller> m_downloadCancels;
    mutable QHash<QString, QString> m_downloadIndex;
    mutable bool m_downloadIndexLoaded{false};
    void ensureDownloadIndex() const;
    QString knownDownloadPath(const QString& key) const;
    void rememberDownload(const QString& key, const QString& path);
    QHash<QString, Views::FileStateView*> m_fileStateViews;
    void applyFileState(Views::FileStateView* view, bool recheckPath);
    void refreshFileState(const QString& url, bool recheckPath);
    void resetFileStates();
    QSet<QString> m_staleFileStates;
    QVector<Models::ConversationItem> m_pendingDeleteItems;
    QHash<QString, Models::ConversationItem> m_deleteRestore;
    QTimer* m_pendingDeleteTimer{nullptr};
    QTimer* m_deleteQueueTimer{nullptr};
    QStringList m_deleteQueue;
    QString m_pendingRecallId;
    QString m_pendingRecallConvId;
    QTimer* m_pendingRecallTimer{nullptr};
    void sendRecall(const QString& convId, const QString& msgId);
    QVariantList m_pendingDraftAttachments;
    Platform::BackgroundPortal* m_backgroundPortal{nullptr};
    Platform::PrintPortal* m_printPortal{nullptr};
    Media::VoiceRecorder* m_voiceRecorder{nullptr};
    Media::VoicePlayback* m_voicePlayback{nullptr};
    Platform::ShortcutMap* m_shortcuts{nullptr};
    Platform::AppLock* m_appLock{nullptr};
    QString m_pendingDeepLink;
    QNetworkAccessManager* m_linkNet{nullptr};
    Platform::StorageManager* m_storage{nullptr};
    Offline::MediaArchive* m_mediaArchive{nullptr};
    Offline::DataTransfer* m_dataTransfer{nullptr};
    GroupAdmin* m_groupAdmin{nullptr};
    LabelManager* m_labelManager{nullptr};
    Platform::UiState* m_ui{nullptr};
    Platform::ScreenshotService* m_screenshot{nullptr};
    BusinessTools* m_business{nullptr};
    StickerStore* m_stickerStore{nullptr};
    Models::EmojiCatalog* m_emojiCatalog{nullptr};
    PinBoard* m_pinBoard{nullptr};
    Models::MessageSearchModel* m_messageSearch{nullptr};
    Models::MessageSearchModel* m_peopleSearch{nullptr};
    Models::MessageSearchModel* m_hiddenSearch{nullptr};
    Models::CloudItemsModel* m_cloudItems{nullptr};
    Views::SocialUserView* m_sidebarLookupUser{nullptr};
    bool m_sidebarLookupBusy{false};
    bool m_sidebarLookupHasResult{false};
    QString m_sidebarLookupError;
    quint64 m_sidebarLookupGen{0};
    Models::RichComposer* m_composer{nullptr};
    Zalos::Core::Views::ChatController* m_chatController{nullptr};
    bool m_showSyncPrompt{false};
    bool m_syncPromptDismissedThisSession{false};
    QString m_voiceTarget;
    QTimer* m_restoreRetryTimer{nullptr};
    QTimer* m_reconnectProbeTimer{nullptr};
    qint64 m_lastPreconnectMs{0};
    QSet<QString> m_downloadsInFlight;
    InFlightKeys m_messageOps;
    bool m_loadingHistory{false};
    void resetHistoryLoading();
    bool m_syncing{false};
    quint64 m_accountLoadGen{0};
    quint64 m_logoutGen{0};
    quint64 m_chatSearchGen{0};
    quint64 m_syncSettleEpoch{0};
    QTimer* m_userLookupTimer{nullptr};

    bool m_isLoggedIn{false};
    bool m_isLoggingIn{false};
    bool m_hasLoginError{false};
    bool m_isOfflineMode{false};
    QString m_userName{""};
    QString m_userPhone{""};
    QString m_userAvatar{""};
    QString m_loginStatusMessage;
    QString m_qrImageUrl{""};
    QString m_qrCodeData{""};
    int m_qrSecondsRemaining{120};
    int m_qrSize{0};
    int m_qrLoginStep{0};
    QString m_scannedUserName;
    QString m_scannedUserAvatar;
    QVariantList m_qrMatrix;
    QString m_qrRenderedUrl;
    QTimer* m_qrTimer{nullptr};

    QString m_currentConvId{""};
    QString m_lastChatId;
    QString m_currentConvName;
    bool m_mediaBatchActive{false};
    QString m_currentConvAvatar;
    bool m_isConnected{false};

    bool m_incomingCallActive{false};
    QString m_incomingCallerName;

    struct UserProfileData {
        QString userId;
        QString displayName;
        QString zaloName;
        QString avatar;
        QString cover;
        int gender{0};
        qint64 dob{0};
        QString sdob;
        QString status;
        QString phoneNumber;
        bool isFriend{false};
        bool isBlocked{false};
        int friendRequestState{0};
    };
    UserProfileData m_myProfile;
    UserProfileData m_activeProfile;
    bool m_profileLoading{false};
    QString m_currentNavigationTab{"messages"};

    int m_mobileSyncState{0};
    QString m_mobileSyncStatus;
    int m_mobileSyncProgress{0};
    Sync::MobileHistorySync* m_historySync{nullptr};

    bool m_notifyNewMessage{true};
    bool m_notifyReactions{true};
    bool m_notifyFriendRequests{true};
    QStringList m_currentUnreadReactionIds;
    QString m_currentUnreadReactionIcon;
    static constexpr qint64 kReactionNotifyWindowMs = 120000;
    bool m_notifySound{false};
    bool m_notifyWhileOpen{false};
    bool m_antiPeeking{false};
    bool m_hideStrangers{false};
    bool m_rememberScrollPosition{true};
    QString m_ownMessageSide{QStringLiteral("right")};
    QString m_chatBackgroundMode{QStringLiteral("none")};
    qreal m_chatBackgroundOpacity{0.90};
    QTimer* m_opacitySaveTimer{nullptr};
    void saveChatBackgroundOpacity();
    QString m_chatBackgroundImage;
    bool m_showLabelFolders{false};
    QString m_labelFolderStyle{QStringLiteral("classic")};
    QString m_labelFolderBadge{QStringLiteral("tag")};
    QString m_conversationLabelStyle{QStringLiteral("icon")};
    bool m_labelFolderShowCount{false};
    bool m_composerCompact{true};
    QString m_sendKey{QStringLiteral("enter")};
    QString m_mapProvider{QStringLiteral("google")};
    bool m_showBusinessButton{true};
    bool m_showKikiButton{true};
    QString m_kikiState{QStringLiteral("idle")};
    void setKikiState(const QString& state);
    bool m_hardwareAcceleration{false};
    bool m_startupHardwareAcceleration{false};
    bool m_hardwareAccelerationFailed{false};
    QString m_renderBackendChoice{QStringLiteral("opengl")};
    QString m_startupRenderBackendChoice{QStringLiteral("opengl")};
    void finishVulkanProbe(int issue);
    int m_vulkanSupport{0};
    int m_vulkanIssue{0};
    static bool s_vulkanProbeDisabled;
    bool m_vulkanProbeRunning{false};
    QString m_defaultReaction{QStringLiteral("like")};
    int m_interfaceScale{100};
    bool m_customWindowFrame{false};
    bool m_startupCustomWindowFrame{false};
    QVariantList m_groupInvites;
    QVariantList m_friendRecommendations;
    QVariantList m_profileRelatedGroups;
    QVariantList m_linkedDevices;
    qint64 m_linkedDevicesFetchedMs{0};
    bool m_linkedDevicesLoading{false};
    BankDirectory* m_bankDirectory{nullptr};
    MessageTranslator* m_translator{nullptr};
    UpdateController* m_updates{nullptr};
    QVariantList m_blockedUsers;
    quint64 m_blockedFetchGen{0};
    QVariantList m_blockedPending;
    QSet<QString> m_blockedPendingIds;
    QVariantList m_cachedSystemSounds;
    bool m_systemSoundsLoaded{false};
    bool m_systemSoundsLoading{false};
    QHash<QString, QHash<QString, QVariantList>> m_serverSharedMedia;
    struct LastGroupSender {
        QString uid;
        qint64 ts{0};
    };
    QHash<QString, LastGroupSender> m_lastGroupSender;
    QSet<QString> m_bankCardFetching;
    BoundedSet<QString> m_bankCardResolved;
    int m_bankAccountsRequestsInFlight{0};
    bool m_sentRequestsLoading{false};
    bool m_groupInvitesLoading{false};
    bool m_recommendationsLoading{false};
    bool m_startHiddenInTray{false};
    bool m_closeToTray{true};
    bool m_trayMonochrome{false};
    bool m_launchHidden{false};
    int m_trayAvailableOverride{-1};

    bool m_blockTyping{false};
    bool m_blockDelivered{false};
    bool m_blockSeen{false};

    QString m_selectedRingtone{"classic"};
    QString m_selectedRingback{"classic"};
    QString m_selectedNotiSound{"pop"};
    bool m_isPreviewPlaying{false};
    QString m_currentPreviewSound{""};
    QString m_currentPreviewType{""};
    QTimer* m_previewTimer{nullptr};
    QString m_appLanguage{"en"};

    Models::ConversationModel* m_conversationModel{nullptr};
    Models::MessageModel* m_messageModel{nullptr};
    Models::ContactModel* m_contactModel{nullptr};
    Offline::ZaloOfflineStore* m_offlineStore{nullptr};
    ZaloApiClient* m_apiClient{nullptr};
};

}
