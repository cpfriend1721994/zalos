#include "base/epoch_time.h"
#include "zalo_client_internal.h"
#include "bank_catalog.h"
#include "base/app_settings.h"
#include "base/json_view.h"
#include "guarded_network_access_manager.h"


#include <functional>


namespace Zalos::Core::Network::Detail {

bool isGroupCallEndedText(const QString& text) {
    const QString t = text.trimmed();
    return t.compare(QLatin1String("Group call ended"), Qt::CaseInsensitive) == 0
        || t.compare(QLatin1String("Group call end"), Qt::CaseInsensitive) == 0;
}

bool isGroupCallStartTitle(const QString& title) {
    return title.trimmed().compare(QLatin1String("sendGroupCallMessage"), Qt::CaseInsensitive) == 0;
}

void applyGroupCallCard(Models::MessageItem& item, QString& label, bool ended, bool english, const QString& callId,
                        const QString& hostId, bool video) {
    if (ended) {
        item.text = english ? QStringLiteral("Group call ended") : QStringLiteral("Cuộc gọi nhóm đã kết thúc");
        item.setMessageType(Models::MessageType::System);
        item.senderId = QStringLiteral("system");
        item.setMediaUrl(QString());
        item.setHref(QString());
        item.clearExtras();
        label = item.text;
        return;
    }
    if (item.isMine) {
        item.text = english ? QStringLiteral("Outgoing group call") : QStringLiteral("Cuộc gọi nhóm đi");
    } else {
        item.text = english ? QStringLiteral("Incoming group call") : QStringLiteral("Cuộc gọi nhóm đến");
    }
    item.setMessageType(Models::MessageType::Call);
    item.setMediaUrl(QString());
    item.setHref(QString());
    item.setExtra({{"video", false}, {"missed", false}, {"outgoing", item.isMine}, {"seconds", 0},
                  {"duration", QString()}, {"group", true}});
    label = item.text;
    if (!ended && !callId.isEmpty()) {
        item.insertExtra(QStringLiteral("joinable"), true);
        item.insertExtra(QStringLiteral("callId"), callId);
        item.insertExtra(QStringLiteral("hostId"), hostId);
        item.insertExtra(QStringLiteral("joinVideo"), video);
    }
}

bool isProtocolName(const QString& text) {
    static const QRegularExpression re(QStringLiteral(R"(^(?:[a-z]+[A-Z][A-Za-z0-9]*|[A-Za-z][A-Za-z0-9]*_[A-Za-z0-9_]+)$)"));
    return re.match(text.trimmed()).hasMatch();
}

QString displayServerText(const QString& text) {
    return isProtocolName(text) ? QString() : text;
}

QString localizedServerNotice(const QString& text, bool english) {
    static const QRegularExpression strangers(
        QStringLiteral(R"(^(.+?)\s+doesn['’]?t want to receive (calls|messages) from strangers\.?$)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = strangers.match(text.trimmed());
    if (!m.hasMatch()) return text;
    const QString who = m.captured(1);
    if (m.captured(2).compare(QLatin1String("calls"), Qt::CaseInsensitive) == 0) {
        return english ? QStringLiteral("%1 doesn't want to receive calls from strangers.").arg(who)
                       : QStringLiteral("%1 không muốn nhận cuộc gọi từ người lạ.").arg(who);
    }
    return english ? QStringLiteral("%1 doesn't want to receive messages from strangers.").arg(who)
                   : QStringLiteral("%1 không muốn nhận tin nhắn từ người lạ.").arg(who);
}

bool isFriendSystemNoticeText(const QString& text) {
    const QString t = text.trimmed();
    if (t.isEmpty() || t.size() > 120 || t.contains(QLatin1Char('\n'))) return false;
    if (!t.contains(QStringLiteral("kết bạn"), Qt::CaseInsensitive)
        && !t.contains(QLatin1String("friend"), Qt::CaseInsensitive)
        && !t.contains(QStringLiteral("bạn bè"), Qt::CaseInsensitive)) {
        return false;
    }
    static const QRegularExpression re(
        QStringLiteral(R"(^(?:B\x{1EA1}n v\x{1EEB}a k\x{1EBF}t b\x{1EA1}n v\x{1EDB}i .+|You just became friends with .+|B\x{1EA1}n v\x{E0} .+ \x{0111}\x{E3} tr\x{1EDF} th\x{E0}nh b\x{1EA1}n b\x{E8}\.?|You and .+ are now friends\.?|.+ \x{0111}\x{E3} \x{0111}\x{1ED3}ng \x{FD} k\x{1EBF}t b\x{1EA1}n\.?|.+ accepted your friend request\.?)$)"),
        QRegularExpression::CaseInsensitiveOption);
    return re.match(t).hasMatch();
}

bool isPinSystemNoticeText(const QString& text) {
    const QString t = text.trimmed();
    if (t.isEmpty() || t.size() > 200 || t.contains(QLatin1Char('\n'))) return false;
    if (!t.contains(QLatin1String("ghim"), Qt::CaseInsensitive)
        && !t.contains(QLatin1String("pinned"), Qt::CaseInsensitive)) {
        return false;
    }
    static const QRegularExpression re(
        QStringLiteral(R"(^(?:B\x{1EA1}n|.+) \x{0111}\x{E3} (?:b\x{1ECF} )?ghim tin nh\x{1EAF}n.*|^(?:You|.+) (?:un)?pinned a message.*)"),
        QRegularExpression::CaseInsensitiveOption);
    return re.match(t).hasMatch();
}

QJsonObject parseNestedJsonObject(const QJsonValue& raw) {
    if (raw.isObject()) return raw.toObject();
    if (!raw.isString()) return {};
    const QString s = raw.toString().trimmed();
    if (!s.startsWith(QLatin1Char('{'))) return {};
    return QJsonDocument::fromJson(s.toUtf8()).object();
}

qint64 groupTopicPollId(const QJsonObject& data) {
    return parseNestedJsonObject(data.value(QLatin1String("groupTopic")).toObject().value(QLatin1String("params")))
        .value(QLatin1String("pollId")).toVariant().toLongLong();
}


void storeDeclaredMediaSize(Models::MessageItem* item, const QJsonObject& params, const char* wKey, const char* hKey) {
    const qint64 w = params.value(QLatin1String(wKey)).toVariant().toLongLong();
    const qint64 h = params.value(QLatin1String(hKey)).toVariant().toLongLong();
    if (w <= 0 || h <= 0 || w > 20000 || h > 20000) return;
    item->insertExtra(QStringLiteral("mediaW"), int(w));
    item->insertExtra(QStringLiteral("mediaH"), int(h));
}

QString quoteTypeOf(const QJsonObject& quote) {
    for (const char* key : {"cliMsgType", "msgType", "type"}) {
        const QJsonValue v = quote.value(QLatin1String(key));
        bool numeric = v.isDouble();
        qint64 code = numeric ? qint64(v.toDouble()) : 0;
        if (v.isString()) code = v.toString().trimmed().toLongLong(&numeric);
        if (numeric) {
            switch (code) {
            case 1: return QStringLiteral("chat.text");
            case 2: case 11: case 32: return QStringLiteral("chat.photo");
            case 3: case 31: return QStringLiteral("chat.voice");
            case 4: case 13: case 36: case 401: case 402: case 403: case 404: return QStringLiteral("chat.sticker");
            case 5: case 37: return QStringLiteral("chat.doodle");
            case 6: case 38: return QStringLiteral("chat.contact");
            case 7: case 23: case 49: return QStringLiteral("chat.gif");
            case 17: case 24: case 43: return QStringLiteral("chat.location");
            case 18: case 44: return QStringLiteral("chat.video");
            case 19: case 46: return QStringLiteral("chat.file");
            case 20: case 45: return QStringLiteral("chat.undo");
            case 40: return QStringLiteral("chat.link");
            default: break;
            }
        } else if (v.isString() && !v.toString().trimmed().isEmpty()) {
            return v.toString().trimmed().toLower();
        }
    }
    return {};
}

bool isJsonLiteral(const QString& s) {
    const QString t = s.trimmed();
    if (!((t.startsWith(QLatin1Char('{')) && t.endsWith(QLatin1Char('}')))
          || (t.startsWith(QLatin1Char('[')) && t.endsWith(QLatin1Char(']'))))) return false;
    QJsonParseError err;
    QJsonDocument::fromJson(t.toUtf8(), &err);
    return err.error == QJsonParseError::NoError;
}

bool isWebUrl(const QString& s) {
    return s.startsWith(QLatin1String("http://"), Qt::CaseInsensitive) || s.startsWith(QLatin1String("https://"), Qt::CaseInsensitive);
}

bool isVideoUrl(const QString& s) {
    if (!isWebUrl(s)) return false;
    const QString l = s.trimmed().toLower();
    for (const char* ext : {".mp4", ".mov", ".webm", ".mkv", ".m4v", ".avi"}) if (l.endsWith(QLatin1String(ext))) return true;
    return l.contains(QLatin1String("/video/")) || l.contains(QLatin1String("videomedia")) || l.contains(QLatin1String(".dlmd.me"));
}

bool isImageUrlOrName(const QString& s) {
    const QString l = s.trimmed().toLower();
    QString path = l;
    if (isWebUrl(l)) {
        path = QUrl(l).path();
        if (l.contains(QLatin1String("zdn.vn")) || l.contains(QLatin1String("zadn.vn"))) return !isVideoUrl(l);
    }
    for (const char* ext : {".png", ".jpg", ".jpeg", ".webp", ".gif", ".jfif", ".heic", ".avif"})
        if (path.endsWith(QLatin1String(ext))) return true;
    return false;
}

QString cleanQuoteText(const QString& raw) {
    const QString t = raw.trimmed();
    if (t.isEmpty() || t == QLatin1String("sendBubbleMessage") || isJsonLiteral(t)) return {};
    return t;
}

QString quoteCaption(const QString& raw) {
    const QString t = cleanQuoteText(raw);
    if (t.isEmpty() || isWebUrl(t) || isImageUrlOrName(t) || Zalos::Core::isBareLocalMediaPath(t)) return {};
    if (t.size() > 20 && !t.contains(QLatin1Char(' ')) && !t.contains(QLatin1Char('.'))) return {};
    return t;
}

QString firstNonEmpty(std::initializer_list<QString> values) {
    for (const QString& v : values) if (!v.trimmed().isEmpty()) return v.trimmed();
    return {};
}

}
