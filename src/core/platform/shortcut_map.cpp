#include "shortcut_map.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QStandardPaths>
#include <QVariantMap>

namespace Zalos::Core::Platform {

namespace {

const QStringList kOrder = {
    "chat.next", "chat.previous", "chat.nextPane", "chat.previousPane", "chat.pinned1", "chat.pinned2", "chat.pinned3", "chat.pinned4", "chat.pinned5",
    "chat.search", "chat.find", "composer.replyPrevious", "composer.replyNext", "composer.voice", "call.answer", "call.decline", "call.toggleMic", "call.toggleCamera", "call.hangup", "privacy.antiPeeking", "app.zoomIn", "app.zoomOut", "app.zoomReset", "app.lock", "app.screenshot", "app.screenshotWindow", "app.hide", "app.quit", "app.shortcuts",
    "edit.undo", "edit.redo", "edit.cut", "edit.copy", "edit.paste", "edit.selectAll",
};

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
        {"composer.voice", {"Ctrl+Shift+V"}},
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
        {"edit.selectAll", {"Ctrl+A"}},
    };
}

ShortcutMap::ShortcutMap(QObject* parent) : QObject(parent) { load(); }

void ShortcutMap::load(const QString& configDir) {
    m_keys = defaults();
    m_order = kOrder;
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

QVariantList ShortcutMap::all() const {
    QVariantList out;
    for (const QString& command : m_order) {
        out.append(QVariantMap{{"command", command}, {"keys", m_keys.value(command)}});
    }
    return out;
}

}
