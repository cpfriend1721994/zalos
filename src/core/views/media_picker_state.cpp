#include "views/media_picker_state.h"

#include "network/gif_library.h"
#include "network/sticker_store.h"
#include "network/zalo_client.h"
#include "platform/language.h"

namespace Zalos::Core::Views {

using Network::GifLibrary;
using Network::StickerStore;
using Network::ZaloClient;
using Platform::L;

MediaPickerState::MediaPickerState(QObject* parent) : QObject(parent), m_client(ZaloClient::s_instance) {
    const auto* language = &Platform::Language::instance();
    connect(language, &Platform::Language::changed, this, &MediaPickerState::stickersChanged);
    connect(language, &Platform::Language::changed, this, &MediaPickerState::gifsChanged);
    if (!m_client) return;
    connect(m_client, &ZaloClient::loginStateChanged, this, &MediaPickerState::stickersChanged);
    connect(m_client, &ZaloClient::loginStateChanged, this, &MediaPickerState::gifsChanged);
    const StickerStore* stickers = m_client->stickers();
    for (const auto change : {&StickerStore::packChanged, &StickerStore::loadingChanged, &StickerStore::helloStickersChanged}) {
        connect(stickers, change, this, &MediaPickerState::stickersChanged);
    }
    connect(m_client->gifs(), &GifLibrary::resultsChanged, this, &MediaPickerState::gifsChanged);
}

bool MediaPickerState::nothingPicked() const {
    if (!m_client) return false;
    const StickerStore* stickers = m_client->stickers();
    return stickers->searchQuery().isEmpty() && stickers->currentCategory() == StickerStore::kRecentId && stickers->stickers().isEmpty();
}

bool MediaPickerState::showingHello() const {
    return nothingPicked() && !m_client->stickers()->helloStickers().isEmpty();
}

void MediaPickerState::loadHello() const {
    if (nothingPicked()) m_client->stickers()->loadHelloStickers();
}

QString MediaPickerState::stickerHeader() const {
    if (!m_client) return {};
    if (!m_client->stickers()->searchQuery().isEmpty()) return L("Kết quả tìm kiếm", "Search results");
    return showingHello() ? L("Gợi ý", "Suggested") : m_client->stickers()->currentCategoryName();
}

QString MediaPickerState::stickerEmpty() const {
    if (!m_client || m_client->stickers()->loading()) return {};
    if (!m_client->isLoggedIn()) return L("Cần kết nối tới Zalo để dùng sticker.", "Connect to Zalo to use stickers.");
    const StickerStore* stickers = m_client->stickers();
    if (const QString problem = stickers->packProblem(); !problem.isEmpty()) return problem;
    if (!stickers->searchQuery().isEmpty()) return L("Không tìm thấy sticker phù hợp.", "No matching stickers.");
    if (stickers->categories().isEmpty()) return L("Nhập từ khóa rồi nhấn Enter để tìm sticker.", "Type a keyword and press Enter.");
    return L("Bộ sticker này chưa có gì.", "This pack is empty.");
}

QString MediaPickerState::packText() const {
    return m_client && m_client->stickers()->packSaved() ? L("Đã lưu", "Saved") : L("+ Lưu bộ", "+ Save");
}

QString MediaPickerState::packTip() const {
    return m_client && m_client->stickers()->packSaved() ? L("Gỡ khỏi sticker cá nhân", "Remove from personal stickers")
                                                         : L("Lưu vào sticker cá nhân", "Save to personal stickers");
}

QString MediaPickerState::gifEmpty() const {
    if (!m_client || m_client->gifs()->loading()) return {};
    return m_client->isLoggedIn() ? L("Không tìm thấy ảnh GIF phù hợp.", "No matching GIFs.")
                                  : L("Cần kết nối tới Zalo để dùng ảnh GIF.", "Connect to Zalo to use GIFs.");
}

}
