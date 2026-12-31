#include "views/setting_entry.h"

#include "network/app_preferences.h"
#include "network/server_settings.h"
#include "network/update_controller.h"
#include "network/zalo_client.h"
#include "platform/autostart.h"
#include "platform/render_settings.h"

#include <QMetaMethod>
#include <QMetaProperty>

#include <algorithm>

namespace Zalos::Core::Views {

using Network::ZaloClient;

enum class Source { Preferences, Server, Autostart, Render, Updates, Client };
enum class When { Always, Tray, TrayAutostart, LoggedIn, InAppUpdates };

struct SettingText {
    const char* vi{""};
    const char* en{""};
};

struct SettingOption {
    const char* name{nullptr};
    const char* value{""};
    SettingText label;
    SettingText hint;
    const char* icon{""};
};

struct SettingSpec {
    const char* name;
    Source source;
    const char* property;
    SettingText title;
    SettingText subtitle;
    When when{When::Always};
    const char* serverKey{nullptr};
    int serverOn{1};
    int serverOff{0};
    const char* optionsName{""};
    int optionWidth{110};
    SettingOption options[3]{};
};

namespace {

constexpr SettingSpec kSettings[] = {
    {"languageRow", Source::Client, "appLanguage", {"Ngôn ngữ", "Language"}, {}, When::Always, nullptr, 1, 0, "languageOptions", 100,
     {{"languageOptionVi", "vi", {"Tiếng Việt", "Tiếng Việt"}, {}, ""}, {"languageOptionEn", "en", {"English", "English"}, {}, ""}}},
    {"autostartToggle", Source::Autostart, "enabled", {"Khởi động cùng hệ thống", "Start with the system"}, {}},
    {"startHiddenToggle", Source::Preferences, "startHiddenInTray",
     {"Khởi động ẩn trong khay hệ thống", "Start hidden in the system tray"}, {}, When::TrayAutostart},
    {"closeToTrayToggle", Source::Preferences, "closeToTray",
     {"Đóng cửa sổ thì thu nhỏ vào khay", "Closing the window keeps it in the tray"}, {}, When::Tray},
    {"trayMonochromeToggle", Source::Preferences, "trayMonochrome", {"Biểu tượng khay đơn sắc", "Monochrome tray icon"}, {}, When::Tray},
    {"customWindowFrameRow", Source::Preferences, "customWindowFrame", {"Dùng khung cửa sổ của Zalos", "Use Zalos window frame"}, {}},
    {"hardwareAccelerationToggle", Source::Render, "hardwareAcceleration",
     {"Tăng tốc phần cứng (GPU)", "Hardware acceleration (GPU)"}, {}},

    {"showBusinessButtonRow", Source::Preferences, "showBusinessButton", {"Công cụ zBusiness", "zBusiness tools"},
     {"Lối tắt danh mục sản phẩm và trả lời tự động", "Shortcut to product catalog and auto-reply"}},
    {"showKikiButtonRow", Source::Preferences, "showKikiButton", {"Trợ lý Kiki", "Kiki assistant"},
     {"Nút mở trợ lý Kiki ở cuối thanh điều hướng", "Button to open the Kiki assistant at the bottom of the navigation bar"}},
    {"showLabelFoldersRow", Source::Preferences, "showLabelFolders", {"Thẻ phân loại", "Labels"},
     {"Ghim thẻ phân loại lên thanh điều hướng để lọc nhanh hội thoại", "Pin labels to the navigation bar to filter chats quickly"}},
    {"labelFolderCountRow", Source::Preferences, "labelFolderShowCount",
     {"Hiện số hội thoại trên mỗi thẻ", "Show chat count on each label"}, {}},
    {"labelFolderBadgeRow", Source::Preferences, "labelFolderBadge", {"Hiển thị bên trong thẻ", "Inside each label"}, {}, When::Always,
     nullptr, 1, 0, "labelFolderBadgeOptions", 112,
     {{"folderBadgeInitialsOption", "initials", {"Chữ viết tắt", "Initials"}, {}, ""},
      {"folderBadgeTagOption", "tag", {"Biểu tượng thẻ", "Tag icon"}, {}, "label"},
      {"folderBadgeFolderOption", "folder", {"Biểu tượng ngăn", "Category icon"}, {}, "folder"}}},

    {"convLabelStyleRow", Source::Preferences, "conversationLabelStyle", {"Hiển thị thẻ phân loại", "Show label tags"},
     {"Cách hiển thị thẻ phân loại trong danh sách hội thoại", "How labels appear in the chat list"}, When::Always, nullptr, 1, 0,
     "convLabelOptions", 100,
     {{"convLabelIconOption", "icon", {"Biểu tượng", "Icon"}, {}, ""}, {"convLabelPillOption", "pill", {"Thẻ chữ", "Text tag"}, {}, ""}}},
    {"splitPriorityInboxToggle", Source::Server, "splitPriorityInbox",
     {"Phân loại hộp thư Ưu tiên / Khác", "Split Priority & Other inbox"},
     {"Tách hội thoại ít quan trọng sang mục Khác (đồng bộ với điện thoại)", "Separate lower-priority chats into Other (synced with phone)"},
     When::LoggedIn},
    {"hideStrangersToggle", Source::Preferences, "hideStrangers",
     {"Ẩn người lạ khỏi danh sách chính", "Hide strangers from the main list"},
     {"Ẩn người chưa kết bạn khỏi danh sách chính; vẫn thấy khi tìm kiếm hoặc lọc Người lạ",
      "Keep non-friends out of the main list; still visible in search and Strangers filter"}},
    {"openLastChatToggle", Source::Preferences, "openLastChat",
     {"Mở hội thoại lần cuối khi vào ứng dụng", "Open the last chat when the app starts"},
     {"Vào thẳng hội thoại đang xem lần trước thay vì màn hình chào",
      "Go straight to the chat you had open last instead of the welcome screen"}},
    {"rememberScrollToggle", Source::Preferences, "rememberScrollPosition",
     {"Nhớ vị trí đang đọc khi chuyển hội thoại", "Remember reading position when switching chats"},
     {"Mở lại đúng chỗ đang xem khi quay lại hội thoại, đến khi thoát ứng dụng",
      "Reopen where you left off when you return to a chat, until you quit the app"}},

    {"notifyNewMessageToggle", Source::Preferences, "notifyNewMessage", {"Tin nhắn mới", "New messages"}, {}},
    {"notifyReactionsToggle", Source::Preferences, "notifyReactions",
     {"Cảm xúc với tin nhắn của bạn", "Reactions to your messages"}, {}},
    {"notifyFriendRequestsToggle", Source::Preferences, "notifyFriendRequests", {"Lời mời kết bạn", "Friend requests"}, {}},
    {"notifyWhileOpenToggle", Source::Preferences, "notifyWhileOpen",
     {"Báo tin nhắn cả khi đang mở Zalos", "Notify about messages while Zalos is open"}, {}},
    {"notifySoundToggle", Source::Preferences, "notifySound",
     {"Phát âm thanh khi có thông báo", "Play a sound for notifications"}, {}},

    {"blockTypingToggle", Source::Preferences, "blockTyping", {"Ẩn trạng thái đang soạn tin", "Hide typing status"}, {}},
    {"blockDeliveredToggle", Source::Preferences, "blockDelivered", {"Ẩn trạng thái đã nhận", "Hide delivered status"}, {}},
    {"blockSeenToggle", Source::Preferences, "blockSeen", {"Ẩn trạng thái đã xem", "Hide seen status"}, {}},
    {"antiPeekingToggle", Source::Preferences, "antiPeeking", {"Chống nhìn lén", "Anti-peeking"}, {}},
    {"showOnlineStatusToggle", Source::Server, "showOnlineStatus",
     {"Hiện trạng thái hoạt động", "Show active status"}, {}, When::Always, "show_online_status"},
    {"displaySeenStatusToggle", Source::Server, "displaySeenStatus",
     {"Hiện trạng thái đã xem", "Show seen status"}, {}, When::Always, "display_seen_status"},
    {"receiveStrangerMessageToggle", Source::Server, "receiveStrangerMessage",
     {"Nhận tin nhắn từ người lạ", "Receive messages from strangers"}, {}, When::Always, "receive_message", 1, 2},
    {"acceptStrangerCallToggle", Source::Server, "acceptStrangerCall",
     {"Nhận cuộc gọi từ người lạ", "Accept calls from strangers"}, {}, When::Always, "accept_stranger_call", 3, 2},
    {"displayOnRecommendFriendToggle", Source::Server, "displayOnRecommendFriend",
     {"Hiện tôi trong gợi ý kết bạn", "Show me in friend suggestions"}, {}, When::Always, "display_on_recommend_friend"},
    {"addFriendViaPhoneToggle", Source::Server, "addFriendViaPhone",
     {"Kết bạn qua số điện thoại", "Friend requests by phone number"}, {}, When::Always, "add_friend_via_phone"},
    {"addFriendViaQrToggle", Source::Server, "addFriendViaQr",
     {"Kết bạn qua mã QR", "Friend requests by QR code"}, {}, When::Always, "add_friend_via_qr"},
    {"addFriendViaGroupToggle", Source::Server, "addFriendViaGroup",
     {"Kết bạn qua nhóm chung", "Friend requests by common groups"}, {}, When::Always, "add_friend_via_group"},

    {"messageLayoutRow", Source::Preferences, "ownMessageSide", {"Vị trí tin nhắn", "Message layout"}, {}, When::Always, nullptr, 1, 0,
     "messageLayoutOptions", 110,
     {{"ownSideRightOption", "right", {"Hai bên", "Two sides"}, {}, ""}, {"ownSideLeftOption", "left", {"Một bên", "One side"}, {}, ""}}},
    {"composerToolsRow", Source::Preferences, "composerToolsOnTop", {"Công cụ soạn tin", "Message tools"}, {}, When::Always, nullptr, 1, 0,
     "composerToolsOptions", 110,
     {{"composerToolsButtonOption", "false", {"Nút bên trái", "Left button"}, {}, ""},
      {"composerToolsTopOption", "true", {"Hàng bên trên", "Top row"}, {}, ""}}},
    {"composerPickerRow", Source::Preferences, "composerPickerSplit", {"Biểu tượng, sticker, GIF", "Emoji, stickers, GIFs"}, {}, When::Always,
     nullptr, 1, 0, "composerPickerOptions", 110,
     {{"composerPickerMergedOption", "false", {"Gộp một nút", "One button"}, {}, ""},
      {"composerPickerSplitOption", "true", {"Hiện cả ba", "All three"}, {}, ""}}},
    {"sendKeyRow", Source::Preferences, "sendKey", {"Phím gửi", "Send key"}, {}, When::Always, nullptr, 1, 0, "sendKeyOptions", 110,
     {{"sendKeyEnterOption", "enter", {"Enter", "Enter"},
       {"Enter gửi tin nhắn, Shift+Enter xuống dòng", "Enter sends the message, Shift+Enter starts a new line"}, ""},
      {"sendKeyCtrlEnterOption", "ctrlEnter", {"Ctrl+Enter", "Ctrl+Enter"},
       {"Ctrl+Enter gửi tin nhắn, Enter xuống dòng", "Ctrl+Enter sends the message, Enter starts a new line"}, ""}}},

    {"autoInstallRow", Source::Updates, "autoInstallUpdates",
     {"Tự động tải và cài bản mới", "Download and install updates automatically"},
     {"Tự tải, kiểm tra và cài đặt khi có bản mới", "Automatically download, verify, and install new releases"}, When::InAppUpdates},
};

}

SettingEntry::SettingEntry(QObject* parent) : RowListModel(parent), m_client(ZaloClient::s_instance) {}

QStringList SettingEntry::names() {
    QStringList names;
    for (const SettingSpec& spec : kSettings) names << QString::fromLatin1(spec.name);
    return names;
}

std::span<const Models::RowColumn> SettingEntry::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Row::id>("name"),   Models::column<&Row::value>("value"), Models::column<&Row::label>("label"),
        Models::column<&Row::icon>("icon"), Models::column<&Row::tip>("tip"),
    };
    return kColumns;
}

QObject* SettingEntry::source() const {
    if (!m_spec || !m_client) return nullptr;
    switch (m_spec->source) {
    case Source::Preferences: return m_client->settings();
    case Source::Server: return m_client->serverSettings();
    case Source::Autostart: return m_client->autostart();
    case Source::Render: return m_client->render();
    case Source::Updates: return m_client->updates();
    case Source::Client: return m_client.data();
    }
    return nullptr;
}

void SettingEntry::follow(QObject* object, const char* property) {
    const int index = object ? object->metaObject()->indexOfProperty(property) : -1;
    if (index < 0) return;
    const QMetaMethod notify = object->metaObject()->property(index).notifySignal();
    if (notify.isValid()) connect(object, notify, this, metaObject()->method(metaObject()->indexOfSlot("refresh()")), Qt::UniqueConnection);
}

void SettingEntry::setName(const QString& name) {
    if (m_name == name) return;
    m_name = name;
    const auto* found = std::find_if(std::begin(kSettings), std::end(kSettings), [&name](const SettingSpec& spec) {
        return name == QLatin1String(spec.name);
    });
    m_spec = found == std::end(kSettings) ? nullptr : found;
    if (!m_spec || !m_client) {
        qWarning("SettingEntry: unknown setting %s", qPrintable(name));
        return;
    }
    follow(source(), m_spec->property);
    follow(m_client, "appLanguage");
    if (m_spec->when == When::Tray || m_spec->when == When::TrayAutostart) follow(m_client, "trayAvailable");
    if (m_spec->when == When::TrayAutostart) follow(m_client->autostart(), "enabled");
    if (m_spec->when == When::LoggedIn) follow(m_client, "isLoggedIn");
    if (m_spec->when == When::InAppUpdates) follow(m_client->updates(), "inAppUpdateSupported");
    refresh();
}

bool SettingEntry::available() const {
    switch (m_spec->when) {
    case When::Always: return true;
    case When::Tray: return m_client->trayAvailable();
    case When::TrayAutostart: return m_client->trayAvailable() && m_client->autostart()->enabled();
    case When::LoggedIn: return m_client->isLoggedIn();
    case When::InAppUpdates: return m_client->updates()->inAppUpdateSupported();
    }
    return true;
}

void SettingEntry::refresh() {
    const QObject* object = source();
    if (!object) return;
    const bool english = m_client->appLanguage() == QLatin1String("en");
    const auto text = [english](const SettingText& pair) { return QString::fromUtf8(english ? pair.en : pair.vi); };
    m_title = text(m_spec->title);
    m_subtitle = text(m_spec->subtitle);
    m_value = object->property(m_spec->property).toString();
    m_shown = available();
    QList<Row> rows;
    for (const SettingOption& option : m_spec->options) {
        if (!option.name) break;
        Row row{QString::fromLatin1(option.name), QString::fromLatin1(option.value), text(option.label), QString::fromLatin1(option.icon), {}};
        if (!row.icon.isEmpty()) row.tip = row.label;
        if (row.value == m_value && *option.hint.vi) m_subtitle = text(option.hint);
        rows.append(std::move(row));
    }
    applyRows(m_rows, std::move(rows));
    emit changed();
}

void SettingEntry::setOn(bool on) {
    if (!m_spec || !m_spec->serverKey) {
        setValue(on ? QStringLiteral("true") : QStringLiteral("false"));
        return;
    }
    if (m_client) m_client->serverSettings()->setServerSetting(QString::fromLatin1(m_spec->serverKey), on ? m_spec->serverOn : m_spec->serverOff);
}

void SettingEntry::setValue(const QString& value) {
    QObject* object = source();
    if (!object || value == m_value) return;
    if (!object->setProperty(m_spec->property, value)) qWarning("SettingEntry: %s is read-only", m_spec->property);
}

QString SettingEntry::optionsName() const {
    return m_spec ? QString::fromLatin1(m_spec->optionsName) : QString();
}

int SettingEntry::optionWidth() const {
    return m_spec ? m_spec->optionWidth : 0;
}

}
