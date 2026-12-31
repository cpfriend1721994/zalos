#include "message_parser.h"

#include "ai_stickers.h"
#include "base/epoch_time.h"
#include "base/folder_message.h"
#include "base/url_policy.h"
#include "zalo_client_internal.h"
#include "poll_board.h"
#include "reminder_board.h"
#include "bank_catalog.h"
#include "base/json_view.h"
#include "../models/encrypted_payload.h"
#include "base/text_fold.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QUrl>

#include <ctime>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {

QString formatHourMinute(qint64 epochMs) {
    if (epochMs < kMinPlausibleEpochMs) return {};
    const time_t secs = static_cast<time_t>(epochMs / 1000);
    struct tm localTm{};
    if (!localtime_r(&secs, &localTm)) {
        return QDateTime::fromMSecsSinceEpoch(epochMs).toString(QStringLiteral("HH:mm"));
    }
    QString out(5, QLatin1Char('0'));
    out[0] = QLatin1Char(char('0' + (localTm.tm_hour / 10)));
    out[1] = QLatin1Char(char('0' + (localTm.tm_hour % 10)));
    out[2] = QLatin1Char(':');
    out[3] = QLatin1Char(char('0' + (localTm.tm_min / 10)));
    out[4] = QLatin1Char(char('0' + (localTm.tm_min % 10)));
    return out;
}

void collectJsonText(const QJsonValue& v, QString* out) {
    if (v.isString()) {
        if (!out->isEmpty()) out->append(QLatin1Char(' '));
        out->append(v.toString());
    } else if (v.isObject()) {
        const QJsonObject o = v.toObject();
        for (auto it = o.constBegin(); it != o.constEnd(); ++it) {
            if (!out->isEmpty()) out->append(QLatin1Char(' '));
            out->append(it.key());
            collectJsonText(it.value(), out);
        }
    } else if (v.isArray()) {
        for (const QJsonValue& elem : v.toArray()) collectJsonText(elem, out);
    }
}

}

namespace Detail {

void applyRecalled(Models::MessageItem* item, const QString& text, const QString& kind, bool dropExtra) {
    item->isRecalled = true;
    item->setMessageType(Models::MessageType::Text);
    item->setMediaUrl(QString());
    item->setHref(QString());
    if (dropExtra) item->clearExtras();
    item->insertExtra(QStringLiteral("recall"), kind);
    item->text = text;
}

void mergeSeenUids(QStringList* into, const QJsonArray& from) {
    if (from.isEmpty()) return;
    QSet<QString> have(into->cbegin(), into->cend());
    for (const QJsonValue& v : from) {
        const QString u = idOf(v);
        if (!u.isEmpty() && u != QLatin1String("0") && !have.contains(u)) {
            have.insert(u);
            into->append(u);
        }
    }
}

void mergeSeenUids(QStringList* into, const QStringList& from) {
    if (from.isEmpty()) return;
    QSet<QString> have(into->cbegin(), into->cend());
    for (const QString& u : from) {
        if (!have.contains(u)) {
            have.insert(u);
            into->append(u);
        }
    }
}

bool isGenericWebLine(const QString& text) {
    const QString t = text.trimmed();
    return t == QStringLiteral("Bạn có một tin nhắn mới") || t == QStringLiteral("You have a new message");
}

QString firstStringOf(const QJsonObject& o, std::initializer_list<const char*> keys) {
    for (const char* key : keys) {
        const QString v = o.value(QLatin1String(key)).toString().trimmed();
        if (!v.isEmpty()) return v;
    }
    return {};
}

}

QString recalledText(bool deleted, bool english) {
    if (english) return deleted ? QStringLiteral("Message deleted") : QStringLiteral("Message recalled");
    return deleted ? QStringLiteral("Tin nhắn đã bị xóa") : QStringLiteral("Tin nhắn đã thu hồi");
}

QString MessageParser::quotePreviewText(const QJsonObject& quote) const {
    const QString type = quoteTypeOf(quote);
    const QJsonValue msgVal = quote.value(QLatin1String("msg"));
    const QString msgRaw = msgVal.isString() ? msgVal.toString().trimmed() : QString();
    const QString msgText = cleanQuoteText(msgRaw);
    if ((type == QLatin1String("chat.text") || type == QLatin1String("webchat")) && !msgText.isEmpty()) return msgText;
    if (type == QLatin1String("chat.undo") || type == QLatin1String("undo")) return L("[Tin nhắn đã thu hồi]", "[Recalled message]");
    QJsonObject meta = parseNestedJsonObject(quote.value(QLatin1String("attach")));
    if (meta.isEmpty()) meta = msgVal.isObject() ? msgVal.toObject() : parseNestedJsonObject(msgVal);
    const QJsonObject params = parseNestedJsonObject(meta.value(QLatin1String("params")));
    const QString action = meta.value(QLatin1String("action")).toString().toLower();
    const QString href = pickString(meta, {"href", "hdUrl", "oriUrl", "normalUrl", "url"});
    const QString title = pickString(meta, {"fileName", "name", "title"});
    const QString desc = pickString(meta, {"description", "caption", "desc"});
    auto withDetail = [](const QString& label, const QString& detail) {
        return detail.isEmpty() ? label : label + QLatin1Char(' ') + detail;
    };

    if (type == QLatin1String("chat.sticker") || type == QLatin1String("sticker") || action == QLatin1String("recommened.stickerset")
        || (meta.contains(QLatin1String("catId")) && meta.contains(QLatin1String("id")) && !meta.contains(QLatin1String("href"))))
        return L("[Nhãn dán]", "[Sticker]");
    if (type == QLatin1String("chat.voice") || type == QLatin1String("voice") || params.contains(QLatin1String("m4a"))
        || params.contains(QLatin1String("waveform")))
        return L("[Tin nhắn thoại]", "[Voice message]");
    if (type == QLatin1String("chat.video") || type == QLatin1String("chat.video.msg") || type == QLatin1String("video")
        || params.contains(QLatin1String("video_width")) || meta.contains(QLatin1String("videoUrl"))
        || isVideoUrl(href) || isVideoUrl(msgRaw))
        return withDetail(L("[Video]", "[Video]"), firstNonEmpty({quoteCaption(msgRaw), quoteCaption(desc)}));
    if (type == QLatin1String("chat.contact") || type == QLatin1String("contact")) {
        if (action == QLatin1String("recommened.misscall")) return L("[Cuộc gọi nhỡ]", "[Missed call]");
        if (action.startsWith(QLatin1String("recommened.calling")) || action.startsWith(QLatin1String("recommened.receivecall"))
            || action.startsWith(QLatin1String("recommened.calltime")))
            return L("[Cuộc gọi]", "[Call]");
        if (action == QLatin1String("recommened.link")) {
            const QString linkText = firstNonEmpty({msgText, cleanQuoteText(title), cleanQuoteText(desc)});
            return linkText.isEmpty() ? L("[Liên kết]", "[Link]") : linkText;
        }
        return withDetail(L("[Danh thiếp]", "[Contact card]"), firstNonEmpty({quoteCaption(msgRaw), quoteCaption(title)}));
    }
    if (type.startsWith(QLatin1String("chat.location")) || type == QLatin1String("location"))
        return withDetail(L("[Vị trí]", "[Location]"), firstNonEmpty({quoteCaption(msgRaw), quoteCaption(title), quoteCaption(desc)}));
    const bool photoType = type == QLatin1String("chat.photo") || type == QLatin1String("photo") || type == QLatin1String("chat.doodle")
                           || type == QLatin1String("chat.gif") || type == QLatin1String("gif");
    const bool fileMeta = meta.contains(QLatin1String("fileName")) || meta.contains(QLatin1String("fileExt"))
                          || meta.contains(QLatin1String("fileSize")) || params.contains(QLatin1String("fileName"))
                          || params.contains(QLatin1String("fileExt")) || params.contains(QLatin1String("fileSize"));
    if (type == QLatin1String("chat.file") || type == QLatin1String("file") || type == QLatin1String("share.file") || (!photoType && fileMeta)) {
        if (msgText.startsWith(L("[Tập tin]", "[File]"))) return msgText;
        const QString name = firstNonEmpty({meta.value(QLatin1String("fileName")).toString(), params.value(QLatin1String("fileName")).toString(),
                                            meta.value(QLatin1String("title")).toString(), params.value(QLatin1String("mediaTitle")).toString()});
        const bool folder = jsonInt32(params.value(QLatin1String("fType"))) == FolderMessage::kWireType
                            || jsonInt32(meta.value(QLatin1String("fType"))) == FolderMessage::kWireType;
        if (folder) return withDetail(L("[Thư mục]", "[Folder]"), isWebUrl(name) ? QString() : FolderMessage::titleOf(name));
        return withDetail(L("[Tập tin]", "[File]"), isWebUrl(name) ? QString() : name);
    }
    if (photoType || isImageUrlOrName(msgRaw) || (msgText.isEmpty() && isImageUrlOrName(href)))
        return withDetail(L("[Hình ảnh]", "[Photo]"), firstNonEmpty({quoteCaption(msgRaw), quoteCaption(desc)}));
    if (type == QLatin1String("chat.link") || type == QLatin1String("chat.recommended")) {
        const QString text = firstNonEmpty({msgText, cleanQuoteText(title), cleanQuoteText(href)});
        return text.isEmpty() ? L("[Liên kết]", "[Link]") : text;
    }
    if (!msgText.isEmpty()) return msgText;
    const QString cleanedTitle = cleanQuoteText(title);
    if (!cleanedTitle.isEmpty()) return cleanedTitle;
    return meta.isEmpty() && quote.value(QLatin1String("attach")).toString().isEmpty() ? L("[Tin nhắn]", "[Message]")
                                                                                     : L("[Tệp đính kèm]", "[Attachment]");
}

void MessageParser::callLogItem(bool missed) {
    const QJsonObject& params = objParams;
    const int ct = params.contains("calltype") ? params.value("calltype").toInt() : params.value("callType").toInt();
    const bool video = (ct == 1 || ct == 3 || ct == 6 || params.value("video").toBool() || params.value("isVideo").toBool());
    const bool hasCallerFlag = params.contains("isCaller") || params.contains("is_caller");
    const bool outgoing = hasCallerFlag
        ? (params.value("isCaller").toInt() == 1 || params.value("is_caller").toBool())
        : (jsonStringIs(obj.value("action"), QLatin1StringView("recommened.calling")));
    const int seconds = params.contains("duration") ? params.value("duration").toInt()
                                                    : obj.value("duration").toInt();
    item.setMessageType(Models::MessageType::Call);
    if (missed) {
        if (outgoing) {
            item.text = seconds == 0
                ? (video ? L("Cuộc gọi video đi đã hủy", "Canceled outgoing video call")
                         : L("Cuộc gọi thoại đi đã hủy", "Canceled outgoing voice call"))
                : (video ? L("Cuộc gọi video đi không được trả lời", "Unanswered outgoing video call")
                         : L("Cuộc gọi thoại đi không được trả lời", "Unanswered outgoing voice call"));
        } else {
            item.text = video ? L("Cuộc gọi video nhỡ", "Missed video call")
                               : L("Cuộc gọi thoại nhỡ", "Missed voice call");
        }
    } else {
        item.text = outgoing ? (video ? L("Cuộc gọi video đi", "Outgoing video call") : L("Cuộc gọi thoại đi", "Outgoing voice call"))
                              : (video ? L("Cuộc gọi video đến", "Incoming video call") : L("Cuộc gọi thoại đến", "Incoming voice call"));
    }
    QString duration;
    if (!missed && seconds > 0) {
        duration = seconds >= 60 ? L("%1 phút %2 giây", "%1 min %2 s").arg(seconds / 60).arg(seconds % 60)
                                 : L("%1 giây", "%1 s").arg(seconds);
    }
    item.setExtra({{"video", video}, {"missed", missed}, {"outgoing", outgoing}, {"seconds", seconds},
                   {"duration", duration}});
    label = "[" + item.text + "]";
}

QString MessageParser::unsupportedText() const {
    return L("Tin nhắn chưa hỗ trợ hiển thị trên phiên bản hiện tại", "This message isn't supported in the current version");
}

QString MessageParser::linkHrefOf(const QJsonObject& obj, const QJsonObject& params) {
    static const QRegularExpression url(QStringLiteral(R"((?:https?://|www\.)[^\s<>"']+)"),
                                        QRegularExpression::CaseInsensitiveOption);
    QString href = pickString(obj, {"href", "url", "link"});
    if (href.isEmpty()) href = pickString(params, {"href", "url", "link", "src", "mediaUrl"});
    if (href.isEmpty()) {
        for (const QString& text : {obj.value(QLatin1String("title")).toString(),
                                    obj.value(QLatin1String("description")).toString(),
                                    params.value(QLatin1String("mediaTitle")).toString()}) {
            const QRegularExpressionMatch m = url.match(text);
            if (m.hasMatch()) {
                href = m.captured(0);
                break;
            }
        }
    }
    while (!href.isEmpty() && QStringLiteral(".,;:!?)]}").contains(href.back())) href.chop(1);
    if (href.startsWith(QLatin1String("www."), Qt::CaseInsensitive)) href.prepend(QStringLiteral("https://"));
    return href;
}

QString MessageParser::fillHighlights(const QString& text, const QJsonArray& highlights) const {
    static const QRegularExpression placeholder(QStringLiteral("%(\\d+)\\$s"));
    if (!text.contains(QLatin1Char('%'))) return text;
    QString out;
    qsizetype last = 0;
    auto it = placeholder.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        out += text.mid(last, m.capturedStart() - last);
        last = m.capturedEnd();
        const int index = m.captured(1).toInt() - 1;
        if (index < 0 || index >= highlights.size()) continue;
        const QJsonObject h = highlights.at(index).toObject();
        const QString uid = idOf(h.value("uid"));
        QString name;
        if (!uid.isEmpty() && uid == c.myUid()) name = L("Bạn", "You");
        if (name.isEmpty() && !uid.isEmpty()) name = c.displayName(uid);
        if (name.isEmpty()) name = h.value("dpn").toString();
        out += name;
    }
    out += text.mid(last);
    return out.simplified();
}

Models::MessageItem MessageParser::run(QString* threadIdOut, QString* preview) {
    parseHeader();
    *threadIdOut = threadId;
    decodeContent();
    dispatch();
    finalize(preview);
    return std::move(item);
}

void MessageParser::parseHeader() {
    uidFrom = idOf(msg.value("uidFrom"));
    const QString idTo = idOf(msg.value("idTo"));
    const bool isSelf = uidFrom == "0" || (!c.myUid().isEmpty() && uidFrom == c.myUid());
    threadId = isGroup ? idTo : (isSelf ? idTo : uidFrom);

    item.id = idOf(msg.value("msgId"));
    item.cliMsgId = idOf(msg.value("cliMsgId"));
    if (item.id.isEmpty()) item.id = item.cliMsgId;
    parseQuote();
    propertyExt = parseNestedJsonObject(msg.value("propertyExt"));
    parseUrgency();
    item.ts = jsonInt64(msg.value("ts"));
    item.timeStr = formatHourMinute(item.ts);
    item.isMine = isSelf;
    item.setStatus(isSelf ? Models::MessageStatus::Sent : Models::MessageStatus::None);
    item.senderId = isSelf ? c.myUid() : uidFrom;
    parseSender();
}

void MessageParser::parseQuote() {
    const QJsonObject quote = msg.value("quote").toObject();
    if (quote.isEmpty()) return;
    QString qMsgId = idOf(quote.value("globalMsgId"));
    if (qMsgId.isEmpty() || qMsgId == QLatin1String("0")) {
        qMsgId = idOf(quote.value("msgId"));
    }
    if (qMsgId.isEmpty() || qMsgId == QLatin1String("0")) {
        qMsgId = idOf(quote.value("cliMsgId"));
    }
    item.setQuoteMsgId(qMsgId);
    const QString owner = idOf(quote.value("ownerId"));
    QString qSender;
    if (!c.myUid().isEmpty() && owner == c.myUid()) {
        qSender = L("Bạn", "You");
    } else {
        qSender = c.displayName(owner);
        if (qSender.isEmpty()) qSender = quote.value("fromD").toString();
    }
    item.setQuoteSender(qSender);
    QString qText = quotePreviewText(quote);
    if ((qText == L("[Tin nhắn]", "[Message]") || qText == L("[Tệp đính kèm]", "[Attachment]"))
        && !qMsgId.isEmpty()) {
        const Models::MessageItem original = c.storedMessage(threadId, qMsgId);
        if (!original.id.isEmpty() && !original.isRecalled) {
            if (original.type() == Models::MessageType::Image) qText = L("[Hình ảnh]", "[Photo]");
            else if (original.type() == Models::MessageType::Video) qText = L("[Video]", "[Video]");
            else if (original.type() == Models::MessageType::Voice) qText = L("[Tin nhắn thoại]", "[Voice message]");
            else if (original.type() == Models::MessageType::Sticker) qText = L("[Nhãn dán]", "[Sticker]");
            else if (original.extra().contains(FolderMessage::kFilesKey)) qText = L("[Thư mục] ", "[Folder] ") + FolderMessage::titleOf(original.text);
            else if (original.type() == Models::MessageType::File) qText = L("[Tập tin] ", "[File] ") + original.text;
            else if (!original.text.trimmed().isEmpty()) qText = original.text.trimmed();
        }
    }
    item.setQuoteText(qText);
}

void MessageParser::parseUrgency() {
    int urgency = jsonInt32(msg.value("urgency"));
    if (urgency == 0) urgency = jsonInt32(parseNestedJsonObject(msg.value("metaData")).value("urgency"));
    if (urgency == 0) urgency = jsonInt32(propertyExt.value("urgency"));
    if (urgency == 1 || urgency == 2) item.insertExtra(QStringLiteral("urgency"), urgency);
}

void MessageParser::parseSender() {
    if (item.isMine) return;
    const std::optional<QString> known = c.knownName(item.senderId);
    const QString senderName = known.value_or(QString());
    const QString alias = c.alias(item.senderId);
    const QString dName = msg.value("dName").toString();
    if (!alias.isEmpty()) item.senderName = alias;
    else if (!known || (!dName.isEmpty() && dName != senderName)) item.senderName = dName.isEmpty() ? senderName : dName;
}

void MessageParser::decodeContent() {
    type = msg.value("msgType").toString();
    content = msg.value("content");
    if (content.isString() && !type.isEmpty()) {
        const QString trimmed = content.toString().trimmed();
        if (trimmed.startsWith(QLatin1Char('{')) || trimmed.startsWith(QLatin1Char('['))) {
            const QJsonDocument doc = QJsonDocument::fromJson(trimmed.toUtf8());
            if (type != QLatin1String("webchat")) {
                if (doc.isObject()) content = doc.object();
                else if (doc.isArray()) content = doc.array();
            } else if (doc.isObject()
                       && (jsonStringIs(doc.object().value(QLatin1String("action")), QLatin1StringView("msginfo.actionlist"))
                           || doc.object().value(QLatin1String("action")).toString().compare(QLatin1String("rtf"), Qt::CaseInsensitive) == 0)) {
                content = doc.object();
            }
        }
    }
    obj = content.toObject();
    objParams = obj.isEmpty() ? QJsonObject() : parseNestedJsonObject(obj.value(QLatin1String("params")));
}

void MessageParser::dispatch() {
    if (handleText()) return;
    if (handleRtf()) return;
    if (handleActionList()) return;
    static const QHash<QString, Handler> kByType = {
        {QStringLiteral("chat.photo"), &MessageParser::handlePhoto},
        {QStringLiteral("chat.gif"), &MessageParser::handlePhoto},
        {QStringLiteral("chat.doodle"), &MessageParser::handlePhoto},
        {QStringLiteral("share.file"), &MessageParser::handleSharedFile},
        {QStringLiteral("chat.sticker"), &MessageParser::handleSticker},
        {QStringLiteral("chat.voice"), &MessageParser::handleVoice},
        {QStringLiteral("chat.video.msg"), &MessageParser::handleVideo},
        {QStringLiteral("chat.location.new"), &MessageParser::handleLocation},
        {QStringLiteral("chat.ecard"), &MessageParser::handleEcard},
        {QStringLiteral("chat.list.action"), &MessageParser::handleListAction},
        {QStringLiteral("chat.todo"), &MessageParser::handleTodo},
        {QStringLiteral("group.poll"), &MessageParser::handlePoll},
        {QStringLiteral("chat.poll"), &MessageParser::handlePoll},
        {QStringLiteral("chat.contact"), &MessageParser::handleContact},
    };
    if (const auto it = kByType.constFind(type); it != kByType.cend()) {
        if ((this->*it.value())()) return;
    }
    if (type == QLatin1String("chat.webcontent") || type == QLatin1String("chat.webcontent.v2")) {
        if (handleRecommended()) return;
        if (handleWebContent()) return;
    }
    if (handleRecommended()) return;
    if (handlePoll()) return;
    if (handleContact()) return;
    handleUnknown();
}

bool MessageParser::applyStyles(const QJsonObject& props) {
    if (props.isEmpty()) return false;
    QJsonArray rawStyles = props.value(QLatin1String("styles")).toArray();
    if (rawStyles.isEmpty()) {
        rawStyles = parseNestedJsonObject(props.value(QLatin1String("textProperties"))).value(QLatin1String("styles")).toArray();
    }
    if (rawStyles.isEmpty()) {
        rawStyles = parseNestedJsonObject(props.value(QLatin1String("ext"))).value(QLatin1String("styles")).toArray();
    }
    QVariantList styles;
    for (const QJsonValue& v : rawStyles) {
        const QJsonObject o = v.toObject();
        const int start = o.contains(QLatin1String("start")) ? jsonInt32(o.value(QLatin1String("start")), -1) : -1;
        const int len = jsonInt32(o.value(QLatin1String("len")));
        if (start < 0 || len <= 0 || start + len > item.text.size()) continue;
        styles.append(QVariantMap{{"start", start}, {"len", len}, {"st", o.value(QLatin1String("st")).toString()}});
    }
    if (styles.isEmpty()) return false;
    item.insertExtra(QStringLiteral("styles"), styles);
    return true;
}

void MessageParser::applyPropertyExtStyle() {
    if (item.text.isEmpty()) return;
    QStringList tokens;
    const qint64 size = jsonInt64(propertyExt.value(QLatin1String("size")));
    if (size > 180) tokens << QStringLiteral("f_20");
    else if (size >= 120) tokens << QStringLiteral("f_18");
    else if (size > 0 && size <= 85 && size != 50) tokens << QStringLiteral("f_13");
    const qint64 color = jsonInt64(propertyExt.value(QLatin1String("color")));
    if (color != 0 && color != -1) {
        const quint32 rgb = static_cast<quint32>(color) & 0xFFFFFFu;
        if (rgb != 0x050a19u) tokens << QStringLiteral("c_%1").arg(rgb, 6, 16, QLatin1Char('0'));
    }
    if (tokens.isEmpty()) return;
    const QVariantList styles{QVariantMap{{"start", 0}, {"len", int(item.text.size())},
                                          {"st", tokens.join(QStringLiteral(","))}}};
    item.insertExtra(QStringLiteral("styles"), styles);
}

bool MessageParser::handleText() {
    if (!content.isString()) return false;
    item.text = content.toString();
    label = item.text;
    if (!msg.contains(QLatin1String("quote")) && (isFriendSystemNoticeText(item.text) || isPinSystemNoticeText(item.text))) {
        item.setMessageType(Models::MessageType::System);
    }
    if (!applyStyles(parseNestedJsonObject(msg.value(QLatin1String("textProperties"))))
        && !applyStyles(parseNestedJsonObject(msg.value(QLatin1String("params"))))
        && !applyStyles(propertyExt))
        applyPropertyExtStyle();
    return true;
}

bool MessageParser::handleRtf() {
    if (obj.isEmpty()) return false;
    const QJsonObject objTextProps = parseNestedJsonObject(obj.value(QLatin1String("textProperties")));
    const bool isRtf = obj.value(QLatin1String("action")).toString().compare(QLatin1String("rtf"), Qt::CaseInsensitive) == 0
        || !objParams.value(QLatin1String("styles")).toArray().isEmpty()
        || !objTextProps.value(QLatin1String("styles")).toArray().isEmpty()
        || !obj.value(QLatin1String("styles")).toArray().isEmpty();
    if (!isRtf) return false;
    item.setMessageType(Models::MessageType::Text);
    item.text = obj.value(QLatin1String("title")).toString();
    if (item.text.isEmpty()) item.text = obj.value(QLatin1String("text")).toString();
    if (item.text.isEmpty()) item.text = obj.value(QLatin1String("description")).toString();
    label = item.text;
    if (!applyStyles(objParams)
        && !applyStyles(objTextProps)
        && !applyStyles(obj)
        && !applyStyles(parseNestedJsonObject(msg.value(QLatin1String("textProperties"))))
        && !applyStyles(parseNestedJsonObject(msg.value(QLatin1String("params"))))
        && !applyStyles(propertyExt))
        applyPropertyExtStyle();
    return true;
}

bool MessageParser::handleActionList() {
    if (obj.isEmpty() || !jsonStringIs(obj.value("action"), QLatin1StringView("msginfo.actionlist"))) return false;
    item.setMessageType(Models::MessageType::System);
    const QJsonObject msgMap = objParams.value(QLatin1String("msg")).toObject().isEmpty()
        ? objParams.value(QLatin1String("customMsg")).toObject().value(QLatin1String("msg")).toObject()
        : objParams.value(QLatin1String("msg")).toObject();
    const QString langKey = english ? QStringLiteral("en") : QStringLiteral("vi");
    QString localized = msgMap.value(langKey).toString();
    if (localized.isEmpty()) localized = msgMap.value(QStringLiteral("vi")).toString(msgMap.value(QStringLiteral("en")).toString());
    if (!localized.isEmpty()) {
        const QJsonArray hl = !objParams.value(QLatin1String("highLightsV2")).toArray().isEmpty()
            ? objParams.value(QLatin1String("highLightsV2")).toArray()
            : (!objParams.value(QLatin1String("highLights")).toArray().isEmpty()
                   ? objParams.value(QLatin1String("highLights")).toArray()
                   : objParams.value(QLatin1String("customMsg")).toObject().value(QLatin1String("highLightsV2")).toArray());
        localized = fillHighlights(localized, hl);
    }
    QString text = localized.trimmed();
    if (text.isEmpty()) text = obj.value(QLatin1String("title")).toString().trimmed();
    if (text.isEmpty()) text = obj.value(QLatin1String("description")).toString().trimmed();
    item.text = displayServerText(localizedServerNotice(text, english));
    if (item.text.isEmpty()) item.text = L("Thông báo hệ thống", "System notice");
    label = item.text;
    return true;
}

bool MessageParser::handlePhoto() {
    if (type != QLatin1String("chat.photo") && type != QLatin1String("chat.gif") && type != QLatin1String("chat.doodle")) return false;
    if (const QVariantMap sticker = AiStickers::fromPhoto(obj, objParams, propertyExt); !sticker.isEmpty()) {
        item.setMessageType(Models::MessageType::Sticker);
        item.setMediaUrl(sticker.value(QStringLiteral("url")).toString());
        item.insertExtra(QStringLiteral("sticker"), sticker);
        label = L("[Sticker]", "[Sticker]");
        return true;
    }
    item.setMessageType(Models::MessageType::Image);
    QString mediaUrl = pickString(obj, {"thumb", "thumbUrl", "hd"});
    QString href = pickString(obj, {"href", "hdUrl", "oriUrl", "normalUrl", "url"});
    if (mediaUrl.isEmpty()) mediaUrl = href;
    if (href.isEmpty()) href = mediaUrl;
    item.setMediaUrl(mediaUrl);
    item.setHref(href);
    item.text = captionOf(obj);
    storeDeclaredMediaSize(&item, objParams, "width", "height");
    if (const QString layout = jsonStr(objParams.value("group_layout_id")); !layout.isEmpty() && layout != QLatin1String("0"))
        item.insertExtra(QStringLiteral("groupLayoutId"), layout);
    if (Offline::ZaloOfflineStore::isAnimatedImageHref(type, href))
        item.insertExtra(QStringLiteral("animatedUrl"), href);
    label = L("[Hình ảnh]", "[Photo]");
    return true;
}

bool MessageParser::handleSharedFile() {
    if (type != QLatin1String("share.file")) return false;
    item.setMessageType(Models::MessageType::File);
    const QString href = obj.value("href").toString();
    item.setMediaUrl(href);
    item.setHref(href);
    QString title = obj.value("title").toString().trimmed();
    QString ext = objParams.value("fileExt").toString().trimmed();
    while (ext.startsWith('.')) ext.remove(0, 1);
    if (title.isEmpty() || title.compare(QLatin1String("renewMedia"), Qt::CaseInsensitive) == 0) {
        const QString urlFile = QUrl(href).fileName();
        if (!urlFile.isEmpty() && urlFile.compare(QLatin1String("renewMedia"), Qt::CaseInsensitive) != 0) {
            title = urlFile;
        } else {
            title = QStringLiteral("attachment-%1").arg(item.id.isEmpty() ? QString::number(item.ts) : item.id);
        }
    }
    if (!ext.isEmpty() && !title.endsWith(QLatin1Char('.') + ext, Qt::CaseInsensitive)) {
        title += QLatin1Char('.') + ext;
    }
    item.text = title;
    item.setFileSize(jsonInt64(objParams.value("fileSize")));
    label = L("[Tệp] ", "[File] ") + item.text;
    if (jsonInt32(objParams.value("fType")) != FolderMessage::kWireType) return true;
    const QString data = objParams.value("fdata").toString();
    const QJsonObject details = parseNestedJsonObject(objParams.value("fdata"));
    const int files = jsonInt32(details.contains("total") ? details.value("total") : objParams.value("fileCount"));
    item.insertExtra(FolderMessage::kFilesKey, qMax(0, files));
    if (!data.isEmpty() && data.size() <= FolderMessage::kMaxDataChars) item.insertExtra(FolderMessage::kDataKey, data);
    label = L("[Thư mục] ", "[Folder] ") + FolderMessage::titleOf(item.text);
    return true;
}

bool MessageParser::handleSticker() {
    if (type != QLatin1String("chat.sticker")) return false;
    item.setMessageType(Models::MessageType::Sticker);
    const QVariantMap info = c.stickerInfo(idOf(obj.value("id")));
    if (!info.isEmpty()) {
        item.setMediaUrl(info.value("url").toString());
        item.insertExtra(QStringLiteral("sticker"), info);
    }
    label = L("[Sticker]", "[Sticker]");
    return true;
}

bool MessageParser::handleVoice() {
    if (type != QLatin1String("chat.voice")) return false;
    item.setMessageType(Models::MessageType::Voice);
    QString href = objParams.value("m4a").toString();
    if (href.isEmpty()) href = obj.value("href").toString();
    item.setHref(href);
    item.setFileSize(jsonInt64(objParams.value("fileSize")));
    item.setExtra({{"durationMs", jsonInt64(objParams.value("duration"))}});
    item.text = L("Tin nhắn thoại", "Voice message");
    label = L("[Tin nhắn thoại]", "[Voice message]");
    return true;
}

bool MessageParser::handleVideo() {
    if (type != QLatin1String("chat.video.msg")) return false;
    item.setMessageType(Models::MessageType::Video);
    item.setMediaUrl(obj.value("thumb").toString());
    item.setHref(obj.value("href").toString());
    item.text = captionOf(obj);
    item.setFileSize(jsonInt64(objParams.value("fileSize")));
    storeDeclaredMediaSize(&item, objParams, "video_width", "video_height");
    label = L("[Video]", "[Video]");
    return true;
}

bool MessageParser::handleLocation() {
    if (type != QLatin1String("chat.location.new")) return false;
    auto field = [this](const char* key) {
        const QString v = jsonStr(objParams.value(QLatin1String(key)));
        return v.isEmpty() ? jsonStr(obj.value(QLatin1String(key))) : v;
    };
    auto coord = [this](const char* key, bool* ok) -> double {
        const QJsonValue pv = objParams.value(QLatin1String(key));
        if (pv.isDouble()) {
            *ok = true;
            return pv.toDouble();
        }
        if (pv.isString()) {
            const QString s = pv.toString();
            if (!s.isEmpty()) return s.toDouble(ok);
        }
        const QJsonValue ov = obj.value(QLatin1String(key));
        if (ov.isDouble()) {
            *ok = true;
            return ov.toDouble();
        }
        if (ov.isString()) return ov.toString().toDouble(ok);
        *ok = false;
        return 0.0;
    };
    bool latOk = false, lngOk = false;
    const double lat = coord("latitude", &latOk);
    const double lng = coord("longitude", &lngOk);
    const bool hasCoords = latOk && lngOk && qAbs(lat) <= 90 && qAbs(lng) <= 180 && !(lat == 0 && lng == 0);
    const QString coords = hasCoords ? QStringLiteral("%1, %2").arg(lat, 0, 'f', 6).arg(lng, 0, 'f', 6) : QString();
    const QString title = field("title");
    const QString thumb = field("thumb");
    item.setMessageType(Models::MessageType::Location);
    item.text = !title.isEmpty() ? title : L("Vị trí được chia sẻ", "Shared location");
    if (!thumb.isEmpty()) item.setMediaUrl(thumb);
    if (hasCoords) {
        item.setHref(QStringLiteral("https://www.google.com/maps?q=%1,%2").arg(lat, 0, 'f', 6).arg(lng, 0, 'f', 6));
    } else {
        const QString rawHref = field("href");
        if (!rawHref.isEmpty()) item.setHref(rawHref);
    }
    item.setExtra({{"desc", field("description")},
                  {"coords", coords},
                  {"lat", hasCoords ? lat : 0.0},
                  {"lng", hasCoords ? lng : 0.0},
                  {"hasCoords", hasCoords}});
    label = L("[Vị trí] ", "[Location] ") + item.text;
    return true;
}

bool MessageParser::handleEcard() {
    if (type != QLatin1String("chat.ecard")) return false;
    item.setMessageType(Models::MessageType::Ecard);
    const QString ecardType = jsonStr(obj.value("type"));
    QVariantList stickers;
    QString reminderId;
    const QJsonArray actions = objParams.value("actions").toArray();
    if (!actions.isEmpty()) {
        const QJsonObject action = actions.first().toObject();
        const QJsonObject data = parseNestedJsonObject(action.value(QLatin1String("data")));
        if (jsonStringIs(action.value("actionId"), QLatin1StringView("action.open.reminder"))) {
            reminderId = ReminderBoard::topicIdOf(data.contains("data") ? parseNestedJsonObject(data.value("data")) : data);
        }
        for (const QJsonValue& v : data.value("stickerList").toArray()) {
            const QJsonObject s = v.toObject();
            const QString sid = idOf(s.value("id"));
            if (sid.isEmpty()) continue;
            stickers.append(QVariantMap{{"id", sid},
                                        {"cateId", jsonInt64(s.value("catId"))},
                                        {"type", s.value("type").toInt(7)}});
        }
    }
    const QString title = obj.value("title").toString();
    const QString who = c.senderName(item);
    if (ecardType == QLatin1String("1") && !who.isEmpty()) {
        item.text = L("Hôm nay là sinh nhật của %1", "Today is %1's birthday").arg(who);
    } else {
        item.text = title.isEmpty() ? L("Thiệp", "Card") : title;
    }
    const QString desc = obj.value("description").toString();
    item.setExtra({{"ecardType", ecardType},
                  {"desc", ecardType == QLatin1String("1") && !stickers.isEmpty()
                               ? L("Gửi ngay sticker dưới đây thay lời chúc mừng",
                                   "Send one of these stickers as your wishes")
                               : (desc == title ? QString() : desc)},
                  {"thumb", obj.value("thumb").toString()},
                  {"stickers", stickers}});
    if (!reminderId.isEmpty()) item.insertExtra(QStringLiteral("reminderEventId"), reminderId);
    label = L("[Thiệp] ", "[Card] ") + item.text;
    return true;
}

bool MessageParser::handleListAction() {
    if (type != QLatin1String("chat.list.action")) return false;
    if ((content.isArray() ? content.toArray().at(0).toObject() : obj).value("href").toString().isEmpty()) {
        const QJsonObject first = content.isArray() ? content.toArray().at(0).toObject() : obj;
        const QString title = first.value("title").toString();
        const QString desc = first.value("description").toString();
        if (isGroup) {
            item.setMessageType(Models::MessageType::System);
            item.text = !title.isEmpty() ? title : desc;
        } else {
            item.setMessageType(Models::MessageType::Link);
            item.text = !title.isEmpty() ? title : desc;
            item.setMediaUrl(first.value("thumb").toString());
            item.setExtra({{"desc", desc == item.text ? QString() : desc}, {"domain", QString()}, {"template", true}});
        }
        if (item.text.isEmpty()) item.text = unsupportedText();
        label = item.text;
        return true;
    }
    const QJsonArray cards = content.toArray();
    const QJsonObject first = cards.isEmpty() ? obj : cards.first().toObject();
    const QString title = first.value("title").toString();
    const QString href = first.value("href").toString();
    item.setMessageType(Models::MessageType::Link);
    item.setHref(href);
    item.setMediaUrl(first.value("thumb").toString());
    item.text = title.isEmpty() ? href : title;
    const QString desc = first.value("description").toString();
    item.setExtra({{"desc", desc == title ? QString() : desc}, {"domain", QUrl(href).host()}, {"template", true}});
    label = L("[Liên kết] ", "[Link] ") + item.text;
    return true;
}

bool MessageParser::handleWebContent() {
    if (type != QLatin1String("chat.webcontent") && type != QLatin1String("chat.webcontent.v2")) return false;
    WebContent w;
    w.title = displayServerText(localizedServerNotice(obj.value("title").toString(), english));
    w.href = obj.value("href").toString();
    w.custom = objParams.value("customMsg").toObject();
    const QJsonObject customMsg = w.custom.value("msg").toObject();
    QString localized = customMsg.value(english ? "en" : "vi").toString();
    if (localized.isEmpty()) localized = customMsg.value("en").toString();
    if (localized.isEmpty()) localized = customMsg.value("vi").toString();
    w.localized = localizedServerNotice(fillHighlights(localized, w.custom.value("highLightsV2").toArray()), english);
    w.templateId = objParams.value("item").toObject().value("zinstantdata_id").toString();
    w.webType = jsonInt32(objParams.value("type"));
    const QJsonObject mainBody = mainContentOf();
    w.mainTitle = firstStringOf(mainBody, {"title"});
    w.mainDesc = firstStringOf(mainBody, {"description"});
    w.mainImg = firstStringOf(mainBody, {"imgUrl"});
    for (const QJsonValue& b : mainBody.value(QLatin1String("buttons")).toArray()) {
        const QJsonObject button = b.toObject();
        const QString label = firstStringOf(button, {"title", "actionTitle"});
        const QString url = firstStringOf(button, {"actionUrl", "url", "href"});
        if (label.isEmpty() && url.isEmpty()) continue;
        w.mainButtonLabel = label;
        w.mainButtonUrl = UrlPolicy::isWebUrl(url) ? url : QString();
        break;
    }
    const bool birthday = w.webType == 11 || w.templateId == QLatin1String("templateId=14030");
    const bool bankCard = w.templateId == QLatin1String("templateId=11845")
                          || jsonStringIs(obj.value("action"), QLatin1StringView("zinstant.bankcard"))
                          || jsonStringIs(objParams.value("action"), QLatin1StringView("zinstant.bankcard"));
    const bool hasMainText = !w.mainTitle.isEmpty() || !w.mainDesc.isEmpty();
    const bool genericOrEmptyLine = w.localized.trimmed().isEmpty() || isGenericWebLine(w.localized);
    if (bankCard) {
        webBankCard(w);
    } else if (birthday) {
        webBirthday(w);
    } else if (hasMainText && genericOrEmptyLine) {
        webMainContentCard(w);
    } else if (!w.localized.isEmpty() && !isGroup && w.webType != 9
               && !isFriendSystemNoticeText(w.localized)
               && w.custom.value("highLightsV2").toArray().isEmpty()
               && w.templateId != QLatin1String("templateId=11366") && w.templateId != QLatin1String("templateId=10709")
               && w.templateId != QLatin1String("templateId=10667")) {
        webLinkTemplate(w);
    } else if (!w.localized.isEmpty()) {
        webLocalizedNotice(w);
    } else {
        webFallback(w);
    }
    return true;
}

void MessageParser::webBankCard(const WebContent& w) {
    item.setMessageType(Models::MessageType::Bankcard);
    item.text = !w.localized.isEmpty() ? w.localized : (!w.title.isEmpty() ? w.title : L("Thông tin chuyển khoản", "Bank transfer details"));
    const QJsonObject rootObj{{"obj", obj}, {"params", objParams}};
    BankCardFields card = extractBankCardFields(rootObj, item.text);
    if (card.binBank <= 0) {
        QString flat;
        collectJsonText(obj, &flat);
        collectJsonText(objParams, &flat);
        const BankCatalog::BankHint named = BankCatalog::bankInText(flat, c.banks());
        card.binBank = named.bin;
        if (card.bankName.isEmpty()) card.bankName = named.bankName;
    }
    const QString dataUrl = objParams.value("item").toObject().value("data_url").toString(obj.value("data_url").toString());
    QString desc = L("Mở Zalo trên điện thoại để xem chi tiết và chuyển khoản",
                     "Open Zalo on your phone to see the details and transfer");
    if (!card.accountNumber.isEmpty() && !card.accountHolder.isEmpty()) {
        desc = card.accountHolder;
    }
    item.setExtra({{"desc", desc},
                  {"binBank", card.binBank},
                  {"bankName", card.bankName},
                  {"accountNumber", card.accountNumber},
                  {"accountHolder", card.accountHolder},
                  {"dataUrl", dataUrl}});
    label = card.accountNumber.isEmpty() ? item.text
            : (card.bankName.isEmpty() ? card.accountNumber : card.bankName + QStringLiteral(" · ") + card.accountNumber);
}

void MessageParser::webBirthday(const WebContent& w) {
    item.setMessageType(Models::MessageType::Ecard);
    const QString who = c.senderName(item);
    item.text = !w.localized.isEmpty() ? w.localized
              : (!who.isEmpty() ? L("Hôm nay là sinh nhật của %1", "Today is %1's birthday").arg(who)
                                : (w.title.isEmpty() ? L("Sinh nhật", "Birthday") : w.title));
    item.setExtra({{"ecardType", QStringLiteral("1")},
                  {"desc", L("Gửi ngay sticker dưới đây thay lời chúc mừng", "Send one of these stickers as your wishes")},
                  {"thumb", QString()},
                  {"stickers", QVariantList{}},
                  {"suggestStickers", true}});
    label = L("[Sinh nhật] ", "[Birthday] ") + item.text;
}

void MessageParser::webLinkTemplate(const WebContent& w) {
    const QString body = w.localized.trimmed();
    const qsizetype cut = body.indexOf(QLatin1Char('\n'));
    item.setMessageType(Models::MessageType::Link);
    item.text = cut > 0 ? body.left(cut).trimmed() : body;
    item.setMediaUrl(linkThumb());
    const QString bodyDesc = cut > 0 ? body.mid(cut + 1).trimmed() : QString();
    const QString desc = !bodyDesc.isEmpty() ? bodyDesc : linkSummary(item.text);
    QString buttonLabel = objParams.value("actionTitle").toString();
    QString buttonUrl = w.href;
    for (const QJsonValue& a : objParams.value("actions").toArray()) {
        const QJsonObject act = a.toObject();
        const QString at = act.value("actionTitle").toString(act.value("title").toString());
        const QString au = act.value("actionUrl").toString(act.value("href").toString());
        if (!at.isEmpty()) { buttonLabel = at; if (!au.isEmpty()) buttonUrl = au; break; }
    }
    if (buttonUrl.isEmpty() && !w.href.isEmpty()) buttonUrl = w.href;
    item.setHref(buttonUrl);
    item.setExtra({{"desc", desc},
                  {"domain", buttonUrl.isEmpty() ? QString() : QUrl(buttonUrl).host()},
                  {"actionLabel", buttonLabel},
                  {"template", true}});
    label = item.text;
}

QJsonObject MessageParser::mainContentOf() const {
    const QJsonObject itemObj = parseNestedJsonObject(objParams.value(QLatin1String("item")));
    const QJsonObject sources[]{itemObj, objParams, obj};
    for (const QJsonObject& source : sources) {
        const QJsonObject mainBody = parseNestedJsonObject(parseNestedJsonObject(source.value(QLatin1String("bundle_data")))
                                                           .value(QLatin1String("mainContent")));
        if (!mainBody.isEmpty()) return mainBody;
    }
    return {};
}

void MessageParser::webMainContentCard(const WebContent& w) {
    item.setMessageType(Models::MessageType::Link);
    QString title = w.mainTitle;
    QString desc = w.mainDesc.trimmed();
    if (title.isEmpty()) {
        const qsizetype cut = desc.indexOf(QLatin1Char('\n'));
        title = cut > 0 ? desc.left(cut).trimmed() : desc;
        desc = cut > 0 ? desc.mid(cut + 1).trimmed() : QString();
    }
    if (desc == title) desc.clear();
    item.text = title;
    item.setMediaUrl(UrlPolicy::isWebUrl(w.mainImg) ? w.mainImg : QString());
    const QString href = !w.mainButtonUrl.isEmpty() ? w.mainButtonUrl : w.href;
    item.setHref(href);
    item.setExtra({{"desc", desc},
                  {"domain", href.isEmpty() ? QString() : QUrl(href).host()},
                  {"actionLabel", w.mainButtonLabel},
                  {"template", true}});
    label = item.text;
}

void MessageParser::webLocalizedNotice(const WebContent& w) {
    item.setMessageType(Models::MessageType::System);
    item.text = w.localized;
    for (const QJsonValue& a : objParams.value("actions").toArray()) {
        const QJsonObject act = a.toObject();
        if (!jsonStringIs(act.value("actionType"), QLatin1StringView("action.open.calendar.event"))) continue;
        const QJsonObject data = parseNestedJsonObject(act.value(QLatin1String("actionData")));
        const QString eventId = idOf(data.value("eventId"));
        if (!eventId.isEmpty()) item.insertExtra(QStringLiteral("reminderEventId"), eventId);
    }
    label = item.text;
}

void MessageParser::webFallback(const WebContent& w) {
    const QString& title = w.title;
    const int webType = w.webType;
    if (!w.href.isEmpty()) {
        item.setMessageType(Models::MessageType::Link);
        item.setHref(w.href);
        item.setMediaUrl(linkThumb());
        item.text = title.isEmpty() ? L("Nội dung web của Zalo", "Zalo web content") : title;
        item.setExtra({{"desc", linkSummary(title)}, {"domain", QUrl(w.href).host()}, {"template", true}});
        label = L("[Liên kết] ", "[Link] ") + item.text;
    } else if (!isGroup && webType != 6 && webType != 16 && webType != 19 && !isFriendSystemNoticeText(title)) {
        item.setMessageType(Models::MessageType::Link);
        item.setMediaUrl(linkThumb());
        const QString desc = webType == 34 && !title.isEmpty() ? title : obj.value("description").toString();
        item.text = webType == 34 ? L("Zalo gửi thông báo về an toàn tài khoản của bạn", "Zalo sent an account safety notice")
                  : !title.isEmpty() ? title
                  : (!desc.isEmpty() ? desc : unsupportedText());
        item.setExtra({{"desc", desc == item.text ? QString() : desc}, {"domain", QString()}, {"template", true}});
        label = item.text;
    } else {
        item.setMessageType(Models::MessageType::System);
        if (webType == 6) {
            item.text = title.contains(QLatin1String("created"), Qt::CaseInsensitive)
                            ? L("Bạn vừa tạo nhóm", "You just created the group")
                            : L("Bạn đã trở thành thành viên của nhóm", "You became a member of the group");
        } else if (webType == 19) {
            item.text = L("Bạn được bổ nhiệm làm trưởng nhóm", "You were appointed as the group owner");
        } else if (webType == 34) {
            item.text = L("Zalo gửi thông báo về an toàn tài khoản của bạn", "Zalo sent an account safety notice");
        } else if (!title.isEmpty()) {
            item.text = title;
        } else {
            item.text = unsupportedText();
        }
        label = item.text;
    }
}

bool MessageParser::handleTodo() {
    if (type != QLatin1String("chat.todo")) return false;
    const QJsonValue rawMessage = obj.value("message");
    QString text = rawMessage.isString() ? rawMessage.toString() : rawMessage.toObject().value("message").toString();
    if (text.isEmpty()) text = obj.value("title").toString();
    if (text.isEmpty()) text = obj.value("description").toString();
    item.setMessageType(Models::MessageType::System);
    item.text = text.isEmpty() ? L("Nhắc nhở", "Reminder") : text;
    const QString topicId = idOf(objParams.value("topicId").isUndefined() ? objParams.value("id") : objParams.value("topicId"));
    if (!topicId.isEmpty()) item.insertExtra(QStringLiteral("reminderEventId"), topicId);
    label = item.text;
    return true;
}

bool MessageParser::handleRecommended() {
    if (!isRecommendedType()) return false;
    const QJsonValue action = obj.value("action");
    if (jsonStringIs(action, QLatin1StringView("recommened.misscall"))) {
        callLogItem(true);
    } else if (jsonStringIs(action, QLatin1StringView("recommened.calltime"))
               || jsonStringIs(action, QLatin1StringView("recommened.calling"))
               || jsonStringIs(action, QLatin1StringView("recommened.receivecall"))) {
        callLogItem(false);
    } else if (jsonStringIs(action, QLatin1StringView("recommened.user"))
               || jsonStringIs(action, QLatin1StringView("recommened.vip"))) {
        recommendedCard();
    } else if (isGroupCallStartTitle(obj.value("title").toString())) {
        applyGroupCallCard(item, label, false, english, idOf(objParams.value(QLatin1String("callId"))),
                           item.isMine ? c.myUid() : uidFrom,
                           objParams.value(QLatin1String("type")).toInt() == 1);
    } else {
        recommendedLink();
    }
    return true;
}

void MessageParser::recommendedCard() {
    item.setMessageType(Models::MessageType::Card);
    item.text = obj.value("title").toString();
    item.setMediaUrl(obj.value("thumb").toString());
    const QJsonObject desc = parseNestedJsonObject(obj.value(QLatin1String("description")));
    const QJsonValue params = obj.value("params");
    QString uid = params.isString() ? params.toString() : idOf(params);
    if (uid.startsWith('{')) uid = idOf(objParams.value("uid"));
    item.setHref(obj.value("href").toString());
    item.setExtra({{"uid", uid}, {"phone", jsonStr(desc.value("phone"))},
                  {"qrCodeUrl", desc.value("qrCodeUrl").toString()},
                  {"official", jsonStringIs(obj.value("action"), QLatin1StringView("recommened.vip"))}});
    if (item.text.isEmpty()) item.text = L("Danh thiếp", "Contact card");
    label = L("[Danh thiếp] ", "[Contact card] ") + item.text;
}

QString MessageParser::linkThumb() const {
    for (const char* key : {"thumb", "thumbUrl"}) {
        const QString v = obj.value(QLatin1String(key)).toString();
        if (!v.isEmpty()) return v;
    }
    for (const char* key : {"thumb", "thumbUrl"}) {
        const QString v = objParams.value(QLatin1String(key)).toString();
        if (!v.isEmpty()) return v;
    }
    return {};
}

QString MessageParser::linkSummary(const QString& title) const {
    const QString v = obj.value(QLatin1String("description")).toString().trimmed();
    return v == title ? QString() : v;
}

void MessageParser::recommendedLink() {
    const QString title = displayServerText(localizedServerNotice(obj.value("title").toString(), english));
    const QString href = linkHrefOf(obj, objParams);
    const QString mediaTitle = objParams.value(QLatin1String("mediaTitle")).toString().trimmed();
    const QString src = objParams.value(QLatin1String("src")).toString().trimmed();
    item.setMessageType(Models::MessageType::Link);
    item.setHref(href);
    item.setMediaUrl(linkThumb());
    item.text = title.isEmpty() ? (mediaTitle.isEmpty() ? href : mediaTitle) : title;
    const QString cardTitle = mediaTitle.isEmpty() ? item.text : mediaTitle;
    item.setExtra({{"desc", linkSummary(cardTitle)},
                  {"domain", src.isEmpty() || src.contains(QLatin1Char('/')) ? QUrl(href).host() : src}});
    if (cardTitle != item.text) item.insertExtra(QStringLiteral("linkTitle"), cardTitle);
    label = L("[Liên kết] ", "[Link] ") + cardTitle;
}

bool MessageParser::handlePoll() {
    if (type != QLatin1String("group.poll") && type != QLatin1String("chat.poll") && !obj.contains("poll_id")) return false;
    const QString action = obj.value("action").toString();
    item.setMessageType(Models::MessageType::Poll);
    const QString q = obj.value("question").toString(objParams.value("question").toString());
    item.text = q.isEmpty() ? L("Cuộc bình chọn", "Poll") : q;
    label = L("[Bình chọn] ", "[Poll] ") + item.text;
    qint64 pollId = jsonInt64(obj.value("poll_id"));
    if (pollId <= 0) pollId = jsonInt64(objParams.value("pollId"));
    if (pollId <= 0) pollId = jsonInt64(objParams.value("poll_id"));
    item.setPollData(QVariantMap{{"poll_id", pollId}, {"question", item.text}, {"loaded", false}});
    if (const QVariantMap view = pollId > 0 ? c.pollView(pollId) : QVariantMap(); !view.isEmpty()) item.setPollData(view);
    const bool created = action.isEmpty() || action == QLatin1String("create");
    const QJsonObject templates = objParams.value("msg").toObject();
    QString vi = templates.value("vi").toString();
    QString en = templates.value("en").toString();
    if (vi.isEmpty()) vi = en;
    if (en.isEmpty()) en = vi;
    const bool anonymousActor = objParams.value("isAnonymous").toBool() && !vi.contains(QStringLiteral("%1$s"))
                                && !en.contains(QStringLiteral("%1$s"));
    QString viText = PollBoard::templateText(vi);
    QString enText = PollBoard::templateText(en);
    viText.remove(QStringLiteral("Có thành viên"));
    enText.remove(QStringLiteral("A member"));
    if (viText.trimmed().isEmpty()) viText = created ? QStringLiteral("tạo cuộc bình chọn mới") : QStringLiteral("cập nhật cuộc bình chọn");
    if (enText.trimmed().isEmpty()) enText = created ? QStringLiteral("created a new poll") : QStringLiteral("updated the poll");
    item.insertExtra(QStringLiteral("pollTextVi"), viText.simplified());
    item.insertExtra(QStringLiteral("pollTextEn"), enText.simplified());
    item.insertExtra(QStringLiteral("pollAnonActor"), anonymousActor);
    if (!created) item.insertExtra(QStringLiteral("pollEvent"), action);
    return true;
}

bool MessageParser::handleContact() {
    if (type != QLatin1String("chat.contact") && msg.value("msgType").toInt() != 6 && !obj.contains("contactUid")) return false;
    item.setMessageType(Models::MessageType::Card);
    const QString uid = idOf(obj.value("contactUid"));
    QString cName = obj.value("contactName").toString();
    if (cName.isEmpty()) cName = c.displayName(uid);
    item.text = cName.isEmpty() ? L("Danh thiếp", "Contact card") : cName;
    item.setMediaUrl(c.avatar(uid));
    item.setExtra({{"uid", uid}, {"phone", jsonStr(obj.value("phone"))},
                  {"qrCodeUrl", obj.value("qrCodeUrl").toString()}});
    label = L("[Danh thiếp] ", "[Contact Card] ") + item.text;
    return true;
}

void MessageParser::handleUnknown() {
    item.text = displayServerText(localizedServerNotice(obj.value("title").toString(), english));
    if (item.text.isEmpty()) item.text = displayServerText(localizedServerNotice(obj.value("description").toString(), english));
    if (item.text.isEmpty())
        item.text = L("[Tin nhắn chưa hỗ trợ ở phiên bản hiện tại]", "[Message not supported in this version]");
    label = item.text;
}

void MessageParser::finalize(QString* preview) {
    if (type == QLatin1String("chat.undo") || type == QLatin1String("chat.delete.everyone")) {
        const bool undo = type == QLatin1String("chat.undo");
        applyRecalled(&item, recalledText(!undo, english),
                      undo ? QStringLiteral("undo") : QStringLiteral("delete"), true);
        label = item.text;
    }
    if (item.type() == Models::MessageType::Text && isGroupCallEndedText(item.text)) {
        applyGroupCallCard(item, label, true, english);
    }

    const QJsonArray rawMentions = msg.value("mentions").toArray();
    if (!rawMentions.isEmpty()) {
        for (const QJsonValue& v : rawMentions) {
            const QJsonObject m = v.toObject();
            Models::MessageMention mention;
            mention.uid = idOf(m.value("uid"));
            mention.pos = m.value("pos").toInt(-1);
            mention.len = m.value("len").toInt();
            if (mention.pos >= 0 && mention.len > 0 && mention.pos + mention.len <= item.text.size()) {
                item.mutableMentions().append(mention);
            }
        }
    }

    item.isE2EE = msg.value(QLatin1String("e2eeStatus")).toInt() > 0 || msg.value(QLatin1String("e2ee")).toBool()
        || msg.contains(QLatin1String("e2eeExt")) || type == QLatin1String("chat.e2ee.replace")
        || (msg.contains(QLatin1String("params")) && msg.value(QLatin1String("params")).toString().contains(QLatin1String("e2ee")));
    if (item.isE2EE && item.type() == Models::MessageType::Text
        && (item.text.trimmed().isEmpty() || Models::isEncryptedPayload(item.text))) {
        item.text = L("Tin nhắn này được mã hóa đầu cuối nên chưa hiển thị được trên Zalos.",
                      "This message is end-to-end encrypted, so Zalos can't show it yet.");
        label = item.text;
    }

    if (preview) {
        constexpr qsizetype kPreviewChars = 200;
        QString compact = label.simplified();
        *preview = leftWhole(compact, kPreviewChars);
    }
    if (const qint64 expireOn = Offline::ZaloOfflineStore::expiryOf(msg, item.ts); expireOn > 0) {
        item.insertExtra(QStringLiteral("expireOn"), expireOn);
        item.setExpireOn(expireOn);
    } else if (item.extra().contains(QStringLiteral("expireOn"))) {
        item.setExpireOn(item.extra().value(QStringLiteral("expireOn")).toLongLong());
    }

    auto hasFw = [](const QJsonValue& v) {
        if (v.isUndefined() || v.isNull()) return false;
        if (v.isString()) {
            const QString s = v.toString();
            if (s.isEmpty() || !s.contains(QLatin1String("fw"))) return false;
            return parseNestedJsonObject(v).contains(QLatin1String("fw"));
        }
        return v.isObject() && v.toObject().contains(QLatin1String("fw"));
    };
    item.isForwarded = hasFw(msg.value(QLatin1String("decorLog"))) || hasFw(msg.value(QLatin1String("reference")))
        || msg.contains(QLatin1String("forwardRefLog")) || msg.value(QLatin1String("isForward")).toBool();

    const QString snapshotReaction = parseReactionSnapshot(msg);
    if (!snapshotReaction.isEmpty()) item.reaction = snapshotReaction;

    const QJsonArray rawSeenUids = msg.value(QLatin1String("seenUids")).toArray();
    if (!rawSeenUids.isEmpty()) {
        mergeSeenUids(&item.mutableSeenUids(), rawSeenUids);
    }
    if (!item.seenUids().isEmpty() && item.isMine && item.statusKind() == Models::MessageStatus::None) {
        item.setStatus(Models::MessageStatus::Seen);
    }

    if (!item.isMine && item.hasExtras()) item.sanitizeRemoteReferences();
}

}
