#include "network/setting_entry.h"

#include "network/app_preferences.h"
#include "network/message_translator.h"
#include "network/server_settings.h"
#include "network/update_controller.h"
#include "network/zalo_client.h"
#include "platform/autostart.h"
#include "offline/media_archive.h"
#include "platform/app_lock.h"
#include "platform/render_settings.h"
#include "platform/screenshot_key.h"
#include "platform/storage_manager.h"
#include "platform/theme_manager.h"

#include <QMetaMethod>
#include <QMetaProperty>

#include <algorithm>
#include <span>

namespace Zalos::Core::Network {

enum class Source { Preferences, Server, Autostart, Render, Updates, Client, Translator, Theme, Lock, Archive, Storage, ScreenshotKey };
enum class When { Always, Tray, TrayAutostart, LoggedIn, InAppUpdates, ScreenshotKey };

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
    std::span<const SettingOption> options{};
    const char* alsoFollow{nullptr};
};

namespace {

constexpr SettingOption kLanguageOptions[] = {
    {"languageOptionVi", "vi", {"Tiếng Việt", "Tiếng Việt"}, {}, ""}, {"languageOptionEn", "en", {"English", "English"}, {}, ""},
};
constexpr SettingOption kLabelFolderBadgeOptions[] = {
    {"folderBadgeInitialsOption", "initials", {"Chữ viết tắt", "Initials"}, {}, ""},
    {"folderBadgeTagOption", "tag", {"Biểu tượng thẻ", "Tag icon"}, {}, "label"},
    {"folderBadgeFolderOption", "folder", {"Biểu tượng ngăn", "Category icon"}, {}, "folder"},
};
constexpr SettingOption kConvLabelOptions[] = {
    {"convLabelIconOption", "icon", {"Biểu tượng", "Icon"}, {}, ""}, {"convLabelPillOption", "pill", {"Thẻ chữ", "Text tag"}, {}, ""},
};
constexpr SettingOption kMessageLayoutOptions[] = {
    {"ownSideRightOption", "right", {"Hai bên", "Two sides"}, {}, ""}, {"ownSideLeftOption", "left", {"Một bên", "One side"}, {}, ""},
};
constexpr SettingOption kComposerToolsOptions[] = {
    {"composerToolsButtonOption", "false", {"Nút bên trái", "Left button"}, {}, ""},
    {"composerToolsTopOption", "true", {"Hàng bên trên", "Top row"}, {}, ""},
};
constexpr SettingOption kComposerPickerOptions[] = {
    {"composerPickerMergedOption", "false", {"Gộp một nút", "One button"}, {}, ""},
    {"composerPickerSplitOption", "true", {"Hiện cả ba", "All three"}, {}, ""},
};
constexpr SettingOption kSendKeyOptions[] = {
    {"sendKeyEnterOption", "enter", {"Enter", "Enter"},
     {"Enter gửi tin nhắn, Shift+Enter xuống dòng", "Enter sends the message, Shift+Enter starts a new line"}, ""},
    {"sendKeyCtrlEnterOption", "ctrlEnter", {"Ctrl+Enter", "Ctrl+Enter"},
     {"Ctrl+Enter gửi tin nhắn, Enter xuống dòng", "Ctrl+Enter sends the message, Enter starts a new line"}, ""},
};

constexpr SettingOption kBackgroundOptions[] = {
    {"backgroundNoneOption", "none", {"Mặc định", "Default"}, {"Nền trơn theo giao diện", "Plain, follows the theme"}},
    {"backgroundAvatarOption", "avatar", {"Ảnh đại diện", "Avatar"}, {"Mỗi cuộc trò chuyện một ảnh", "One picture per chat"}},
    {"backgroundCustomOption", "custom", {"Ảnh của bạn", "Your image"}, {"Một ảnh cho tất cả", "One picture for all chats"}},
};
constexpr SettingOption kMapOptions[] = {
    {.name = "google", .value = "google", .label = {"Google Maps", "Google Maps"}, .icon = "map_google"},
    {.name = "apple", .value = "apple", .label = {"Apple Maps", "Apple Maps"}, .icon = "map_apple"},
    {.name = "osm", .value = "osm", .label = {"OpenStreetMap", "OpenStreetMap"}, .icon = "map_osm"},
    {.name = "here", .value = "here", .label = {"HERE WeGo", "HERE WeGo"}, .icon = "map_here"},
    {.name = "waze", .value = "waze", .label = {"Waze", "Waze"}, .icon = "map_waze"},
    {.name = "vietmap", .value = "vietmap", .label = {"Vietmap", "Vietmap"}, .icon = "map_vietmap"},
};
constexpr SettingOption kTranslationOptions[] = {
    {.name = "off", .value = "off", .label = {"Không dịch", "Off"},
     .hint = {"Mục Dịch đang ẩn trong menu chuột phải", "Translate is hidden from the right-click menu"}, .icon = "block"},
    {.name = "vi", .value = "vi", .label = {"Tiếng Việt", "Vietnamese"}, .icon = "lang_vi"},
    {.name = "en", .value = "en", .label = {"Tiếng Anh", "English"}, .icon = "lang_en"},
    {.name = "zh-CN", .value = "zh-CN", .label = {"Tiếng Trung (giản thể)", "Chinese (Simplified)"}, .icon = "lang_zh_cn"},
    {.name = "zh-TW", .value = "zh-TW", .label = {"Tiếng Trung (phồn thể)", "Chinese (Traditional)"}, .icon = "lang_zh_tw"},
    {.name = "ja", .value = "ja", .label = {"Tiếng Nhật", "Japanese"}, .icon = "lang_ja"},
    {.name = "ko", .value = "ko", .label = {"Tiếng Hàn", "Korean"}, .icon = "lang_ko"},
    {.name = "th", .value = "th", .label = {"Tiếng Thái", "Thai"}, .icon = "lang_th"},
    {.name = "lo", .value = "lo", .label = {"Tiếng Lào", "Lao"}, .icon = "lang_lo"},
    {.name = "km", .value = "km", .label = {"Tiếng Khmer", "Khmer"}, .icon = "lang_km"},
    {.name = "fr", .value = "fr", .label = {"Tiếng Pháp", "French"}, .icon = "lang_fr"},
    {.name = "de", .value = "de", .label = {"Tiếng Đức", "German"}, .icon = "lang_de"},
    {.name = "ru", .value = "ru", .label = {"Tiếng Nga", "Russian"}, .icon = "lang_ru"},
};
constexpr SettingOption kRenderOptions[] = {
    {"renderOffOption", "off", {"Tắt", "Off"}},
    {"renderOpenGlOption", "opengl", {"OpenGL", "OpenGL"}},
    {"renderVulkanOption", "vulkan", {"Vulkan", "Vulkan"}},
};
constexpr SettingOption kLightOptions[] = {
    {"themeVariantStandard", "0", {"Chuẩn", "Standard"}, {"Màu Zalo Sáng nguyên bản", "The original Zalo Light colors"}},
    {"themeVariantAlternate", "1", {"Dịu mắt", "Soft"},
     {"Nền trắng ngà ấm áp, đỡ chói mắt", "Warm ivory background, gentler on the eyes"}},
    {"themeVariantAtmosphere", "3", {"Ánh màu", "Tinted"},
     {"Pha nhẹ màu nhấn vào nền giao diện", "Lightly tints surfaces with your accent colour"}},
    {"themeVariantHighContrast", "2", {"Tương phản cao", "High contrast"},
     {"Chữ và đường viền đậm hơn, dễ đọc hơn", "Bolder text and borders for readability"}},
};
constexpr SettingOption kDarkOptions[] = {
    {"themeVariantStandard", "0", {"Chuẩn", "Standard"}, {"Màu Zalo Tối nguyên bản", "The original Zalo Dark colors"}},
    {"themeVariantAlternate", "1", {"Siêu tối", "Pitch black"},
     {"Nền đen tuyệt đối, dịu mắt ban đêm", "True black background for night use"}},
    {"themeVariantMidnight", "3", {"Xanh đêm", "Midnight Blue"},
     {"Nền xanh đêm dịu mắt khi dùng ban đêm", "Deep midnight blue, easy on the eyes at night"}},
    {"themeVariantHighContrast", "2", {"Tương phản cao", "High contrast"},
     {"Chữ và đường viền đậm hơn, dễ đọc hơn", "Bolder text and borders for readability"}},
};
constexpr SettingOption kAutoLockOptions[] = {
    {"off", "0", {"Tắt", "Off"}},         {"1", "1", {"1 phút", "1 minute"}}, {"5", "5", {"5 phút", "5 minutes"}},
    {"15", "15", {"15 phút", "15 minutes"}}, {"60", "60", {"1 giờ", "1 hour"}},
};
constexpr SettingOption kAutoSaveLimitOptions[] = {
    {"10", "10", {"10 MB", "10 MB"}},    {"25", "25", {"25 MB", "25 MB"}},    {"50", "50", {"50 MB", "50 MB"}},
    {"100", "100", {"100 MB", "100 MB"}}, {"250", "250", {"250 MB", "250 MB"}}, {"500", "500", {"500 MB", "500 MB"}},
    {"0", "0", {"Không giới hạn", "Unlimited"}},
};
constexpr SettingOption kCacheAgeOptions[] = {
    {"7", "7", {"7 ngày", "7 days"}}, {"31", "31", {"1 tháng", "1 month"}},
    {"90", "90", {"3 tháng", "3 months"}}, {"365", "365", {"1 năm", "1 year"}},
};
constexpr SettingOption kCacheLimitOptions[] = {
    {"100", "100", {"100 MB", "100 MB"}}, {"300", "300", {"300 MB", "300 MB"}}, {"500", "500", {"500 MB", "500 MB"}},
    {"1000", "1000", {"1 GB", "1 GB"}},   {"2000", "2000", {"2 GB", "2 GB"}},
};
constexpr SettingOption kUpdateOptions[] = {
    {"0", "0", {"Tắt", "Off"}}, {"1", "1", {"Mỗi lần mở Zalos", "Every launch"}},
    {"24", "24", {"Hằng ngày", "Daily"}}, {"168", "168", {"Hằng tuần", "Weekly"}},
};

constexpr SettingSpec kSettings[] = {
    {"languageRow", Source::Client, "appLanguage", {"Ngôn ngữ", "Language"}, {}, When::Always, nullptr, 1, 0, "languageOptions", 100, kLanguageOptions},
    {"autostartToggle", Source::Autostart, "enabled", {"Khởi động cùng hệ thống", "Start with the system"}, {}},
    {"startHiddenToggle", Source::Preferences, "startHiddenInTray",
     {"Khởi động ẩn trong khay hệ thống", "Start hidden in the system tray"}, {}, When::TrayAutostart},
    {"closeToTrayToggle", Source::Preferences, "closeToTray",
     {"Đóng cửa sổ thì thu nhỏ vào khay", "Closing the window keeps it in the tray"}, {}, When::Tray},
    {"trayMonochromeToggle", Source::Preferences, "trayMonochrome", {"Biểu tượng khay đơn sắc", "Monochrome tray icon"}, {}, When::Tray},
    {"screenshotKeyToggle", Source::ScreenshotKey, "enabled",
     {"Phím chụp màn hình ở mọi ứng dụng", "Screenshot shortcut in every app"}, {}, When::ScreenshotKey},
    {"customWindowFrameRow", Source::Preferences, "customWindowFrame", {"Dùng khung cửa sổ của Zalos", "Use Zalos window frame"}, {}},

    {"showBusinessButtonRow", Source::Preferences, "showBusinessButton", {"Công cụ zBusiness", "zBusiness tools"},
     {"Lối tắt danh mục sản phẩm và trả lời tự động", "Shortcut to product catalog and auto-reply"}},
    {"showKikiButtonRow", Source::Preferences, "showKikiButton", {"Trợ lý Kiki", "Kiki assistant"},
     {"Nút mở trợ lý Kiki ở cuối thanh điều hướng", "Button to open the Kiki assistant at the bottom of the navigation bar"}},
    {"showLabelFoldersRow", Source::Preferences, "showLabelFolders", {"Thẻ phân loại", "Labels"},
     {"Ghim thẻ phân loại lên thanh điều hướng để lọc nhanh hội thoại", "Pin labels to the navigation bar to filter chats quickly"}},
    {"labelFolderCountRow", Source::Preferences, "labelFolderShowCount",
     {"Hiện số hội thoại trên mỗi thẻ", "Show chat count on each label"}, {}},
    {"labelFolderBadgeRow", Source::Preferences, "labelFolderBadge", {"Hiển thị bên trong thẻ", "Inside each label"}, {}, When::Always,
     nullptr, 1, 0, "labelFolderBadgeOptions", 112, kLabelFolderBadgeOptions},

    {"convLabelStyleRow", Source::Preferences, "conversationLabelStyle", {"Hiển thị thẻ phân loại", "Show label tags"},
     {"Cách hiển thị thẻ phân loại trong danh sách hội thoại", "How labels appear in the chat list"}, When::Always, nullptr, 1, 0,
     "convLabelOptions", 100, kConvLabelOptions},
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
     "messageLayoutOptions", 110, kMessageLayoutOptions},
    {"composerToolsRow", Source::Preferences, "composerToolsOnTop", {"Công cụ soạn tin", "Message tools"}, {}, When::Always, nullptr, 1, 0,
     "composerToolsOptions", 110, kComposerToolsOptions},
    {"composerPickerRow", Source::Preferences, "composerPickerSplit", {"Biểu tượng, sticker, GIF", "Emoji, stickers, GIFs"}, {}, When::Always,
     nullptr, 1, 0, "composerPickerOptions", 110, kComposerPickerOptions},
    {"sendKeyRow", Source::Preferences, "sendKey", {"Phím gửi", "Send key"}, {}, When::Always, nullptr, 1, 0, "sendKeyOptions", 110, kSendKeyOptions},

    {"autoInstallRow", Source::Updates, "autoInstallUpdates",
     {"Tự động tải và cài bản mới", "Download and install updates automatically"},
     {"Tự tải, kiểm tra và cài đặt khi có bản mới", "Automatically download, verify, and install new releases"}, When::InAppUpdates},
    {"chatBackgroundRow", Source::Preferences, "chatBackgroundMode", {"Hình nền", "Background"}, {}, When::Always, nullptr, 1, 0,
     "backgroundOptions", 110, kBackgroundOptions, "chatBackgroundImage"},
    {"mapProviderRow", Source::Preferences, "mapProvider", {"Bản đồ mặc định", "Default map"},
     {"Dịch vụ mở khi nhấn vào tin nhắn vị trí", "Service opened when clicking a shared location"}, When::Always, nullptr, 1, 0,
     "mapProviderCombo", 160, kMapOptions},
    {"translationRow", Source::Translator, "choice", {"Dịch tin nhắn", "Translate messages"},
     {"Nhấn chuột phải để dịch mọi ngôn ngữ sang %1", "Right-click a message to translate any language to %1"}, When::Always, nullptr, 1, 0,
     "translationCombo", 180, kTranslationOptions},
    {"renderBackendRow", Source::Render, "graphicsMode", {"Tăng tốc phần cứng (GPU)", "Hardware acceleration (GPU)"}, {}, When::Always, nullptr, 1, 0,
     "renderBackendOptions", 86, kRenderOptions, "vulkanSupport"},
    {"themeLightRow", Source::Theme, "lightVariant", {"Kiểu Zalo Sáng", "Zalo Light style"}, {}, When::Always, nullptr, 1, 0,
     "themeVariantOptions", 110, kLightOptions},
    {"themeDarkRow", Source::Theme, "darkVariant", {"Kiểu Zalo Tối", "Zalo Dark style"}, {}, When::Always, nullptr, 1, 0,
     "themeVariantOptions", 110, kDarkOptions},
    {"autoLockRow", Source::Lock, "autoLockMinutes", {"Tự khóa khi không dùng", "Auto-lock when idle"}, {}, When::Always, nullptr, 1, 0,
     "autoLockCombo", 160, kAutoLockOptions},
    {"autoSavePhotosTile", Source::Archive, "autoSavePhotos", {"Ảnh", "Photos"}, {"Mọi dung lượng", "Any size"}},
    {"autoSaveVideosTile", Source::Archive, "autoSaveVideos", {"Video", "Videos"}, {"Tối đa %1 MB", "Up to %1 MB"}},
    {"autoSaveFilesTile", Source::Archive, "autoSaveFiles", {"Tệp", "Files"}, {"Tối đa %1 MB", "Up to %1 MB"}},
    {"autoSaveVoiceTile", Source::Archive, "autoSaveVoice", {"Tin thoại", "Voice"}, {"Mọi dung lượng", "Any size"}},
    {"autoSaveLimitRow", Source::Archive, "maxAutoSaveMb", {"Giới hạn mỗi video, tệp", "Limit per video or file"},
     {"Lớn hơn mức này sẽ không tự lưu", "Anything larger is not auto-saved"}, When::Always, nullptr, 1, 0,
     "autoSaveLimitCombo", 160, kAutoSaveLimitOptions},
    {"cacheAgeRow", Source::Storage, "maxAgeDays", {"Tự dọn sau", "Auto-clear after"},
     {"Ảnh đại diện, video tạm cũ hơn mức này sẽ được dọn", "Clears avatars and temporary videos older than this"}, When::Always, nullptr, 1, 0,
     "cacheAgeCombo", 160, kCacheAgeOptions},
    {"cacheLimitRow", Source::Storage, "avatarLimitMb", {"Giới hạn mỗi loại", "Limit per kind"},
     {"Ảnh đại diện hoặc video tạm vượt mức này sẽ bớt mục cũ nhất", "The oldest avatars or temporary videos are cleared first"},
     When::Always, nullptr, 1, 0, "cacheLimitCombo", 160, kCacheLimitOptions},
    {"updateCheckRow", Source::Updates, "updateCheckHours", {"Tự động kiểm tra cập nhật", "Check for updates automatically"}, {}, When::Always,
     nullptr, 1, 0, "updateCheckCombo", 160, kUpdateOptions},
};

QString vulkanBlockedReason(const Platform::RenderSettings& render, bool english) {
    const auto text = [english](const char* vi, const char* en) { return QString::fromUtf8(english ? en : vi); };
    if (render.vulkanSupport() == 1) return {};
    if (render.vulkanSupport() == 0) return text("Đang kiểm tra Vulkan…", "Checking for Vulkan…");
    switch (render.vulkanIssue()) {
    case 1:
        return text("Máy thiếu thư viện Vulkan (libvulkan.so.1), hãy cài gói vulkan-loader hoặc libvulkan1 rồi mở lại Cài đặt",
                    "The Vulkan library (libvulkan.so.1) is missing; install vulkan-loader or libvulkan1, then reopen Settings");
    case 2:
        return text("Máy thiếu driver Vulkan cho card đồ họa, hãy cài driver (ví dụ gói mesa-vulkan-drivers) rồi mở lại Cài đặt",
                    "The Vulkan driver for your graphics card is missing; install it (for example mesa-vulkan-drivers), then reopen Settings");
    case 3: return text("Card đồ họa của máy không hỗ trợ Vulkan", "Your graphics card doesn't support Vulkan");
    case 5: return text("Bản Zalos này không hỗ trợ Vulkan", "This build of Zalos doesn't support Vulkan");
    default:
        return text("Không kiểm tra được Vulkan trên máy này, hãy mở lại Cài đặt để thử lại",
                    "Couldn't check for Vulkan on this computer; reopen Settings to try again");
    }
}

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
        Models::column<&Row::icon>("icon"), Models::column<&Row::tip>("tip"),     Models::column<&Row::available>("available"),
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
    case Source::Translator: return m_client->translator();
    case Source::Theme: return Platform::ThemeManager::s_instance;
    case Source::Lock: return m_client->appLock();
    case Source::Archive: return m_client->mediaArchive();
    case Source::Storage: return m_client->storage();
    case Source::ScreenshotKey: return m_client->screenshotKey();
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
    if (m_spec->alsoFollow) follow(source(), m_spec->alsoFollow);
    follow(m_client, "appLanguage");
    if (m_spec->when == When::Tray || m_spec->when == When::TrayAutostart) follow(m_client, "trayAvailable");
    if (m_spec->when == When::TrayAutostart) follow(m_client->autostart(), "enabled");
    if (m_spec->when == When::LoggedIn) follow(m_client, "isLoggedIn");
    if (m_spec->when == When::InAppUpdates) follow(m_client->updates(), "inAppUpdateSupported");
    refresh();
    if (m_spec->source == Source::ScreenshotKey) m_client->screenshotKey()->probe();
}

bool SettingEntry::available() const {
    switch (m_spec->when) {
    case When::Always: return true;
    case When::Tray: return m_client->trayAvailable();
    case When::TrayAutostart: return m_client->trayAvailable() && m_client->autostart()->enabled();
    case When::LoggedIn: return m_client->isLoggedIn();
    case When::InAppUpdates: return m_client->updates()->inAppUpdateSupported();
    case When::ScreenshotKey: return m_client->screenshotKey()->available() || m_client->screenshotKey()->enabled();
    }
    return true;
}

QString SettingEntry::subtitleNow(bool english) const {
    const auto text = [english](const SettingText& pair) { return QString::fromUtf8(english ? pair.en : pair.vi); };
    for (const SettingOption& option : m_spec->options) {
        if (m_value == QLatin1String(option.value) && *option.hint.vi) return text(option.hint);
    }
    if (m_spec->source == Source::ScreenshotKey) return m_client->screenshotKey()->hint();
    if (m_spec->source == Source::Render) {
        return m_client->render()->accelerationFailed()
                   ? text({"Đã tự tắt vì gặp lỗi ở lần mở trước, có thể bật lại để thử",
                           "Turned off after failing last launch, turn it on to retry"})
                   : QString();
    }
    if (m_spec->source == Source::Translator) return text(m_spec->subtitle).arg(m_client->translator()->languageName(m_value, english));
    if (m_spec->source != Source::Archive || !m_spec->options.empty()) return text(m_spec->subtitle);
    if (!on()) return text({"Không tự lưu", "Not saved"});
    const QString limit = text(m_spec->subtitle);
    const int megabytes = m_client->mediaArchive()->maxAutoSaveMb();
    if (!limit.contains(QLatin1String("%1"))) return limit;
    return megabytes > 0 ? limit.arg(megabytes) : text({"Mọi dung lượng", "Any size"});
}

QString SettingEntry::blockedReason(const QString& value, bool english) const {
    if (m_spec->source != Source::Render || value != QLatin1String("vulkan")) return {};
    return vulkanBlockedReason(*m_client->render(), english);
}

void SettingEntry::refresh() {
    const QObject* object = source();
    if (!object) return;
    const bool english = m_client->appLanguage() == QLatin1String("en");
    const auto text = [english](const SettingText& pair) { return QString::fromUtf8(english ? pair.en : pair.vi); };
    m_title = text(m_spec->title);
    m_value = object->property(m_spec->property).toString();
    m_subtitle = subtitleNow(english);
    m_shown = available();
    QList<Row> rows;
    rows.reserve(qsizetype(m_spec->options.size()));
    for (const SettingOption& option : m_spec->options) {
        Row row{QString::fromLatin1(option.name), QString::fromLatin1(option.value), text(option.label), QString::fromLatin1(option.icon), {}, true};
        row.tip = row.icon.isEmpty() ? blockedReason(row.value, english) : row.label;
        row.available = !row.icon.isEmpty() || row.tip.isEmpty();
        rows.append(std::move(row));
    }
    if (m_spec->options.data() == std::data(kBackgroundOptions) && m_client->settings()->chatBackgroundImage().isEmpty())
        rows.last().label = text({"Chọn ảnh…", "Choose…"});
    applyRows(m_rows, std::move(rows));
    emit changed();
}

int SettingEntry::currentIndex() const {
    const auto found = std::find_if(m_rows.cbegin(), m_rows.cend(), [this](const Row& row) { return row.value == m_value; });
    return found == m_rows.cend() ? 0 : int(found - m_rows.cbegin());
}

void SettingEntry::choose(int row) {
    if (row >= 0 && row < m_rows.size()) setValue(m_rows.at(row).value);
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
