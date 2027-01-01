#include "views/confirm_actions.h"

#include "models/cloud_items_model.h"
#include "network/bank_accounts.h"
#include "network/blocked_users.h"
#include "network/business_tools.h"
#include "network/conversation_actions.h"
#include "network/group_admin.h"
#include "network/label_manager.h"
#include "network/message_removal.h"
#include "network/message_translator.h"
#include "network/poll_board.h"
#include "network/quick_messages.h"
#include "network/reminder_board.h"
#include "network/user_profile.h"
#include "network/zalo_client.h"
#include "platform/confirm_service.h"
#include "platform/language.h"
#include "platform/ui_state.h"

#include <QPointer>

#include <utility>

namespace Zalos::Core::Views {

using Network::ZaloClient;
using Platform::L;

void ConfirmActions::ask(Platform::ConfirmRequest request, Action action) {
    const QPointer<ZaloClient> client = ZaloClient::s_instance;
    if (!client) return;
    client->ui()->confirm()->ask(std::move(request), [client, action = std::move(action)] {
        if (client) action(*client);
    });
}

void ConfirmActions::deleteForEveryone(const QString& msgId) {
    ask({.name = QStringLiteral("deleteEveryoneDialog"),
         .title = L("Xóa tin nhắn với mọi người?", "Delete for everyone?"),
         .message = L("Tin nhắn sẽ bị xóa khỏi nhóm với tất cả thành viên.", "The message is removed from the group for every member."),
         .okText = L("Xóa", "Delete")},
        [msgId](ZaloClient& client) { client.removal()->deleteMessageForEveryone(msgId); });
}

void ConfirmActions::deleteSelectedMessages(MessageSelection* selection) {
    if (!selection) return;
    ask({.name = QStringLiteral("deleteSelectedDialog"),
         .title = L("Xóa %1 tin nhắn ở phía bạn?", "Delete %1 messages for you?").arg(selection->selectedIds().size()),
         .message = L("Người khác vẫn thấy các tin nhắn này.", "Other people still see these messages."),
         .okText = L("Xóa", "Delete")},
        [ids = selection->selectedIds(), selection = QPointer(selection)](ZaloClient& client) {
            client.removal()->deleteMessagesForMe(ids);
            if (selection) selection->exit();
        });
}

void ConfirmActions::recallSelectedMessages(MessageSelection* selection) {
    ZaloClient* client = ZaloClient::s_instance;
    if (!selection || !client) return;
    const QStringList ids = selection->selectedIds();
    constexpr int kMost = Network::MessageRemoval::kMaxRecallTogether;
    if (ids.size() > kMost) {
        client->showNotice(L("Chỉ thu hồi được tối đa %1 tin nhắn cùng lúc", "You can recall up to %1 messages at a time").arg(kMost));
        return;
    }
    ask({.name = QStringLiteral("recallSelectedDialog"),
         .title = L("Thu hồi %1 tin nhắn với mọi người?", "Recall %1 messages for everyone?").arg(ids.size()),
         .message = L("Người khác sẽ không còn xem được các tin nhắn này.", "Other people will no longer see these messages."),
         .okText = L("Thu hồi", "Recall")},
        [ids, convId = client->currentConversationId(), selection = QPointer(selection)](ZaloClient& target) {
            if (target.removal()->recallMessages(convId, ids) && selection) selection->exit();
        });
}

void ConfirmActions::deleteCloudItems(const QStringList& msgIds) {
    if (msgIds.isEmpty()) return;
    ask({.name = QStringLiteral("cloudDeleteDialog"),
         .title = L("Xóa %1 mục khỏi Tài liệu của tôi?", "Delete %1 items from My Documents?").arg(msgIds.size()),
         .message = L("Thao tác này chỉ xóa ở phía bạn.", "This only deletes them on your side."),
         .okText = L("Xóa", "Delete")},
        [msgIds](ZaloClient& client) {
            client.removal()->deleteCloudItems(msgIds);
            client.cloudItems()->clearSelection();
        });
}

void ConfirmActions::deleteConversation(const QString& convId) {
    if (convId.isEmpty()) return;
    ask({.name = QStringLiteral("deleteConversationDialog"),
         .title = L("Xóa hội thoại?", "Delete conversation?"),
         .message = L("Toàn bộ tin nhắn của hội thoại này sẽ bị xóa ở phía bạn trên mọi thiết bị. Người kia vẫn giữ tin nhắn.",
                      "All messages of this conversation will be deleted for you on every device. The other side keeps them."),
         .okText = L("Xóa", "Delete"),
         .maxWidth = 340},
        [convId](ZaloClient& client) { client.removal()->deleteConversationWithUndo(convId); });
}

void ConfirmActions::deleteConversations(const QStringList& convIds, ConversationSelection* selection) {
    if (convIds.isEmpty()) return;
    ask({.name = QStringLiteral("bulkDeleteConfirm"),
         .title = L("Xóa %1 hội thoại?", "Delete %1 conversations?").arg(convIds.size()),
         .message = L("Toàn bộ tin nhắn của các hội thoại đã chọn sẽ bị xóa ở phía bạn trên mọi thiết bị. Người kia vẫn giữ tin nhắn.",
                      "All messages of the selected conversations will be deleted for you on every device. The other side keeps them."),
         .okText = L("Xóa", "Delete")},
        [convIds, selection = QPointer(selection)](ZaloClient& client) {
            client.conversationActions()->deleteConversationsWithUndo(convIds);
            if (selection) selection->exit();
        });
}

void ConfirmActions::markAllRead() {
    ask({.name = QStringLiteral("markAllReadDialog"),
         .title = L("Đánh dấu đã đọc?", "Mark as read?"),
         .message = L("Mọi tin nhắn trong danh sách đang hiển thị sẽ được đánh dấu là đã đọc.",
                      "All messages in the conversations shown will be marked as read."),
         .okText = L("Đánh dấu", "Mark"),
         .danger = false},
        [](ZaloClient& client) { client.conversationActions()->markAllConversationsRead(); });
}

void ConfirmActions::reportMessage(const QString& text) {
    const ZaloClient* current = ZaloClient::s_instance;
    if (!current) return;
    ask({.name = QStringLiteral("reportMessageConfirmDialog"),
         .title = L("Báo cáo tin nhắn này?", "Report this message?"),
         .message = L("Tin nhắn sẽ được gửi tới Zalo để xem xét.", "The message will be sent to Zalo for review."),
         .okText = L("Báo cáo", "Report"),
         .maxWidth = 340},
        [text, convId = current->currentConversationId(), isGroup = current->currentConversationIsGroup()](ZaloClient& client) {
            client.reportAbuse(convId, isGroup, 0, text);
        });
}

void ConfirmActions::reportUser(const QString& userId) {
    ask({.name = QStringLiteral("reportUserConfirmDialog"),
         .title = L("Báo cáo người này?", "Report this person?"),
         .message = L("Báo cáo sẽ được gửi tới Zalo để xem xét. Bạn có thể chặn người này ngay bây giờ.",
                      "The report will be sent to Zalo for review. You can block this person right away."),
         .okText = L("Báo cáo", "Report")},
        [userId](ZaloClient& client) { client.reportAbuse(userId, false); });
}

void ConfirmActions::blockUser(const QString& userId) {
    ask({.name = QStringLiteral("blockUserConfirmDialog"),
         .title = L("Chặn người này?", "Block this person?"),
         .message = L("Người này sẽ không gửi được tin nhắn hay gọi cho bạn. Bạn có thể bỏ chặn bất cứ lúc nào.",
                      "This person will not be able to message or call you. You can unblock them at any time."),
         .okText = L("Chặn", "Block")},
        [userId](ZaloClient& client) { client.blockList()->block(userId); });
}

void ConfirmActions::unfriend(const QString& userId) {
    ask({.name = QStringLiteral("unfriendConfirmDialog"),
         .title = L("Xóa bạn này?", "Unfriend this person?"),
         .message = L("Người này sẽ bị xóa khỏi danh sách bạn bè của bạn. Bạn có thể gửi lời mời lại sau.",
                      "This person will be removed from your friends. You can send a new request later."),
         .okText = L("Xóa bạn", "Unfriend")},
        [userId](ZaloClient& client) { client.removeFriend(userId); });
}

void ConfirmActions::deleteAvatar(const QString& photoId) {
    ask({.name = QStringLiteral("avatarDeleteConfirmDialog"),
         .title = L("Xóa ảnh đại diện này?", "Delete this profile picture?"),
         .okText = L("Xóa", "Delete")},
        [photoId](ZaloClient& client) { client.profile()->deleteMyAvatar(photoId); });
}

void ConfirmActions::translateMessage(const QString& msgId, const QString& text) {
    ask({.name = QStringLiteral("translateConsentDialog"),
         .title = L("Dịch tin nhắn bằng Google?", "Translate messages with Google?"),
         .message = L("Nội dung tin bạn chọn dịch sẽ được gửi tới Google. Zalos không gửi tin nào khác. Bạn có thể tắt trong Cài đặt → Trò chuyện.",
                      "The text of messages you choose to translate is sent to Google. Zalos sends no other messages. You can turn this off in Settings → Chat."),
         .okText = L("Đồng ý và dịch", "Agree and translate"),
         .danger = false},
        [msgId, text](ZaloClient& client) {
            client.translator()->acceptConsent();
            client.translator()->translate(msgId, text);
        });
}

void ConfirmActions::removeReminder(const QString& reminderId) {
    ask({.name = QStringLiteral("removeReminderConfirmDialog"),
         .title = L("Xóa nhắc hẹn này?", "Delete this reminder?"),
         .message = L("Nhắc hẹn sẽ bị xóa cho mọi thành viên trong nhóm.", "The reminder will be removed for every member of the group."),
         .okText = L("Xóa", "Delete"),
         .maxWidth = 320},
        [reminderId](ZaloClient& client) { client.reminderBoard()->remove(reminderId); });
}

void ConfirmActions::removeLabel(int labelId, const QString& labelName) {
    ask({.name = QStringLiteral("labelRemoveConfirm"),
         .title = L("Xóa thẻ phân loại?", "Delete label?"),
         .message = L("Thẻ “%1” sẽ bị gỡ khỏi mọi hội thoại trên tất cả thiết bị.",
                      "“%1” is removed from every conversation on all devices.").arg(labelName),
         .okText = L("Xóa", "Delete"),
         .maxWidth = 340},
        [labelId](ZaloClient& client) { client.labels()->remove(labelId); });
}

void ConfirmActions::removeBankAccount(int accountId, bool isDefault) {
    ask({.name = QStringLiteral("bankDeleteConfirmDialog"),
         .title = L("Xóa tài khoản ngân hàng?", "Delete this bank account?"),
         .okText = L("Xóa", "Delete"),
         .maxWidth = 340},
        [accountId, isDefault](ZaloClient& client) { client.bankAccounts()->remove(accountId, isDefault); });
}

void ConfirmActions::upgradeGroup(const QString& groupId) {
    ask({.name = QStringLiteral("upgradeGroupConfirmDialog"),
         .title = L("Nâng cấp thành Cộng đồng?", "Upgrade to a Community?"),
         .message = L("Nhóm sẽ thành Cộng đồng và không thể chuyển lại thành nhóm thường.",
                      "The group becomes a Community and cannot go back to a regular group."),
         .okText = L("Nâng cấp", "Upgrade")},
        [groupId](ZaloClient& client) { client.groupAdmin()->upgradeGroupToCommunity(groupId); });
}

void ConfirmActions::disbandGroup(const QString& groupId) {
    ask({.name = QStringLiteral("disbandGroupConfirmDialog"),
         .title = L("Giải tán nhóm?", "Disband group?"),
         .message = L("Tất cả thành viên sẽ bị xóa khỏi nhóm và tin nhắn nhóm sẽ không còn. Không thể hoàn tác.",
                      "Everyone is removed and the group's messages are gone. This cannot be undone."),
         .okText = L("Giải tán", "Disband"),
         .maxWidth = 340},
        [groupId](ZaloClient& client) { client.groupAdmin()->disperseGroup(groupId); });
}

void ConfirmActions::transferGroupOwner(const QString& groupId, const QString& memberId, const QString& name) {
    ask({.name = QStringLiteral("transferOwnerConfirmDialog"),
         .title = L("Chuyển quyền trưởng nhóm?", "Transfer ownership?"),
         .message = L("%1 sẽ trở thành trưởng nhóm, bạn trở thành thành viên.", "%1 becomes the owner; you become a member.").arg(name),
         .okText = L("Chuyển quyền", "Transfer"),
         .danger = false,
         .maxWidth = 340},
        [groupId, memberId](ZaloClient& client) { client.groupAdmin()->transferGroupOwner(groupId, memberId); });
}

void ConfirmActions::removeGroupMember(const QString& groupId, const QString& memberId, const QString& name) {
    ask({.name = QStringLiteral("removeMemberConfirmDialog"),
         .title = L("Xóa thành viên?", "Remove member?"),
         .message = L("Xóa %1 khỏi nhóm?", "Remove %1 from the group?").arg(name),
         .okText = L("Xóa khỏi nhóm", "Remove"),
         .maxWidth = 340},
        [groupId, memberId](ZaloClient& client) { client.groupAdmin()->removeMemberFromGroup(groupId, memberId); });
}

void ConfirmActions::blockGroupMember(const QString& groupId, const QString& memberId, const QString& name) {
    ask({.name = QStringLiteral("blockMemberConfirmDialog"),
         .title = L("Chặn khỏi nhóm?", "Block from group?"),
         .message = L("%1 sẽ bị xóa khỏi nhóm và không thể tự tham gia lại cho đến khi được bỏ chặn.",
                      "%1 is removed and cannot join again until unblocked.").arg(name),
         .okText = L("Chặn", "Block"),
         .maxWidth = 340},
        [groupId, memberId](ZaloClient& client) { client.groupAdmin()->setBlocked(groupId, memberId, true); });
}

void ConfirmActions::deleteQuickMessage(qint64 id) {
    ask({.name = QStringLiteral("qmDeleteConfirmDialog"),
         .title = L("Xóa tin nhắn nhanh này?", "Delete this quick message?"),
         .message = L("Tin nhắn nhanh sẽ bị xóa và không thể khôi phục.", "This quick message will be deleted and cannot be restored."),
         .okText = L("Xóa", "Delete"),
         .maxWidth = 340},
        [id](ZaloClient& client) { client.quickMessages()->remove(id); });
}

void ConfirmActions::lockPoll(qint64 pollId) {
    ask({.name = QStringLiteral("lockPollConfirmDialog"),
         .title = L("Khóa bình chọn?", "Close this poll?"),
         .message = L("Sau khi khóa, mọi người sẽ không thể bình chọn nữa.", "Once closed, nobody can vote anymore."),
         .okText = L("Khóa bình chọn", "Close poll")},
        [pollId](ZaloClient& client) { client.polls()->lock(pollId); });
}

void ConfirmActions::leavePoll(Models::PollVoteDraft* draft) {
    ask({.name = QStringLiteral("leavePollConfirmDialog"),
         .title = L("Thoát bình chọn?", "Leave the poll?"),
         .message = L("Bạn chưa lưu bình chọn của mình. Thoát bình chọn?", "Your vote isn't saved yet. Leave anyway?"),
         .okText = L("Thoát", "Leave"),
         .danger = false},
        [draft = QPointer(draft)](ZaloClient& client) {
            if (draft) draft->markClean();
            client.polls()->closeDialog();
        });
}

void ConfirmActions::deleteCatalog(const QString& catalogId) {
    ask({.name = QStringLiteral("deleteCatalogConfirmDialog"),
         .title = L("Xóa danh mục này?", "Delete this catalog?"),
         .message = L("Danh mục và toàn bộ sản phẩm trong đó sẽ bị xóa. Thao tác này không hoàn tác được.",
                      "The catalog and all its products will be deleted. This cannot be undone."),
         .okText = L("Xóa", "Delete")},
        [catalogId](ZaloClient& client) { client.business()->deleteCatalog(catalogId); });
}

void ConfirmActions::deleteProduct(const QString& catalogId, const QString& productId) {
    ask({.name = QStringLiteral("deleteProductConfirmDialog"),
         .title = L("Xóa sản phẩm này?", "Delete this product?"),
         .message = L("Sản phẩm sẽ bị xóa khỏi danh mục. Thao tác này không hoàn tác được.",
                      "The product will be removed from the catalog. This cannot be undone."),
         .okText = L("Xóa", "Delete")},
        [catalogId, productId](ZaloClient& client) { client.business()->deleteProduct(catalogId, productId); });
}

void ConfirmActions::deleteSelectedProducts() {
    const ZaloClient* current = ZaloClient::s_instance;
    if (!current) return;
    ask({.name = QStringLiteral("deleteProductsConfirmDialog"),
         .title = L("Xóa %1 sản phẩm?", "Delete %1 products?").arg(current->business()->selectedProductCount()),
         .message = L("Các sản phẩm đã chọn sẽ bị xóa khỏi danh mục. Thao tác này không hoàn tác được.",
                      "The selected products will be removed from the catalog. This cannot be undone."),
         .okText = L("Xóa", "Delete")},
        [](ZaloClient& client) { client.business()->deleteSelectedProducts(); });
}

void ConfirmActions::deleteAutoReply(qint64 ruleId) {
    ask({.name = QStringLiteral("deleteAutoReplyConfirmDialog"),
         .title = L("Xóa tin trả lời tự động này?", "Delete this auto-reply?"),
         .message = L("Quy tắc trả lời tự động sẽ bị xóa. Thao tác này không hoàn tác được.",
                      "The auto-reply rule will be deleted. This cannot be undone."),
         .okText = L("Xóa", "Delete")},
        [ruleId](ZaloClient& client) { client.business()->deleteAutoReply(ruleId); });
}

void ConfirmActions::clearMediaArchive() {
    ask({.name = QStringLiteral("clearArchiveConfirmDialog"),
         .title = L("Xóa kho media đã tự lưu?", "Clear auto-saved media archive?"),
         .message = L("Chỉ xóa tệp trong kho tự lưu; tin nhắn và thư mục Tải xuống không bị ảnh hưởng.",
                      "Clears auto-saved files only; messages and Downloads are untouched."),
         .okText = L("Xóa kho", "Clear")},
        [](ZaloClient& client) { client.clearMediaArchive(); });
}

}
