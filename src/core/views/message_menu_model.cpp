#include "views/message_menu_model.h"

#include "network/bank_accounts.h"
#include "network/file_transfers.h"
#include "network/link_opener.h"
#include "network/media_saver.h"
#include "network/message_removal.h"
#include "network/message_translator.h"
#include "network/pin_board.h"
#include "network/reminder_board.h"
#include "network/sticker_store.h"
#include "network/voice_transcriber.h"
#include "network/zalo_client.h"
#include "platform/language.h"
#include "platform/ui_state.h"
#include "views/chat_controller_views.h"
#include "views/confirm_actions.h"

namespace Zalos::Core::Views {

using Network::ZaloClient;
using Platform::L;

namespace {

struct MapProvider {
    const char* id;
    const char* title;
    const char* icon;
};

constexpr MapProvider kMapProviders[] = {
    {"google", "Google Maps", "map_google"}, {"apple", "Apple Maps", "map_apple"}, {"osm", "OpenStreetMap", "map_osm"},
    {"here", "HERE WeGo", "map_here"},       {"waze", "Waze", "map_waze"},         {"vietmap", "Vietmap", "map_vietmap"},
};

struct ReminderPreset {
    const char* row;
    const char* id;
    const char* vi;
    const char* en;
};

constexpr ReminderPreset kReminderPresets[] = {
    {"reminderPresetTenMinutesRow", "tenMinutes", "+10 phút", "In 10 minutes"},
    {"reminderPresetOneHourRow", "oneHour", "+1 giờ", "In 1 hour"},
    {"reminderPresetTonightRow", "tonight", "Tối nay 21:00", "Tonight at 21:00"},
    {"reminderPresetTomorrowRow", "tomorrow", "Ngày mai 08:00", "Tomorrow at 08:00"},
};

}

void addMapProviders(MenuRows& rows, const QString& idPrefix, const std::function<void(const QString&)>& open) {
    for (const MapProvider& provider : kMapProviders) {
        const QString id = QString::fromLatin1(provider.id);
        rows.add(idPrefix + id, provider.icon, QString::fromLatin1(provider.title), [open, id] { open(id); });
    }
}

MapPickerMenuModel::MapPickerMenuModel(QObject* parent) : ActionMenuModel(parent) {
    refresh();
}

void MapPickerMenuModel::fill(MenuRows& rows) {
    addMapProviders(rows, QStringLiteral("mapPickItem_"),
                    [links = m_client->links(), lat = m_lat, lng = m_lng, label = m_label, href = m_fallbackHref](const QString& provider) {
                        links->openLocationInMap(provider, lat, lng, label, href);
                    });
}

void PinMenuModel::fill(MenuRows& rows) {
    PinTopicView topic;
    topic.setSource(m_topic);
    const QString id = topic.topicId();
    const QString title = topic.title();
    Network::ZaloClient* client = m_client;
    if (!topic.msgId().isEmpty()) {
        rows.add(QStringLiteral("pinMenuShow"), "open_external", L("Xem trong chat", "Show in chat"),
                 [this, msgId = topic.msgId(), cliMsgId = topic.cliMsgId()] { emit jumpRequested(msgId, cliMsgId); });
    }
    if (!title.isEmpty()) {
        rows.add(QStringLiteral("pinMenuCopy"), "copy", L("Sao chép", "Copy"), [client, id, title] {
            const QString text = client->pins()->detailText(id);
            client->copyText(text.isEmpty() ? title : text);
            client->showNotice(L("Đã sao chép", "Copied"));
        });
    }
    if (m_topicIndex > 0) {
        rows.add(QStringLiteral("pinMenuTop"), "vertical_align_top", L("Đưa lên đầu", "Pin to top"), [client, id] { client->pins()->moveToTop(id); });
    }
    rows.add(QStringLiteral("pinMenuUnpin"), "pin", L("Bỏ ghim", "Unpin"), [client, id] { client->pins()->unpin(id); }).danger();
}

MessageMenuModel::MessageMenuModel(QObject* parent) : ActionMenuModel(parent) {
    if (!m_client) return;
    follow(m_client->translator(), &Network::MessageTranslator::changed, &Network::MessageTranslator::settingsChanged);
    follow(m_client->voiceTranscriber(), &Network::VoiceTranscriber::changed, &Network::VoiceTranscriber::availableChanged);
    follow(m_client->pins(), &Network::PinBoard::pinsChanged);
}

void MessageMenuModel::setMessage(const QVariant& message) {
    if (m_message == message) return;
    m_message = message;
    m_picked.setSource(message);
    m_info.setSource(m_client ? m_client->chatController()->menuInfoFor(m_picked.messageId()) : QVariantMap());
    refresh();
    emit inputsChanged();
}

void MessageMenuModel::fill(MenuRows& rows) {
    if (!m_info.hasMenu()) return;
    addMedia(rows);
    addText(rows);
    addBankAndMap(rows);
    addForwarding(rows);
    addReminder(rows);
    addRemoval(rows);
}

void MessageMenuModel::addMedia(MenuRows& rows) {
    const QString id = m_picked.messageId();
    const QString type = m_picked.messageType();
    const QString url = m_picked.url();
    const QString text = m_picked.text();
    if (ZaloClient::isServerMessageId(id)) {
        rows.add(QStringLiteral("selectMessagesRow"), "check", L("Chọn nhiều tin nhắn", "Select messages"),
                 [this, id] { emit selectionRequested(id); });
    }
    if (const int pack = m_info.stickerPack(); pack > 0 && m_client->composerLockReason().isEmpty()) {
        rows.add(QStringLiteral("menuStickerPackRow"), "sticker", L("Xem bộ sticker", "View sticker pack"),
                 [stickers = m_client->stickers(), pack] { stickers->openPack(pack); });
    }
    if (url.isEmpty()) return;
    const bool image = type == QLatin1String("image");
    const bool file = type == QLatin1String("file");
    const bool video = type == QLatin1String("video");
    if (image) {
        rows.add(QStringLiteral("menuViewPictureRow"), "zoom_in", L("Xem ảnh", "View picture"), [this, id] { emit viewerRequested(id); });
    }
    if (video || (file && Network::FileTransfers::isVideoName(text.isEmpty() ? url : text))) {
        rows.add(QStringLiteral("menuWatchVideoRow"), "play", L("Xem video", "Watch video"), [this, id] { emit viewerRequested(id); });
    }
    if (image) {
        rows.add(QStringLiteral("menuCopyPictureRow"), "copy", L("Sao chép ảnh", "Copy picture"),
                 [saver = m_client->mediaSaver(), url] { saver->copyImage(url); });
        rows.add(QStringLiteral("menuSavePictureRow"), "download", L("Lưu ảnh về máy", "Save picture"),
                 [this, url] { emit saveImageRequested(url); });
    }
}

void MessageMenuModel::addText(MenuRows& rows) {
    ZaloClient* client = m_client;
    const QString id = m_picked.messageId();
    const QString type = m_picked.messageType();
    const QString url = m_picked.url();
    const QString text = m_picked.text();
    if (type == QLatin1String("image") && m_info.albumCount() > 1) {
        rows.add(QStringLiteral("saveAlbumRow"), "download",
                 L("Lưu tất cả %1 ảnh", "Save all %1 pictures").arg(m_info.albumCount()), [client, id] { client->mediaSaver()->saveAlbum(id); });
    }
    if (type == QLatin1String("text") && !text.isEmpty()) {
        rows.add(QStringLiteral("menuQuickMessageRow"), "quick_message", L("Tạo tin nhắn nhanh", "Create quick message"),
                 [this, text] { emit quickMessageRequested(text); });
    }
    const bool file = type == QLatin1String("file");
    if ((file || type == QLatin1String("video")) && !url.isEmpty()) {
        rows.add(QStringLiteral("saveFileAsRow"), "download", L("Lưu thành…", "Save as…"),
                 [this, url, name = file ? text : QString()] { emit saveFileRequested(url, name); });
    }
    if (m_info.canReply()) {
        rows.add(QStringLiteral("menuReplyRow"), "reply", L("Trả lời", "Reply"), [this, client, id] {
            client->setReplyTarget(id);
            emit replyStarted();
        });
    }
    if (m_info.canCopy() && !text.isEmpty()) {
        const QString selection = m_picked.selection();
        rows.add(QStringLiteral("menuCopyRow"), "copy",
                 selection.isEmpty() ? L("Sao chép", "Copy") : L("Sao chép đoạn chọn", "Copy selection"),
                 [client, copied = selection.isEmpty() ? text : selection] { client->copyText(copied); });
    }
    auto* translator = client->translator();
    static const QStringList kTranslatable{QStringLiteral("text"), QStringLiteral("image"), QStringLiteral("video"), QStringLiteral("link")};
    if (translator->enabled() && m_info.canCopy() && !text.isEmpty() && kTranslatable.contains(type)) {
        const bool shown = translator->stateOf(id) == QLatin1String("done");
        rows.add(QStringLiteral("menuTranslateRow"), "translate", shown ? L("Ẩn bản dịch", "Hide translation") : L("Dịch", "Translate"),
                 [translator, id, text, shown] {
                     if (shown) translator->hide(id);
                     else if (translator->mode() == QLatin1String("ask")) ConfirmActions().translateMessage(id, text);
                     else translator->translate(id, text);
                 });
    }
    auto* transcriber = client->voiceTranscriber();
    if (type == QLatin1String("voice") && transcriber->available() && transcriber->acceptsUrl(url)) {
        const bool shown = !transcriber->stateOf(id).isEmpty();
        rows.add(QStringLiteral("menuTranscribeRow"), "format_text",
                 shown ? L("Ẩn văn bản", "Hide text") : L("Chuyển thành văn bản", "Convert to text"), [transcriber, id, url, shown] {
                     if (shown) transcriber->hide(id);
                     else transcriber->transcribe(id, url);
                 });
    }
}

void MessageMenuModel::addBankAndMap(MenuRows& rows) {
    ZaloClient* client = m_client;
    const QString type = m_picked.messageType();
    const QString text = m_picked.text();
    const bool card = type == QLatin1String("bankcard") && (!m_info.bankAccount().isEmpty() || m_info.bankBin() > 0);
    if (card || client->bankAccounts()->hintCount(text) > 0) {
        const QString prefill = card ? client->chatController()->bankPrefill(text, qRound(m_info.bankBin()), m_info.bankName(),
                                                                             m_info.bankAccount(), m_info.bankHolder())
                                     : text;
        rows.add(QStringLiteral("menuSaveBankRow"), "bank",
                 card ? L("Lưu tài khoản ngân hàng", "Save bank account")
                      : L("Lưu tài khoản ngân hàng trong tin nhắn", "Save bank account from message"),
                 [client, prefill] { client->ui()->openBankAccounts(prefill); });
    }
    if (type != QLatin1String("location") || !m_info.hasCoords()) return;
    rows.submenu(QStringLiteral("menuChooseMapRow"), "location", L("Chọn bản đồ", "Choose map"), QStringLiteral("messageMapSubMenu"), 180,
                 [client, lat = m_info.lat(), lng = m_info.lng(), text, url = m_picked.url()](MenuRows& maps) {
                     addMapProviders(maps, QStringLiteral("mapSubItem_"), [client, lat, lng, text, url](const QString& provider) {
                         client->links()->openLocationInMap(provider, lat, lng, text, url);
                     });
                 });
}

void MessageMenuModel::addForwarding(MenuRows& rows) {
    ZaloClient* client = m_client;
    const QString id = m_picked.messageId();
    const QString text = m_picked.text();
    if (m_info.canForward()) {
        rows.add(QStringLiteral("menuForwardRow"), "forward", L("Chuyển tiếp", "Forward"), [client, id, text] { client->openForwardModal(id, text); });
        if (m_picked.messageType() == QLatin1String("image") && m_info.albumCount() > 1) {
            rows.add(QStringLiteral("menuForwardAlbumRow"), "forward",
                     L("Chuyển tiếp tất cả %1 ảnh", "Forward all %1 pictures").arg(m_info.albumCount()),
                     [client, id, text] { client->openForwardAlbum(id, text); });
        }
        const QString docs = client->myCloudId();
        if (!docs.isEmpty() && client->currentConversationId() != docs) {
            rows.add(QStringLiteral("menuSaveToDocsRow"), "my_docs", L("Lưu vào Tài liệu của tôi", "Save to My Documents"),
                     [client, docs, id] { client->forwardMessage(docs, id); });
        }
        if (ZaloClient::isServerMessageId(id)) {
            rows.add(QStringLiteral("menuShareRow"), "share", L("Chia sẻ", "Share"), [client, id, text] { client->openShareModal(id, text); });
        }
    }
    const bool pinned = client->pins()->isPinned(id);
    if (client->currentConversationIsCloud() || (!m_info.canReply() && !pinned)) return;
    rows.add(QStringLiteral("menuPinRow"), "pin", pinned ? L("Bỏ ghim tin nhắn", "Unpin message") : L("Ghim tin nhắn", "Pin message"),
             [client, id, pinned] {
                 if (pinned) client->pins()->unpinMessage(id);
                 else client->pins()->pinMessage(id);
             });
}

void MessageMenuModel::addReminder(MenuRows& rows) {
    if (m_picked.messageType() != QLatin1String("text") || m_picked.text().isEmpty()) return;
    auto* board = m_client->reminderBoard();
    rows.submenu(QStringLiteral("menuRemindRow"), "reminder", L("Nhắc tôi", "Remind me"), QStringLiteral("messageReminderSubMenu"), 180,
                 [board, id = m_picked.messageId()](MenuRows& presets) {
                     for (const ReminderPreset& preset : kReminderPresets) {
                         const QString key = QString::fromLatin1(preset.id);
                         if (key == QLatin1String("tonight") && !board->presetAvailable(key)) continue;
                         presets.add(QString::fromLatin1(preset.row), "", L(preset.vi, preset.en), [board, id, key] { board->remindMessage(id, key); });
                     }
                 });
}

void MessageMenuModel::addRemoval(MenuRows& rows) {
    ZaloClient* client = m_client;
    const QString id = m_picked.messageId();
    if (!ZaloClient::isServerMessageId(id)) return;
    const QString type = m_picked.messageType();
    const bool mine = m_picked.isMine();
    const bool call = type == QLatin1String("call");
    const bool inDocs = client->currentConversationId() == client->myCloudId();
    if (mine && !inDocs && !call && client->removal()->canRecall(id)) {
        rows.add(QStringLiteral("menuRecallRow"), "undo", L("Thu hồi", "Recall"), [client, id] { client->removal()->recallMessage(id); }).danger();
    }
    if (!mine && !call) {
        rows.add(QStringLiteral("menuReportRow"), "flag", L("Báo cáo vi phạm", "Report abuse"),
                 [text = m_picked.text()] { ConfirmActions().reportMessage(text); }).danger();
    }
    if (!mine && client->canModerateCurrent()) {
        rows.add(QStringLiteral("deleteForEveryoneRow"), "trash", L("Xóa với mọi người", "Delete for everyone"),
                 [id] { ConfirmActions().deleteForEveryone(id); }).danger();
    }
    const QString own = type == QLatin1String("file") ? L("Xóa tệp", "Delete file") : L("Xóa tin nhắn", "Delete message");
    rows.add(QStringLiteral("deleteForMeRow"), "trash", inDocs ? own : L("Xóa chỉ ở phía tôi", "Delete for me"),
             [client, id] { client->removal()->deleteMessageForMe(id); }).danger();
}

}
