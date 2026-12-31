#pragma once

#include <QtQml/qqmlregistration.h>

#include "network/backup_plan.h"
#include "views/bank_views.h"
#include "views/business_views.h"
#include "views/chat_composer_views.h"
#include "views/chat_controller_views.h"
#include "views/chat_pin_views.h"
#include "views/chat_reaction_views.h"
#include "views/chat_scroll_views.h"
#include "views/chat_suggest_controller.h"
#include "views/action_menu_model.h"
#include "views/composer_tool_model.h"
#include "views/conversation_menu_model.h"
#include "views/edit_menu_model.h"
#include "views/message_menu_model.h"
#include "views/shell_menu_model.h"
#include "views/conversation_info_view.h"
#include "views/conversation_selection.h"
#include "views/file_state_views.h"
#include "views/forward_sender.h"
#include "views/label_views.h"
#include "views/map_views.h"
#include "views/media_views.h"
#include "views/message_extra_views.h"
#include "views/message_selection.h"
#include "views/notification_center_views.h"
#include "views/page_list.h"
#include "views/scroll_reveal.h"
#include "network/setting_entry.h"
#include "views/settings_views.h"
#include "views/sidebar_search_views.h"
#include "views/social_views.h"

namespace Zalos::QmlSingletons {

struct LabelViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::LabelView)
    QML_NAMED_ELEMENT(LabelView)
    QML_UNCREATABLE("Read it from ZaloClient.labelRows.rows")
};

struct LabelRowsViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::LabelRowsView)
    QML_ANONYMOUS
};

struct ConversationMenuStateForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ConversationMenuState)
    QML_NAMED_ELEMENT(ConversationMenuState)
    QML_UNCREATABLE("Read it from ZaloClient.conversationActions.menuState")
};

struct ConversationBulkStateForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ConversationBulkState)
    QML_NAMED_ELEMENT(ConversationBulkState)
    QML_UNCREATABLE("Read it from ZaloClient.conversationActions.bulkState")
};

struct ShortcutKeysViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ShortcutKeysView)
    QML_ANONYMOUS
};

struct ShortcutLayoutForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ShortcutLayout)
    QML_NAMED_ELEMENT(ShortcutLayout)
};

struct ShortcutGroupViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ShortcutGroupView)
    QML_NAMED_ELEMENT(ShortcutGroupView)
    QML_UNCREATABLE("Read it from ShortcutLayout.groupAt")
};

struct ShortcutCommandViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ShortcutCommandView)
    QML_NAMED_ELEMENT(ShortcutCommandView)
    QML_UNCREATABLE("Read it from ShortcutGroupView.commands")
};

struct OptionListModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::OptionListModel)
    QML_NAMED_ELEMENT(OptionListModel)
};

struct BackupFileCheckForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BackupFileCheck)
    QML_NAMED_ELEMENT(BackupFileCheck)
};

struct QrCodeViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::QrCodeView)
    QML_NAMED_ELEMENT(QrCodeView)
};

struct BankQrViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BankQrView)
    QML_NAMED_ELEMENT(BankQrView)
};

struct BankNoteViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BankNoteView)
    QML_NAMED_ELEMENT(BankNoteView)
};

struct BankAccountDraftForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BankAccountDraft)
    QML_NAMED_ELEMENT(BankAccountDraft)
};

struct BankSearchViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BankSearchView)
    QML_NAMED_ELEMENT(BankSearchView)
};

struct BankRowViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BankRowView)
    QML_NAMED_ELEMENT(BankRowView)
    QML_UNCREATABLE("Read it from BankSearchView.at")
};

struct BankAccountViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BankAccountView)
    QML_NAMED_ELEMENT(BankAccountView)
    QML_UNCREATABLE("Read it from BankAccountListView.at")
};

struct BankAccountListViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BankAccountListView)
    QML_NAMED_ELEMENT(BankAccountListView)
    QML_UNCREATABLE("Read it from ZaloClient.bankAccountList")
};

struct BusinessProfileViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BusinessProfileView)
    QML_NAMED_ELEMENT(BusinessProfileView)
    QML_UNCREATABLE("Read it from ZaloClient.business.profileView")
};

struct BusinessCatalogViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BusinessCatalogView)
    QML_NAMED_ELEMENT(BusinessCatalogView)
    QML_UNCREATABLE("Read it from ZaloClient.business.catalogs")
};

struct BusinessProductViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BusinessProductView)
    QML_NAMED_ELEMENT(BusinessProductView)
    QML_UNCREATABLE("Read it from ZaloClient.business.products")
};

struct BusinessAutoReplyViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BusinessAutoReplyView)
    QML_NAMED_ELEMENT(BusinessAutoReplyView)
    QML_UNCREATABLE("Read it from ZaloClient.business.autoReplies")
};

struct BusinessProductDraftForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BusinessProductDraft)
    QML_NAMED_ELEMENT(BusinessProductDraft)
};

struct BusinessAutoReplyDraftForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::BusinessAutoReplyDraft)
    QML_NAMED_ELEMENT(BusinessAutoReplyDraft)
};

struct SidebarSearchControllerForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::SidebarSearchController)
    QML_NAMED_ELEMENT(SidebarSearchController)
};

struct SocialMemberViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::SocialMemberView)
    QML_NAMED_ELEMENT(SocialMemberView)
    QML_UNCREATABLE("Read it from ZaloClient.social lists")
};

struct SocialUserViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::SocialUserView)
    QML_NAMED_ELEMENT(SocialUserView)
};

struct GroupInviteViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::GroupInviteView)
    QML_NAMED_ELEMENT(GroupInviteView)
    QML_UNCREATABLE("Read it from ZaloClient.social.groupInvites")
};

struct GroupPreviewViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::GroupPreviewView)
    QML_NAMED_ELEMENT(GroupPreviewView)
    QML_UNCREATABLE("Read it from ZaloClient.social.groupPreview")
};

struct GroupSettingsViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::GroupSettingsView)
    QML_NAMED_ELEMENT(GroupSettingsView)
    QML_UNCREATABLE("Read it from ZaloClient.social.groupSettings")
};

struct IdSetForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::IdSet)
    QML_NAMED_ELEMENT(IdSet)
};

struct MemberRosterForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MemberRoster)
    QML_NAMED_ELEMENT(MemberRoster)
};

struct SocialViewsForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::SocialViews)
    QML_ANONYMOUS
};

struct StickerCategoryListForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::StickerCategoryList)
    QML_NAMED_ELEMENT(StickerCategoryList)
};

struct StickerCategoryViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::StickerCategoryView)
    QML_NAMED_ELEMENT(StickerCategoryView)
    QML_UNCREATABLE("Read it from StickerCategoryList.categories")
};

struct StickerInfoViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::StickerInfoView)
    QML_NAMED_ELEMENT(StickerInfoView)
};

struct ImageViewerEntriesForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ImageViewerEntries)
    QML_NAMED_ELEMENT(ImageViewerEntries)
};

struct ImageViewerEntryForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ImageViewerEntry)
    QML_NAMED_ELEMENT(ImageViewerEntry)
    QML_UNCREATABLE("Read it from ImageViewerEntries.items")
};

struct PinImageViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::PinImageView)
    QML_NAMED_ELEMENT(PinImageView)
    QML_UNCREATABLE("Read it from PinDetailView.images")
};

struct PinDetailViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::PinDetailView)
    QML_NAMED_ELEMENT(PinDetailView)
    QML_UNCREATABLE("Use ZaloClient.pinDetailView")
};

struct ReminderDetailViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ReminderDetailView)
    QML_NAMED_ELEMENT(ReminderDetailView)
    QML_UNCREATABLE("Use ZaloClient.reminderDetail")
};

struct ReactionGroupViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ReactionGroupView)
    QML_NAMED_ELEMENT(ReactionGroupView)
    QML_UNCREATABLE("Read it from ReactionDetailView.tabs")
};

struct ReactionPersonViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ReactionPersonView)
    QML_NAMED_ELEMENT(ReactionPersonView)
    QML_UNCREATABLE("Read it from ReactionDetailView.shownPeople")
};

struct ReactionDetailViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ReactionDetailView)
    QML_NAMED_ELEMENT(ReactionDetailView)
    QML_UNCREATABLE("Use ZaloClient.reactionBoard.detailView")
};

struct FileStateViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::FileStateView)
    QML_NAMED_ELEMENT(FileStateView)
    QML_UNCREATABLE("Use ZaloClient.files.stateOf")
};

struct MessageExtraViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MessageExtraView)
    QML_NAMED_ELEMENT(MessageExtraView)
};

struct MediaRunViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MediaRunView)
    QML_NAMED_ELEMENT(MediaRunView)
};

struct MediaRunLayoutBoxForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MediaRunLayoutBox)
    QML_NAMED_ELEMENT(MediaRunLayoutBox)
};

struct MediaTileViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MediaTileView)
    QML_NAMED_ELEMENT(MediaTileView)
};

struct StickerEntryViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::StickerEntryView)
    QML_NAMED_ELEMENT(StickerEntryView)
    QML_UNCREATABLE("Read it from MessageExtraView.stickerViews")
};

struct ChatComposerViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ChatComposerView)
    QML_NAMED_ELEMENT(ChatComposerView)
};

struct ChatSuggestControllerForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ChatSuggestController)
    QML_NAMED_ELEMENT(ChatSuggestController)
};

struct ChatScrollPolicyForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ChatScrollPolicy)
    QML_NAMED_ELEMENT(ChatScrollPolicy)
};

struct ChatRevealFlowForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ChatRevealFlow)
    QML_NAMED_ELEMENT(ChatRevealFlow)
};

struct DraftAttachmentModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::DraftAttachmentModel)
    QML_NAMED_ELEMENT(DraftAttachmentModel)
};

struct NotificationCenterModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::NotificationCenterModel)
    QML_ANONYMOUS
};

struct PinTopicViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::PinTopicView)
    QML_NAMED_ELEMENT(PinTopicView)
};

struct MessageMenuInfoViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MessageMenuInfoView)
    QML_NAMED_ELEMENT(MessageMenuInfoView)
};

struct ConversationSwitchViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ConversationSwitchView)
    QML_NAMED_ELEMENT(ConversationSwitchView)
};

struct MessageMenuMessageViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MessageMenuMessageView)
    QML_NAMED_ELEMENT(MessageMenuMessageView)
};

struct ChatItemViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ChatItemView)
    QML_NAMED_ELEMENT(ChatItemView)
};

struct QuickMessageViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::QuickMessageView)
    QML_NAMED_ELEMENT(QuickMessageView)
};

struct ReactionOptionViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ReactionOptionView)
    QML_NAMED_ELEMENT(ReactionOptionView)
};

struct ScheduledMessageViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ScheduledMessageView)
    QML_NAMED_ELEMENT(ScheduledMessageView)
};

struct FormatStateViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::FormatStateView)
    QML_NAMED_ELEMENT(FormatStateView)
};

struct SharedPreviewModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::SharedPreviewModel)
    QML_ANONYMOUS
};

struct ActionMenuModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ActionMenuModel)
    QML_NAMED_ELEMENT(ActionMenuModel)
    QML_UNCREATABLE("")
};

struct ConversationMenuModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ConversationMenuModel)
    QML_NAMED_ELEMENT(ConversationMenuModel)
};

struct EditMenuModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::EditMenuModel)
    QML_NAMED_ELEMENT(EditMenuModel)
};

struct MapPickerMenuModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MapPickerMenuModel)
    QML_NAMED_ELEMENT(MapPickerMenuModel)
};

struct MessageMenuModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MessageMenuModel)
    QML_NAMED_ELEMENT(MessageMenuModel)
};

struct ShellMenuModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ShellMenuModel)
    QML_NAMED_ELEMENT(ShellMenuModel)
};

struct ChatMenuModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ChatMenuModel)
    QML_NAMED_ELEMENT(ChatMenuModel)
};

struct BackupPlanForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Network::BackupPlan)
    QML_NAMED_ELEMENT(BackupPlan)
};

struct PageListForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::PageList)
    QML_NAMED_ELEMENT(PageList)
};

struct SettingEntryForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Network::SettingEntry)
    QML_NAMED_ELEMENT(SettingEntry)
};

struct ComposerToolModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ComposerToolModel)
    QML_NAMED_ELEMENT(ComposerToolModel)
};

struct ConversationInfoViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ConversationInfoView)
    QML_NAMED_ELEMENT(ConversationInfoView)
};

struct MemberViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MemberView)
    QML_NAMED_ELEMENT(MemberView)
};

struct CloudSummaryViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::CloudSummaryView)
    QML_NAMED_ELEMENT(CloudSummaryView)
};

struct PollRefViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::PollRefView)
    QML_NAMED_ELEMENT(PollRefView)
};

struct ChatControllerForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ChatController)
    QML_ANONYMOUS
};

struct MediaRunCellModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MediaRunCellModel)
    QML_ANONYMOUS
};

struct ConversationSelectionForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ConversationSelection)
    QML_NAMED_ELEMENT(ConversationSelection)
};

struct MessageSelectionForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::MessageSelection)
    QML_NAMED_ELEMENT(MessageSelection)
};

struct NameFilterProxyModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::NameFilterProxyModel)
    QML_NAMED_ELEMENT(NameFilterProxyModel)
};

struct RowLimitProxyModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::RowLimitProxyModel)
    QML_NAMED_ELEMENT(RowLimitProxyModel)
};

struct LabelCandidateModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::LabelCandidateModel)
    QML_NAMED_ELEMENT(LabelCandidateModel)
};

struct ForwardTargetModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ForwardTargetModel)
    QML_NAMED_ELEMENT(ForwardTargetModel)
};

struct ForwardSenderForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ForwardSender)
    QML_NAMED_ELEMENT(ForwardSender)
};

struct ScrollRevealForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ScrollReveal)
    QML_NAMED_ELEMENT(ScrollReveal)
};

struct GroupInviteModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::GroupInviteModel)
    QML_NAMED_ELEMENT(GroupInviteModel)
};

struct LocalPeopleModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::LocalPeopleModel)
    QML_NAMED_ELEMENT(LocalPeopleModel)
};

struct ProfileGroupModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ProfileGroupModel)
    QML_NAMED_ELEMENT(ProfileGroupModel)
};

struct AvatarHistoryModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::AvatarHistoryModel)
    QML_NAMED_ELEMENT(AvatarHistoryModel)
};

struct GifGridModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::GifGridModel)
    QML_NAMED_ELEMENT(GifGridModel)
};

struct StickerGridModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::StickerGridModel)
    QML_NAMED_ELEMENT(StickerGridModel)
};

struct KikiChatModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::KikiChatModel)
    QML_NAMED_ELEMENT(KikiChatModel)
};

struct ChatSearchHitModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ChatSearchHitModel)
    QML_NAMED_ELEMENT(ChatSearchHitModel)
};

}
