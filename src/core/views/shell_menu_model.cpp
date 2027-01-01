#include "views/shell_menu_model.h"

#include "models/cloud_items_model.h"
#include "models/conversation_model.h"
#include "network/business_tools.h"
#include "network/conversation_actions.h"
#include "network/group_admin.h"
#include "network/label_manager.h"
#include "network/link_opener.h"
#include "network/zalo_client.h"
#include "platform/language.h"
#include "platform/screenshot_service.h"
#include "platform/shortcut_map.h"
#include "platform/ui_state.h"
#include "views/confirm_actions.h"
#include "views/label_views.h"

namespace Zalos::Core::Views {

using Network::ZaloClient;
using Platform::L;

namespace {

struct TypeChoice {
    const char* row;
    const char* type;
    const char* icon;
    const char* vi;
    const char* en;
};

constexpr TypeChoice kTypeChoices[] = {
    {"typeFilterAll", "all", "chat", "Tất cả hội thoại", "All conversations"},
    {"typeFilterGroup", "group", "group", "Chỉ hội thoại nhóm", "Groups only"},
    {"typeFilterDirect", "direct", "user", "Chỉ hội thoại cá nhân", "Direct chats only"},
    {"typeFilterFriend", "friend", "user_check", "Chỉ hội thoại bạn bè", "Friends only"},
    {"typeFilterStranger", "stranger", "person_search", "Chỉ hội thoại người lạ", "Strangers only"},
};

struct ReportReason {
    const char* row;
    int code;
    const char* vi;
    const char* en;
};

constexpr ReportReason kReportReasons[] = {
    {"reportReasonSensitive", 1, "Nội dung nhạy cảm", "Sensitive content"},
    {"reportReasonAnnoy", 2, "Làm phiền", "Harassment"},
    {"reportReasonFraud", 3, "Lừa đảo", "Fraud"},
};

constexpr const char* kIssuesUrl = "https://github.com/cpfriend1721994/zalos/issues";

int nextDelay(int seconds) {
    if (seconds == 0) return 3;
    return seconds == 3 ? 5 : 0;
}

}

ShellMenuModel::ShellMenuModel(QObject* parent) : ActionMenuModel(parent) {
    if (!m_client) return;
    follow(m_client.data(), &ZaloClient::currentConversationChanged, &ZaloClient::navigationTabChanged);
    follow(m_client->labelRows(), &LabelRowsView::changed);
    follow(m_client->screenshot(), &Platform::ScreenshotService::captureDelayChanged);
    follow(m_client->conversationModel(), &Models::ConversationModel::filterChanged, &Models::ConversationModel::unreadCountChanged);
    follow(m_client->cloudItems(), &Models::CloudItemsModel::menuChanged, &Models::CloudItemsModel::selectionChanged);
}

void ShellMenuModel::fill(MenuRows& rows) {
    switch (m_menu) {
    case None: break;
    case Account: fillAccount(rows); break;
    case Screenshot: fillScreenshot(rows); break;
    case Business: fillBusiness(rows); break;
    case AddFriend: fillAddFriend(rows); break;
    case LabelFolder: fillLabelFolder(rows); break;
    case LabelFilter: fillLabelFilter(rows); break;
    case TypeFilter: fillTypeFilter(rows); break;
    case CloudItem: fillCloudItem(rows); break;
    }
}

void ShellMenuModel::fillAccount(MenuRows& rows) {
    ZaloClient* client = m_client;
    rows.add(QStringLiteral("accountMenuSettings"), "settings", L("Cài đặt", "Settings"), [client] { client->openSettings(QStringLiteral("general")); });
    rows.add(QStringLiteral("accountMenuShortcuts"), "keyboard", L("Phím tắt", "Keyboard shortcuts"), [this] { emit shortcutsRequested(); });
    rows.add(QStringLiteral("accountMenuReport"), "help", L("Báo lỗi", "Report issue"),
             [client] { client->links()->openExternalUrl(QString::fromLatin1(kIssuesUrl)); });
    rows.add(QStringLiteral("accountMenuLogout"), "logout", L("Đăng xuất", "Log out"), [this] { emit logoutRequested(); }).danger();
}

void ShellMenuModel::fillScreenshot(MenuRows& rows) {
    auto* shot = m_client->screenshot();
    rows.add(QStringLiteral("snipWindowRow"), "screenshot", L("Chụp cửa sổ Zalos", "Capture Zalos window"), [shot] { shot->captureZalosWindow(); })
        .shortcut(m_client->shortcuts()->primaryText(QStringLiteral("app.screenshotWindow")));
    rows.add(QStringLiteral("snipChatRow"), "chat", L("Chụp khung trò chuyện", "Capture chat area"), [shot] { shot->captureChatArea(); })
        .enabled(m_client->currentNavigationTab() == QLatin1String("messages") && !m_client->currentConversationId().isEmpty());
    rows.add(QStringLiteral("snipScreenRow"), "crop", L("Chụp màn hình kèm Zalos", "Capture screen with Zalos"), [shot] { shot->captureRegion(false); });
    rows.add(QStringLiteral("snipHiddenRow"), "crop", L("Chụp màn hình ẩn Zalos", "Capture screen hiding Zalos"), [shot] { shot->captureRegion(true); });
    rows.divider("snipDivider");
    const int delay = shot->captureDelaySeconds();
    const QString label = delay == 0 ? L("Độ trễ: chụp ngay", "Delay: immediately") : L("Độ trễ: %1 giây", "Delay: %1 seconds").arg(delay);
    rows.add(QStringLiteral("snipDelayRow"), "timer", label, [shot, delay] { shot->setCaptureDelaySeconds(nextDelay(delay)); }).keepOpen();
}

void ShellMenuModel::fillBusiness(MenuRows& rows) {
    auto* business = m_client->business();
    rows.header(L("Công cụ zBusiness", "zBusiness Tools"));
    rows.divider("bizDivider");
    rows.add(QStringLiteral("bizProfileRow"), "biz_tools", L("Hồ sơ & Công cụ kinh doanh", "Business Profile & Tools"), [business] { business->open(); });
    rows.add(QStringLiteral("bizCatalogRow"), "catalog", L("Danh mục sản phẩm", "Product Catalog"), [business] { business->openCatalog(); });
    rows.add(QStringLiteral("bizReplyRow"), "autoreply", L("Trả lời tự động", "Auto reply"), [business] { business->openAutoReply(); });
    rows.add(QStringLiteral("bizPackageRow"), "briefcase", L("Quản lý gói zBusiness", "Manage zBusiness Package"), [business] { business->openPackage(); });
}

void ShellMenuModel::fillAddFriend(MenuRows& rows) {
    ZaloClient* client = m_client;
    rows.add(QStringLiteral("addFriendRow"), "user_add", L("Tìm & thêm bạn", "Find & add friend"), [client] { client->ui()->openAddFriend(); });
    rows.add(QStringLiteral("createGroupRow"), "group_add", L("Tạo nhóm", "Create group"), [client] { client->ui()->openCreateGroup(); });
    rows.add(QStringLiteral("joinGroupRow"), "link", L("Vào nhóm qua link", "Join group via link"), [client] { client->groupAdmin()->openJoin(); });
}

void ShellMenuModel::fillLabelFolder(MenuRows& rows) {
    const LabelView* label = m_client->labelRows()->labelById(m_labelId);
    if (!label) return;
    ZaloClient* client = m_client;
    const int id = m_labelId;
    rows.header(label->text()).dot(label->dotColor());
    rows.divider("labelMenuDivider");
    rows.add(QStringLiteral("labelMenuEdit"), "edit", L("Sửa", "Edit"), [client, id] { client->ui()->setLabelMembers(id); });
    rows.add(QStringLiteral("labelMenuMarkRead"), "check", L("Đánh dấu đã đọc", "Mark as read"),
             [client, id] { client->conversationActions()->markLabelConversationsRead(id); });
    rows.add(QStringLiteral("labelMenuRemove"), "trash", L("Xóa thẻ", "Remove label"),
             [id, name = label->text()] { ConfirmActions().removeLabel(id, name); }).danger();
}

void ShellMenuModel::fillLabelFilter(MenuRows& rows) {
    auto* conversations = m_client->conversationModel();
    const int current = conversations->labelFilter();
    rows.add(QStringLiteral("labelFilterAll"), "chat", L("Tất cả hội thoại", "All conversations"), [conversations] { conversations->setLabelFilter(0); })
        .check(current == 0);
    for (const LabelView* label : m_client->labelRows()->views()) {
        rows.add(QStringLiteral("labelFilter_%1").arg(label->id()), "", label->text(),
                 [conversations, id = label->id()] { conversations->setLabelFilter(id); })
            .dot(label->dotColor()).check(label->id() == current);
    }
    rows.divider("labelFilterDivider");
    rows.add(QStringLiteral("manageLabelsRow"), "edit", L("Quản lý thẻ phân loại", "Manage labels"),
             [client = m_client] { if (client) client->labels()->setManageOpen(true); });
}

void ShellMenuModel::fillTypeFilter(MenuRows& rows) {
    auto* conversations = m_client->conversationModel();
    for (const TypeChoice& choice : kTypeChoices) {
        const QString type = QString::fromLatin1(choice.type);
        rows.add(QString::fromLatin1(choice.row), choice.icon, L(choice.vi, choice.en), [conversations, type] { conversations->setTypeFilter(type); })
            .check(conversations->typeFilter() == type);
    }
    rows.divider("typeFilterDivider");
    rows.add(QStringLiteral("markAllReadRow"), "check", L("Đánh dấu đã đọc", "Mark as read"), [] { ConfirmActions().markAllRead(); })
        .enabled(conversations->totalUnreadCount() > 0);
}

void ShellMenuModel::fillCloudItem(MenuRows& rows) {
    ZaloClient* client = m_client;
    auto* cloud = client->cloudItems();
    const QStringList targets = cloud->menuTargets();
    const qsizetype count = targets.size();
    const QString docs = client->myCloudId();
    rows.add(QStringLiteral("cloudMenuForward"), "forward",
             count > 1 ? L("Chuyển tiếp %1 tin nhắn", "Forward %1 messages").arg(count) : L("Chuyển tiếp", "Forward"),
             [client, targets] { client->openForwardModalMulti(targets); })
        .enabled(count > 0 && !docs.isEmpty() && client->currentConversationId() == docs);
    if (count == 1) {
        const QString only = targets.constFirst();
        rows.add(QStringLiteral("cloudMenuOpenMessage"), "chat", L("Mở tin nhắn", "Open message"), [this, only] { emit messageRequested(only); });
        if (cloud->selectedCount() == 0)
            rows.add(QStringLiteral("cloudMenuSelect"), "check", L("Chọn nhiều", "Select multiple"), [cloud, only] { cloud->toggleSelected(only); });
    }
    rows.add(QStringLiteral("cloudMenuDelete"), "trash", count > 1 ? L("Xóa %1 mục", "Delete %1 items").arg(count) : L("Xóa", "Delete"),
             [targets] { ConfirmActions().deleteCloudItems(targets); })
        .danger()
        .enabled(count > 0 && !docs.isEmpty());
}

ChatMenuModel::ChatMenuModel(QObject* parent) : ActionMenuModel(parent) {
    if (m_client) follow(m_client.data(), &ZaloClient::currentConversationChanged, &ZaloClient::currentConversationDetailsChanged,
                         &ZaloClient::groupMembersChanged);
}

void ChatMenuModel::fill(MenuRows& rows) {
    if (m_menu == HeaderMore) fillHeaderMore(rows);
    else if (m_menu == ReportReasons) fillReportReasons(rows);
    else if (m_menu == Member) fillMember(rows);
}

void ChatMenuModel::fillHeaderMore(MenuRows& rows) {
    ZaloClient* client = m_client;
    const QString id = client->currentConversationId();
    if (m_searchOverflow) {
        rows.add(QStringLiteral("headerMoreSearch"), "search", L("Tìm kiếm trong tin nhắn", "Search messages"), [this] { emit searchRequested(); });
    }
    const bool canGroup = client->currentConversationCanCreateGroup();
    if (canGroup && m_canAddMembers) {
        rows.add(QStringLiteral("headerMoreAddMembers"), "user_add", L("Thêm thành viên vào nhóm", "Add member to group"),
                 [client, id] { client->ui()->openAddMembers(id); });
    }
    if (client->currentConversationIsGroup()) {
        rows.add(QStringLiteral("headerMoreCopyGroupLink"), "link", L("Sao chép link nhóm", "Copy group link"),
                 [client, id] { client->groupAdmin()->copyLinkFor(id); });
    } else if (canGroup) {
        rows.add(QStringLiteral("headerMoreAddToGroups"), "add_to_group", L("Thêm vào nhóm", "Add to groups"), [this] { emit addToGroupsRequested(); });
    }
    if (client->currentConversationCanShareContact()) {
        rows.add(QStringLiteral("headerMoreShareCard"), "contact_card", L("Chia sẻ danh thiếp", "Share contact card"),
                 [client, id] { client->openShareCard(id, client->currentConversationName()); });
    }
    rows.add(QStringLiteral("headerMoreInfo"), "sidebar_panel", L("Thông tin hội thoại", "Conversation info"),
             [client] { client->ui()->toggleConversationInfo(); });
}

void ChatMenuModel::fillReportReasons(MenuRows& rows) {
    ZaloClient* client = m_client;
    for (const ReportReason& reason : kReportReasons) {
        rows.add(QString::fromLatin1(reason.row), "", L(reason.vi, reason.en),
                 [client, id = m_targetId, code = reason.code] { client->reportAbuse(id, false, code); });
    }
    rows.add(QStringLiteral("reportReasonOther"), "", L("Lý do khác…", "Other reason…"), [this] { emit otherReasonRequested(); });
}

void ChatMenuModel::fillMember(MenuRows& rows) {
    ZaloClient* client = m_client;
    const QString group = m_targetId;
    const QString id = m_memberId;
    const QString name = m_memberName;
    if (client->myGroupRole(group) == QLatin1String("owner")) {
        const bool deputy = m_memberRole == QLatin1String("admin");
        rows.add(QStringLiteral("memberDeputyRow"), deputy ? "shield_off" : "user_check",
                 deputy ? L("Gỡ quyền phó nhóm", "Remove as deputy") : L("Thêm làm phó nhóm", "Make deputy"),
                 [client, group, id, deputy] { client->groupAdmin()->setGroupDeputy(group, id, !deputy); });
        rows.add(QStringLiteral("memberOwnerRow"), "shield", L("Chuyển quyền trưởng nhóm", "Transfer ownership"),
                 [group, id, name] { ConfirmActions().transferGroupOwner(group, id, name); });
    }
    rows.add(QStringLiteral("memberKickRow"), "user_remove", L("Xóa khỏi nhóm", "Remove from group"),
             [group, id, name] { ConfirmActions().removeGroupMember(group, id, name); }).danger();
    rows.add(QStringLiteral("memberBlockRow"), "block", L("Chặn khỏi nhóm", "Block from group"),
             [group, id, name] { ConfirmActions().blockGroupMember(group, id, name); }).danger();
}

}
