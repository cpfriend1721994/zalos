#include "shortcut_map.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QStandardPaths>
#include <QVariantMap>

#include <span>

namespace Zalos::Core::Platform {

namespace {

struct LabelRow {
    const char* id;
    const char* vi;
    const char* en;
};

constexpr LabelRow kCommands[] = {
    {"chat.next", "Hội thoại tiếp theo", "Next conversation"},
    {"chat.previous", "Hội thoại trước", "Previous conversation"},
    {"chat.nextPane", "Chuyển sang khung kế tiếp", "Move to next pane"},
    {"chat.previousPane", "Chuyển về khung trước", "Move to previous pane"},
    {"chat.pinned1", "Mở hội thoại ghim thứ 1", "Open pinned chat 1"},
    {"chat.pinned2", "Mở hội thoại ghim thứ 2", "Open pinned chat 2"},
    {"chat.pinned3", "Mở hội thoại ghim thứ 3", "Open pinned chat 3"},
    {"chat.pinned4", "Mở hội thoại ghim thứ 4", "Open pinned chat 4"},
    {"chat.pinned5", "Mở hội thoại ghim thứ 5", "Open pinned chat 5"},
    {"chat.search", "Tìm kiếm", "Search"},
    {"chat.find", "Tìm trong hội thoại", "Find in conversation"},
    {"composer.replyPrevious", "Trả lời tin nhắn trước", "Reply to previous message"},
    {"composer.replyNext", "Trả lời tin nhắn sau", "Reply to next message"},
    {"composer.voice", "Ghi âm", "Record voice"},
    {"call.startVoice", "Bắt đầu gọi thoại", "Start a voice call"},
    {"call.startVideo", "Bắt đầu gọi video", "Start a video call"},
    {"call.answer", "Trả lời cuộc gọi", "Answer call"},
    {"call.decline", "Từ chối cuộc gọi", "Decline call"},
    {"call.toggleMic", "Bật/tắt micro trong cuộc gọi", "Mute or unmute during a call"},
    {"call.toggleCamera", "Bật/tắt camera trong cuộc gọi", "Turn camera on or off during a call"},
    {"call.hangup", "Kết thúc cuộc gọi", "End call"},
    {"privacy.antiPeeking", "Bật/tắt chống nhìn trộm", "Toggle anti-peeking"},
    {"app.zoomIn", "Phóng to giao diện", "Zoom in interface"},
    {"app.zoomOut", "Thu nhỏ giao diện", "Zoom out interface"},
    {"app.zoomReset", "Đặt lại tỉ lệ giao diện (100%)", "Reset interface scale (100%)"},
    {"app.lock", "Khóa Zalos", "Lock Zalos"},
    {"app.screenshot", "Chụp màn hình", "Take a screenshot"},
    {"app.screenshotWindow", "Chụp cửa sổ Zalos", "Capture Zalos window"},
    {"app.hide", "Ẩn cửa sổ", "Hide window"},
    {"app.quit", "Thoát Zalos", "Quit Zalos"},
    {"app.shortcuts", "Xem phím tắt", "Show keyboard shortcuts"},
    {"edit.undo", "Hoàn tác", "Undo"},
    {"edit.redo", "Làm lại", "Redo"},
    {"edit.cut", "Cắt", "Cut"},
    {"edit.copy", "Sao chép", "Copy"},
    {"edit.paste", "Dán", "Paste"},
    {"edit.pastePlain", "Dán không định dạng", "Paste as plain text"},
    {"edit.selectAll", "Chọn tất cả", "Select all"},
};

constexpr LabelRow kGroups[] = {
    {"chat", "Trò chuyện", "Conversations"},
    {"edit", "Chỉnh sửa", "Editing"},
    {"composer", "Soạn tin", "Composer"},
    {"call", "Cuộc gọi", "Calls"},
    {"interface", "Giao diện & ứng dụng", "Interface & app"},
};

QString labelIn(std::span<const LabelRow> rows, const QString& id, bool english) {
    for (const LabelRow& row : rows) {
        if (id == QLatin1String(row.id)) return QString::fromUtf8(english ? row.en : row.vi);
    }
    return {};
}

}

QHash<QString, QStringList> ShortcutMap::defaults() {
    return {
        {"chat.next", {"Alt+Down", "Ctrl+PgDown"}},
        {"chat.previous", {"Alt+Up", "Ctrl+PgUp"}},
        {"chat.nextPane", {"F6"}},
        {"chat.previousPane", {"Shift+F6"}},
        {"chat.pinned1", {"Ctrl+1"}},
        {"chat.pinned2", {"Ctrl+2"}},
        {"chat.pinned3", {"Ctrl+3"}},
        {"chat.pinned4", {"Ctrl+4"}},
        {"chat.pinned5", {"Ctrl+5"}},
        {"chat.search", {"Ctrl+K"}},
        {"chat.find", {"Ctrl+F"}},
        {"composer.replyPrevious", {"Ctrl+Up"}},
        {"composer.replyNext", {"Ctrl+Down"}},
        {"composer.voice", {"Ctrl+Shift+R"}},
        {"call.startVoice", {"Ctrl+Alt+C"}},
        {"call.startVideo", {"Ctrl+Alt+V"}},
        {"call.answer", {"Ctrl+Alt+A"}},
        {"call.decline", {"Ctrl+Alt+D"}},
        {"call.toggleMic", {"Ctrl+Shift+M"}},
        {"call.toggleCamera", {"Ctrl+Shift+C"}},
        {"call.hangup", {"Ctrl+Alt+H"}},
        {"privacy.antiPeeking", {"Ctrl+Shift+H"}},
        {"app.zoomIn", {"Ctrl++", "Ctrl+="}},
        {"app.zoomOut", {"Ctrl+-"}},
        {"app.zoomReset", {"Ctrl+0"}},
        {"app.lock", {"Ctrl+L"}},
        {"app.screenshot", {"Ctrl+Alt+S"}},
        {"app.screenshotWindow", {"Ctrl+Shift+S"}},
        {"app.hide", {"Ctrl+W"}},
        {"app.quit", {"Ctrl+Q"}},
        {"app.shortcuts", {"Ctrl+/"}},
        {"edit.undo", {"Ctrl+Z"}},
        {"edit.redo", {"Ctrl+Shift+Z"}},
        {"edit.cut", {"Ctrl+X"}},
        {"edit.copy", {"Ctrl+C"}},
        {"edit.paste", {"Ctrl+V"}},
        {"edit.pastePlain", {"Ctrl+Shift+V"}},
        {"edit.selectAll", {"Ctrl+A"}},
    };
}

ShortcutMap::ShortcutMap(QObject* parent) : QObject(parent) { load(); }

void ShortcutMap::load(const QString& configDir) {
    m_keys = defaults();
    m_order.clear();
    for (const LabelRow& row : kCommands) m_order.append(QLatin1String(row.id));
    QString dir = configDir;
    if (dir.isEmpty()) dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/Zalos";
    QDir().mkpath(dir);
    m_customPath = dir + "/shortcuts-custom.json";

    QJsonArray defaultsJson;
    for (const QString& command : std::as_const(m_order)) {
        defaultsJson.append(QJsonObject{{"command", command}, {"keys", QJsonArray::fromStringList(m_keys.value(command))}});
    }
    QFile templateFile(dir + "/shortcuts-default.json");
    if (templateFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        templateFile.write(QJsonDocument(defaultsJson).toJson(QJsonDocument::Indented));
    }

    QFile custom(m_customPath);
    if (!custom.open(QIODevice::ReadOnly)) return;
    const QJsonArray entries = QJsonDocument::fromJson(custom.readAll()).array();
    for (const QJsonValue& v : entries) {
        const QJsonObject o = v.toObject();
        const QString command = o.value("command").toString();
        if (!m_keys.contains(command) || command.startsWith(QLatin1String("edit."))) continue;
        QStringList keys;
        for (const QJsonValue& k : o.value("keys").toArray()) {
            const QString text = k.toString().trimmed();
            if (!text.isEmpty() && !QKeySequence(text, QKeySequence::PortableText).isEmpty()) keys << text;
        }
        m_keys.insert(command, keys);
    }
}

QString ShortcutMap::primaryText(const QString& cmd) const {
    const QStringList list = m_keys.value(cmd);
    return list.isEmpty() ? QString() : list.constFirst();
}

QString ShortcutMap::label(const QString& command, bool english) const {
    const QString text = labelIn(kCommands, command, english);
    return text.isEmpty() ? command : text;
}

QString ShortcutMap::groupTitle(const QString& key, bool english) const {
    const QString text = labelIn(kGroups, key, english);
    return text.isEmpty() ? QString::fromUtf8(english ? "Other" : "Khác") : text;
}

QVariantList ShortcutMap::all() const {
    QVariantList out;
    for (const QString& command : m_order) {
        out.append(QVariantMap{{"command", command}, {"keys", m_keys.value(command)}});
    }
    return out;
}

}
