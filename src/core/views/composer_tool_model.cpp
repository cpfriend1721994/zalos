#include "views/composer_tool_model.h"

#include "media/voice_recorder.h"
#include "network/voice_dictation.h"
#include "platform/shortcut_map.h"
#include "platform/ui_state.h"

namespace Zalos::Core::Views {

namespace {

enum class Scope { Always, Conversation, Group };

struct ToolSpec {
    const char* id;
    const char* icon;
    Scope scope{Scope::Always};
    bool pinned{false};
    const char* titleVi;
    const char* titleEn;
    const char* tipVi{nullptr};
    const char* tipEn{nullptr};
};

constexpr ToolSpec kTools[] = {
    {.id = "Image", .icon = "image", .pinned = true, .titleVi = "Gửi ảnh", .titleEn = "Send image", .tipVi = "Gửi hình ảnh", .tipEn = "Send image"},
    {.id = "File", .icon = "clip", .pinned = true, .titleVi = "Gửi tệp", .titleEn = "Send file", .tipVi = "Đính kèm tệp tin", .tipEn = "Attach file"},
    {.id = "Folder", .icon = "folder", .titleVi = "Gửi thư mục", .titleEn = "Send folder"},
    {.id = "Contact", .icon = "contact_card", .scope = Scope::Conversation, .titleVi = "Gửi danh thiếp", .titleEn = "Send a contact card"},
    {.id = "Bank", .icon = "bank", .scope = Scope::Conversation, .titleVi = "Gửi thông tin chuyển khoản", .titleEn = "Send bank transfer details"},
    {.id = "Doodle", .icon = "edit", .pinned = true, .titleVi = "Vẽ hình", .titleEn = "Draw"},
    {.id = "Poll", .icon = "poll", .scope = Scope::Group, .titleVi = "Tạo cuộc bình chọn", .titleEn = "Create poll"},
    {.id = "Note", .icon = "file", .scope = Scope::Group, .titleVi = "Tạo ghi chú", .titleEn = "Create note"},
    {.id = "Urgency", .icon = "priority_high", .titleVi = "Đánh dấu tin Quan trọng", .titleEn = "Mark as Important",
     .tipVi = "Đánh dấu tin Quan trọng / Khẩn cấp", .tipEn = "Mark as Important / Urgent"},
    {.id = "Reminder", .icon = "reminder", .titleVi = "Hẹn giờ gửi tin nhắn", .titleEn = "Schedule message"},
    {.id = "QuickMessage", .icon = "quick_message", .titleVi = "Tin nhắn nhanh", .titleEn = "Quick message"},
    {.id = "Voice", .icon = "mic", .pinned = true, .titleVi = "Ghi âm", .titleEn = "Record voice"},
    {.id = "Format", .icon = "format_text", .titleVi = "Định dạng tin nhắn", .titleEn = "Format message"},
};

}

ComposerToolModel::ComposerToolModel(QObject* parent) : RowListModel(parent), m_client(Network::ZaloClient::s_instance) {
    if (m_client) {
        using Network::ZaloClient;
        connect(m_client, &ZaloClient::currentConversationChanged, this, &ComposerToolModel::refresh);
        connect(m_client, &ZaloClient::currentConversationDetailsChanged, this, &ComposerToolModel::refresh);
        connect(m_client, &ZaloClient::composerUrgencyChanged, this, &ComposerToolModel::refresh);
        connect(m_client->dictation(), &Network::VoiceDictation::changed, this, &ComposerToolModel::refresh);
        connect(m_client->voiceRecorder(), &Media::VoiceRecorder::availabilityChanged, this, &ComposerToolModel::refresh);
    }
    refresh();
}

std::span<const Models::RowColumn> ComposerToolModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Row::id>("toolId"),
        Models::column<&Row::icon>("glyph"),
        Models::column<&Row::title>("title"),
        Models::column<&Row::tip>("tip"),
        Models::column<&Row::shown>("shown"),
        Models::column<&Row::pinned>("pinned"),
        Models::column<&Row::usable>("usable"),
        Models::column<&Row::lit>("lit"),
        Models::column<&Row::urgency>("urgency"),
    };
    return kColumns;
}

void ComposerToolModel::setOption(bool& option, bool value) {
    if (option == value) return;
    option = value;
    refresh();
    emit optionsChanged();
}

void ComposerToolModel::refresh() {
    if (!m_client) return;
    const bool inConversation = !m_client->currentConversationId().isEmpty();
    const bool inGroup = m_client->currentConversationIsGroup();
    QList<Row> rows;
    rows.reserve(std::size(kTools));
    for (const ToolSpec& spec : kTools) {
        Row row{QString::fromLatin1(spec.id), QString::fromLatin1(spec.icon), L(spec.titleVi, spec.titleEn), {}};
        row.tip = spec.tipVi ? L(spec.tipVi, spec.tipEn) : row.title;
        row.shown = spec.scope == Scope::Always || (spec.scope == Scope::Group ? inGroup : inConversation);
        row.pinned = spec.pinned;
        describe(row);
        rows.append(std::move(row));
    }
    applyRows(m_rows, std::move(rows));
}

void ComposerToolModel::describe(Row& row) const {
    if (row.id == QLatin1String("Urgency")) {
        row.urgency = m_client->composerUrgency();
        if (row.urgency == 1) row.title = L("Đánh dấu tin Khẩn cấp", "Mark as Urgent");
        if (row.urgency == 2) row.title = L("Bỏ đánh dấu Khẩn cấp", "Remove Urgent mark");
    } else if (row.id == QLatin1String("Format")) {
        row.lit = m_formatting;
        if (m_formatting) row.title = L("Tắt định dạng tin nhắn", "Hide message formatting");
    } else if (row.id == QLatin1String("Voice")) {
        describeVoice(row);
    }
}

void ComposerToolModel::describeVoice(Row& row) const {
    if (m_client->dictation()->asText()) row.icon = QStringLiteral("speech_to_text");
    row.usable = m_client->voiceRecorder()->available();
    const QString reason = m_client->voiceRecorder()->unavailableReason();
    if (row.usable) {
        const QString keys = m_client->shortcuts()->primaryText(QStringLiteral("composer.voice"));
        if (!keys.isEmpty()) row.tip += QStringLiteral(" (%1)").arg(keys);
    } else if (reason == QLatin1String("no_microphone")) {
        row.tip = L("Không tìm thấy micro", "No microphone found");
    } else if (reason == QLatin1String("no_multimedia")) {
        row.tip = L("Máy này chưa hỗ trợ ghi âm", "This device does not support voice recording");
    } else {
        row.tip = L("Chưa ghi âm được trên máy này", "Voice recording is not available on this device yet");
    }
}

void ComposerToolModel::run(const QString& toolId) {
    if (!m_client) return;
    if (toolId == QLatin1String("Contact")) m_client->openSendCardPicker();
    else if (toolId == QLatin1String("Bank")) m_client->ui()->openBankAccounts();
    else if (toolId == QLatin1String("Poll")) m_client->ui()->openCreatePollModal();
    else if (toolId == QLatin1String("Urgency")) m_client->setComposerUrgency((m_client->composerUrgency() + 1) % 3);
    else if (toolId == QLatin1String("Voice")) m_client->dictation()->start();
    else emit toolRequested(toolId);
}

}
