#include "views/welcome_slides.h"

#include "network/zalo_client.h"
#include "platform/language.h"
#include "platform/shortcut_map.h"
#include "views/settings_views.h"

#include <iterator>

namespace Zalos::Core::Views {

using Platform::PhrasePair;

namespace {

struct Slide {
    PhrasePair title;
    PhrasePair text;
    const char* shortcuts[3]{};
    PhrasePair label{"", ""};
    PhrasePair action{"", ""};
    const char* art{nullptr};
    const char* moreArt{nullptr};
};

constexpr Slide kSlides[] = {
    {.title = {"Gọi thoại và video trực tiếp", "Direct voice and video calls"},
     .text = {"Gọi thoại, gọi video 1-1 và chia sẻ màn hình ngay trên máy tính; gọi video nhóm có lưới thành viên và chia sẻ màn hình",
              "Voice calls, 1-on-1 video calls and screen sharing right from your desktop; group video calls with a member grid and screen sharing"},
     .label = {"Cuộc gọi HD", "HD Calls"},
     .action = {"Gọi ngay", "Call now"}},
    {.title = {"Đồng bộ cùng điện thoại", "In sync with your phone"},
     .text = {"Tin nhắn mới, trạng thái đã đọc, ghim và thẻ phân loại luôn khớp với điện thoại. Tin nhắn cũ có thể chuyển sang máy tính trong Cài đặt › Dữ liệu",
              "New messages, read status, pins and labels stay in step with your phone. Older history can be moved over in Settings › Data"}},
    {.title = {"Gửi file nhanh chóng", "Send files fast"},
     .text = {"Chia sẻ tập tin, tài liệu dung lượng lên đến 1 GB — kéo thả vào khung chat để đính kèm nhanh",
              "Share files and documents up to 1 GB — drag them into the chat to attach quickly"}},
    {.title = {"Nhắn tin nhiều hơn, soạn thảo ít hơn", "Message more, type less"},
     .text = {"Lưu các tin nhắn thường dùng, rồi gõ / trong ô nhập để gửi lại chỉ trong một chạm",
              "Save the messages you send often, then type / in the composer to send one in a tap"},
     .label = {"⚡ Gửi tức thì", "⚡ Instant send"}},
    {.title = {"Riêng tư theo cách của bạn", "Privacy your way"},
     .text = {"Bấm %1 để chống nhìn trộm, đặt mã khóa cho Zalos và ẩn trò chuyện bằng mã PIN",
              "Press %1 for anti-peeking, lock Zalos with a passcode and hide chats behind a PIN"},
     .shortcuts = {"privacy.antiPeeking"}},
    {.title = {"Thao tác nhanh bằng bàn phím", "Faster with the keyboard"},
     .text = {"%1 để tìm kiếm, %2 để sang hội thoại tiếp theo, %3 để xem mọi phím tắt",
              "%1 to search, %2 for the next chat, %3 for every shortcut"},
     .shortcuts = {"chat.search", "chat.next", "app.shortcuts"},
     .art = "chat.search"},
    {.title = {"Tìm đúng tin nhắn trong vài giây", "Find the right message in seconds"},
     .text = {"%1 mở tìm kiếm. Gõ from: để lọc theo người gửi, in: theo hội thoại, has:image để chỉ xem ảnh, after: và before: để lọc theo ngày (dạng năm-tháng-ngày)",
              "%1 opens search. Type from: for a sender, in: for a chat, has:image to see only photos, after: and before: for dates (year-month-day)"},
     .shortcuts = {"chat.search"}},
    {.title = {"Trả lời tin nhắn chỉ bằng phím", "Reply to messages with keys only"},
     .text = {"%1 và %2 chuyển giữa các tin nhắn để chọn tin cần trả lời, rồi soạn trả lời ngay trong ô nhập",
              "%1 and %2 move between messages to pick the one to reply to, then type your reply in the composer"},
     .shortcuts = {"composer.replyPrevious", "composer.replyNext"},
     .art = "composer.replyPrevious",
     .moreArt = "composer.replyNext"},
    {.title = {"Hẹn giờ gửi tin nhắn", "Schedule a message"},
     .text = {"Mở menu soạn tin, chọn Hẹn giờ gửi tin nhắn để tin được gửi đúng giờ đã đặt. Xem và hủy tin đã hẹn ngay trong hội thoại",
              "Open the composer menu and choose Schedule message to send it at the time you set. See and cancel scheduled messages right in the chat"},
     .label = {"Hẹn giờ", "Schedule"}},
    {.title = {"Chụp màn hình ngay trong Zalos", "Capture the screen right in Zalos"},
     .text = {"%1 chụp vùng màn hình, %2 chụp cửa sổ Zalos. Làm mờ hoặc cắt ảnh trước khi lưu hoặc gửi",
              "%1 captures a region of the screen, %2 captures the Zalos window. Blur or crop the picture before you save or send it"},
     .shortcuts = {"app.screenshot", "app.screenshotWindow"},
     .art = "app.screenshot"},
    {.title = {"Mở nhanh hội thoại đã ghim", "Open pinned chats instantly"},
     .text = {"%1 đến %2 mở ngay hội thoại ghim thứ 1 đến thứ 5 mà không cần tìm trong danh sách",
              "%1 to %2 open pinned chats 1 to 5 straight away, without searching the list"},
     .shortcuts = {"chat.pinned1", "chat.pinned5"},
     .art = "chat.pinned1"},
    {.title = {"Nhắc việc ngay trong hội thoại", "Set reminders inside a chat"},
     .text = {"Mở thông tin hội thoại, chọn Nhắc hẹn để tạo nhắc việc có giờ và lặp lại; xem lại hoặc xóa khi cần",
              "Open the chat info, choose Reminders to add a timed reminder with optional repeats; review or delete it when needed"},
     .label = {"Nhắc hẹn", "Reminders"}},
    {.title = {"Tin nhắn tự biến mất", "Messages that disappear on their own"},
     .text = {"Trong thông tin hội thoại, bật Tin nhắn tự xóa để tin nhắn tự biến mất sau khoảng thời gian bạn chọn",
              "In the chat info, turn on Disappearing messages so messages vanish after the time you choose"},
     .label = {"Tự xóa", "Disappearing"}},
    {.title = {"Cuộn nhanh bằng nút giữa chuột", "Autoscroll with the middle button"},
     .text = {"Nhấn giữa chuột trong khung tin nhắn để bắt đầu cuộn; kéo lên hoặc xuống để cuộn nhanh hơn, thả nút để dừng hoặc nhấn Esc",
              "Press the middle button in the message list to start autoscrolling; drag up or down to scroll faster, release to stop or press Esc"}},
};

constexpr int kSlideCount = int(std::size(kSlides));

QString shortcutText(const char* command) {
    const auto* client = Network::ZaloClient::s_instance;
    return command && client ? client->shortcuts()->primaryText(QString::fromLatin1(command)) : QString();
}

QStringList shortcutChips(const char* command) {
    const QString keys = shortcutText(command);
    return keys.isEmpty() ? QStringList() : ShortcutLayout::chipsFor(keys);
}

}

WelcomeSlides::WelcomeSlides(QObject* parent) : QObject(parent) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &WelcomeSlides::changed);
}

void WelcomeSlides::setIndex(int index) {
    const int next = qBound(0, index, kSlideCount - 1);
    if (m_index == next) return;
    m_index = next;
    emit changed();
}

int WelcomeSlides::count() const { return kSlideCount; }

int WelcomeSlides::stepFrom(int index, int step) const { return (index + step + kSlideCount) % kSlideCount; }

QString WelcomeSlides::title() const { return kSlides[m_index].title.now(); }

QString WelcomeSlides::text() const {
    QString out = kSlides[m_index].text.now();
    for (const char* command : kSlides[m_index].shortcuts) {
        if (!command) break;
        const QString keys = shortcutText(command);
        out = out.arg(keys.isEmpty() ? QStringLiteral("—") : keys);
    }
    return out;
}

QString WelcomeSlides::label() const { return kSlides[m_index].label.now(); }

QString WelcomeSlides::actionLabel() const { return kSlides[m_index].action.now(); }

QStringList WelcomeSlides::keys() const { return shortcutChips(kSlides[m_index].art); }

QStringList WelcomeSlides::moreKeys() const { return shortcutChips(kSlides[m_index].moreArt); }

}
