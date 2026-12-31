#include "views/ui_actions.h"

#include "network/app_preferences.h"
#include "network/zalo_client.h"
#include "platform/app_lock.h"
#include "platform/ui_state.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace Zalos::Core::Views {

namespace {

constexpr double kSliderEpsilon = 1e-9;

struct WelcomeButton {
    int slide;
    int slot;
    const char* icon;
    const char* vi;
    const char* en;
};

constexpr WelcomeButton kWelcomeButtons[] = {
    {0, 0, "bell", "Nhạc chuông cuộc gọi", "Call ringtones"},
    {1, 0, "refresh", "Đồng bộ từ điện thoại", "Sync from your phone"},
    {1, 1, "folder", "Tự lưu media", "Auto-save media"},
    {2, 0, "my_docs", "Mở kho tệp", "Open my files"},
    {2, 1, "download", "Thư mục tải về", "Downloads folder"},
    {3, 0, "chat", "Cài đặt trò chuyện", "Chat settings"},
    {4, 0, "eye", "Bật chống nhìn trộm", "Turn on anti-peeking"},
    {4, 1, "lock", "Khóa Zalos", "Lock Zalos"},
    {4, 2, "shield", "Quyền riêng tư", "Privacy settings"},
    {5, 0, "keyboard", "Xem phím tắt", "Keyboard shortcuts"},
};

const WelcomeButton* welcomeButton(int slide, int slot) {
    const auto* end = std::end(kWelcomeButtons);
    const auto* found = std::find_if(std::begin(kWelcomeButtons), end, [slide, slot](const WelcomeButton& button) {
        return button.slide == slide && button.slot == slot;
    });
    return found == end ? nullptr : found;
}

}

double UiActions::sliderValue(double x, double width, double from, double to, double step, double current) const {
    if (width <= 0 || to <= from) return current;
    double next = from + std::clamp(x / width, 0.0, 1.0) * (to - from);
    if (step > 0) next = std::clamp(from + std::round((next - from) / step) * step, from, to);
    return std::abs(current - next) > kSliderEpsilon ? next : current;
}

QString UiActions::welcomeButtonText(int slide, int slot, bool antiPeeking, bool english) const {
    if (slide == 4 && slot == 0 && antiPeeking)
        return english ? QStringLiteral("Turn off anti-peeking") : QStringLiteral("Tắt chống nhìn trộm");
    const WelcomeButton* button = welcomeButton(slide, slot);
    return button ? QString::fromUtf8(english ? button->en : button->vi) : QString();
}

QString UiActions::welcomeButtonIcon(int slide, int slot) const {
    const WelcomeButton* button = welcomeButton(slide, slot);
    return button ? QString::fromLatin1(button->icon) : QString();
}

void UiActions::runWelcomeButton(int slide, int slot) const {
    Network::ZaloClient* client = Network::ZaloClient::s_instance;
    if (!client) return;
    switch (slide) {
    case 0:
        client->openSettings(QStringLiteral("notifications"));
        return;
    case 1:
        client->openSettings(slot == 0 ? QStringLiteral("data") : QStringLiteral("data:autosave"));
        return;
    case 2:
        if (slot == 0) client->openMyCloud();
        else client->openSettings(QStringLiteral("general"));
        return;
    case 3:
        client->openSettings(QStringLiteral("chat"));
        return;
    case 4:
        if (slot == 0) client->settings()->setAntiPeeking(!client->settings()->antiPeeking());
        else if (slot == 1) client->appLock()->lock();
        else client->openSettings(QStringLiteral("privacy"));
        return;
    case 5:
        client->ui()->setShowShortcutsHelp(true);
        return;
    default:
        return;
    }
}

}
