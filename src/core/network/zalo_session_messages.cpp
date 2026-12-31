#include "zalo_session.h"
#include "zalo_session_internal.h"
#include "base/json_view.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace Zalos::Core::Network {

void ZaloSession::fetchCloudHistory(const QString& threadId, bool isMyCloud, const QString& beforeMsgId, int count,
                                    Callback cb, bool useOldStorage) {
    const bool hasCursor = !beforeMsgId.isEmpty() && beforeMsgId != QLatin1String("0");
    const QString globalMsgId = useOldStorage
        ? (hasCursor ? beforeMsgId : QStringLiteral("9223372036854775808"))
        : (hasCursor ? beforeMsgId : QStringLiteral("0"));
    QJsonObject params{
        {"groupId", threadId},
        {"globalMsgId", globalMsgId},
        {"count", count},
        {"msgIds", QJsonArray()},
        {"imei", m_imei},
        {"src", (!useOldStorage && !hasCursor) ? 1 : 3},
    };
    if (isMyCloud) params["isOA"] = 1;
    sendApi("group_cloud_message", useOldStorage ? "/api/cm/getoldv2" : "/api/cm/getrecentv2", false, params, cb,
            {{"nretry", "0"}}, -1);
}

void ZaloSession::sendQuote(const QString& threadId, bool isGroup, const QString& text, const QJsonObject& quoted,
                            Callback cb, const QString& cliMsgId, const QJsonArray& styles,
                            const QJsonArray& mentions, qint64 ttl, int urgency) {
    const QJsonValue content = quoted.value("content");
    QString qmsgOwner = quoted.value("uidFrom").toVariant().toString();
    if (qmsgOwner.isEmpty() || qmsgOwner == QLatin1String("0")) {
        qmsgOwner = !m_uid.isEmpty() ? m_uid : (!isGroup ? threadId : QStringLiteral("0"));
    }
    const QJsonValue qmsgId = quoted.value("msgId");
    QJsonValue qmsgCliId = quoted.value("cliMsgId");
    const QString qmsgCliIdStr = qmsgCliId.toVariant().toString();
    if (qmsgCliIdStr.isEmpty() || qmsgCliIdStr == QLatin1String("0")) {
        qmsgCliId = qmsgId;
    }
    QJsonObject params{
        {"message", text},
        {"clientId", cliMsgId.isEmpty() ? QDateTime::currentMSecsSinceEpoch() : cliMsgId.toLongLong()},
        {"qmsgOwner", qmsgOwner},
        {"qmsgId", qmsgId},
        {"qmsgCliId", qmsgCliId},
        {"qmsgType", clientMessageType(quoted.value("msgType").toString())},
        {"qmsgTs", quoted.value("ts")},
        {"qmsg", content.isString() ? content.toString() : QString()},
        {"qmsgTTL", quoted.value("ttl").toInt(0)},
        {"ttl", ttl},
    };
    if (isGroup) {
        QJsonObject attach;
        if (content.isObject()) {
            attach = content.toObject();
            attach["thumbUrl"] = attach.value("thumb");
            attach["oriUrl"] = attach.value("href");
            attach["normalUrl"] = attach.value("href");
        } else if (quoted.value("propertyExt").isObject()) {
            attach = quoted.value("propertyExt").toObject();
        }
        params["grid"] = threadId;
        params["visibility"] = 0;
        params["qmsgAttach"] = compactJson(attach);
        if (const QString info = Detail::mentionInfoJson(mentions, text.size()); !info.isEmpty()) params["mentionInfo"] = info;
        if (const QString props = textPropertiesJson(styles); !props.isEmpty()) params["textProperties"] = props;
        applyUrgency(params, urgency);
        apiPost("group", "/api/group/quote", params, cb);
    } else {
        params["toid"] = threadId;
        params["imei"] = m_imei;
        if (const QString props = textPropertiesJson(styles); !props.isEmpty()) params["textProperties"] = props;
        applyUrgency(params, urgency);
        apiPost("chat", "/api/message/quote", params, cb);
    }
}

QString ZaloSession::textPropertiesJson(const QJsonArray& styles) {
    QJsonArray valid;
    for (const QJsonValue& v : styles) {
        const QJsonObject o = v.toObject();
        const int start = o.value("start").toInt(-1);
        const int len = o.value("len").toInt();
        const QString st = o.value("st").toString();
        if (start < 0 || len <= 0 || st.isEmpty()) continue;
        valid.append(QJsonObject{{"start", start}, {"len", len}, {"st", st}});
    }
    if (valid.isEmpty()) return {};
    return QString::fromUtf8(QJsonDocument(QJsonObject{{"styles", valid}, {"ver", 0}}).toJson(QJsonDocument::Compact));
}

void ZaloSession::sendText(const QString& threadId, bool isGroup, const QString& text, Callback cb,
                           const QString& cliMsgId, const QJsonArray& styles, qint64 ttl, int urgency) {
    const qint64 clientId = cliMsgId.isEmpty() ? QDateTime::currentMSecsSinceEpoch() : cliMsgId.toLongLong();
    QJsonObject params{{"message", text}, {"clientId", clientId}, {"ttl", ttl}};
    const QString props = textPropertiesJson(styles);
    if (!props.isEmpty()) params.insert("textProperties", props);
    applyUrgency(params, urgency);
    if (isGroup) {
        params.insert("visibility", 0);
        params.insert("grid", threadId);
        apiPost("group", "/api/group/sendmsg", params, cb, {{"nretry", "0"}});
    } else {
        params.insert("imei", m_imei);
        params.insert("toid", threadId);
        apiPost("chat", "/api/message/sms", params, cb, {{"nretry", "0"}});
    }
}

void ZaloSession::sendReactSeen(const QString& threadId, bool isGroup, const QStringList& reactionIds, Callback cb) {
    if (threadId.isEmpty() || reactionIds.isEmpty()) return;
    QJsonArray infos;
    for (const QString& id : reactionIds) {
        QJsonObject info{{"msgIds", QJsonArray{id}}};
        info.insert(isGroup ? QStringLiteral("groupId") : QStringLiteral("uid"), threadId);
        infos.append(info);
    }
    apiPost("reaction", isGroup ? "/api/group/react_seen" : "/api/message/react_seen",
            QJsonObject{{"seenInfos", infos}, {"imei", m_imei}}, cb);
}

void ZaloSession::addReaction(const QString& threadId, bool isGroup, const QJsonObject& msg, const QString& rIcon,
                              int rType, Callback cb) {
    const QString mType = msg.value("msgType").toString();
    const int reactMsgType = (mType == "chat.sticker" || msg.contains("stickerId")) ? 5 : 1;
    const QJsonObject message{
        {"rMsg", QJsonArray{QJsonObject{{"gMsgID", msg.value("msgId").toVariant().toLongLong()},
                                        {"cMsgID", msg.value("cliMsgId").toVariant().toLongLong()},
                                        {"msgType", reactMsgType}}}},
        {"rIcon", rIcon},
        {"rType", rType},
        {"source", 6},
    };
    QJsonObject params{
        {"react_list", QJsonArray{QJsonObject{{"message", compactJson(message)},
                                              {"clientId", QDateTime::currentMSecsSinceEpoch()}}}},
    };
    if (isGroup) {
        params["grid"] = threadId;
        params["imei"] = m_imei;
    } else {
        params["toid"] = threadId;
    }
    apiPost("reaction", isGroup ? "/api/group/reaction" : "/api/message/reaction", params, cb);
}

void ZaloSession::undoMessage(const QString& threadId, bool isGroup, const QJsonObject& msg, Callback cb) {
    QJsonObject params{
        {"msgId", msg.value("msgId")},
        {"clientId", QDateTime::currentMSecsSinceEpoch()},
        {"cliMsgIdUndo", msg.value("cliMsgId")},
    };
    if (isGroup) {
        params["grid"] = threadId;
        params["visibility"] = 0;
        params["imei"] = m_imei;
    } else {
        params["toid"] = threadId;
    }
    if (isGroup) apiPost("group", "/api/group/undomsg", params, cb);
    else apiPost("chat", "/api/message/undo", params, cb);
}

void ZaloSession::undoMessages(const QString& threadId, bool isGroup, const QJsonArray& msgs, Callback cb) {
    apiPost(isGroup ? "group" : "chat", isGroup ? "/api/group/multi_undomsg" : "/api/message/multi_undo",
            QJsonObject{{isGroup ? "grid" : "toid", threadId}, {"msgs", msgs}}, cb);
}

qint64 ZaloSession::recallWindowMs() const {
    return m_serverSettings.value("chat").toObject().value("time_undomsg").toVariant().toLongLong() * 1000;
}

void ZaloSession::deleteMessage(const QString& threadId, bool isGroup, const QJsonObject& msg, bool onlyMe,
                                Callback cb) {
    QString owner = msg.value("uidFrom").toVariant().toString();
    if (owner == "0") owner = m_uid;
    QJsonObject params{
        {isGroup ? "grid" : "toid", threadId},
        {"cliMsgId", QDateTime::currentMSecsSinceEpoch()},
        {"msgs", QJsonArray{QJsonObject{{"cliMsgId", msg.value("cliMsgId").toVariant().toString()},
                                        {"globalMsgId", msg.value("msgId").toVariant().toString()},
                                        {"ownerId", owner},
                                        {"destId", threadId}}}},
        {"onlyMe", onlyMe ? 1 : 0},
    };
    if (!isGroup) params["imei"] = m_imei;
    if (isGroup) apiPost("group", "/api/group/deletemsg", params, cb);
    else apiPost("chat", "/api/message/delete", params, cb);
}

void ZaloSession::sendSeen(const QString& threadId, bool isGroup, const QJsonArray& msgs, Callback cb) {
    if (msgs.isEmpty() || threadId.isEmpty()) return;
    auto flag = [](const QJsonValue& v) { return v.isUndefined() || v.isNull() ? -1 : 0; };
    QJsonArray data;
    QJsonArray msgIds;
    for (const QJsonValue& v : msgs) {
        const QJsonObject m = v.toObject();
        const QString idTo = m.value("idTo").toVariant().toString();
        const QString msgId = m.value("msgId").toVariant().toString();
        bool ok = false;
        qint64 numId = msgId.toLongLong(&ok);
        if (ok && numId > 0) {
            msgIds.append(numId);
        }
        qint64 ts = m.value("ts").toVariant().toLongLong();
        if (ts <= 0) ts = m.value("sendDttm").toVariant().toLongLong();
        if (ts <= 0) ts = -1;
        data.append(QJsonObject{
            {"cmi", m.value("cliMsgId").toVariant().toString()},
            {"gmi", msgId},
            {"si", m.value("uidFrom").toVariant().toString()},
            {"di", isGroup || idTo != m_uid ? idTo : QStringLiteral("0")},
            {"mt", m.value("msgType").toString()},
            {"st", flag(m.value("st"))},
            {"at", flag(m.value("at"))},
            {"cmd", flag(m.value("cmd"))},
            {"ts", ts},
        });
    }
    QJsonObject infos{{"data", data}, {isGroup ? "grid" : "senderId", threadId}};
    QJsonObject params{{"msgInfos", compactJson(infos)}};
    if (isGroup) params["imei"] = m_imei;
    if (isGroup) apiPost("group", "/api/group/seenv2", params, cb, {{"nretry", "0"}});
    else apiPost("chat", "/api/message/seenv2", params, cb, {{"nretry", "0"}});

    if (!msgIds.isEmpty()) {
        QJsonObject v1Params;
        v1Params.insert("msg_ids", msgIds);
        auto noop = [](bool, const QJsonValue&, const QString&, int) {};
        if (isGroup) {
            v1Params.insert("grid", threadId.toLongLong());
            apiPost("group", "/api/group/seen", v1Params, noop, {{"nretry", "0"}});
        } else {
            v1Params.insert("senderId", threadId.toLongLong());
            apiPost("chat", "/api/message/seen", v1Params, noop, {{"nretry", "0"}});
        }
    }
}

void ZaloSession::sendTyping(const QString& threadId, bool isGroup, Callback cb) {
    QJsonObject params{{isGroup ? "grid" : "toid", threadId}, {"imei", m_imei}};
    if (!isGroup) params["destType"] = 3;
    if (isGroup) apiPost("group", "/api/group/typing", params, cb);
    else apiPost("chat", "/api/message/typing", params, cb);
}

void ZaloSession::fetchMsgStatus(const QString& threadId, bool isGroup, const QStringList& memberIds, Callback cb) {
    QJsonObject item{{"tId", threadId}};
    if (isGroup) {
        QJsonArray ids;
        for (const QString& id : memberIds) ids.append(id);
        item.insert(QStringLiteral("ids"), ids);
    }
    apiPost(isGroup ? "group" : "chat", isGroup ? "/api/group/getStatusMsg" : "/api/message/getStatusMsg",
            {{"data", QJsonArray{item}}}, cb);
}

void ZaloSession::sendLink(const QString& threadId, bool isGroup, const QString& text, const QJsonObject& preview,
                           Callback cb, const QString& cliMsgId, qint64 ttl) {
    const qint64 clientId = cliMsgId.isEmpty() ? QDateTime::currentMSecsSinceEpoch() : cliMsgId.toLongLong();
    QJsonObject params{
        {"msg", text},
        {"href", preview.value("href")},
        {"src", preview.value("src")},
        {"title", preview.value("title")},
        {"desc", preview.value("desc")},
        {"thumb", preview.value("thumb")},
        {"type", 2},
        {"media", compactJson(preview.value("media").toObject())},
        {"ttl", ttl},
        {"clientId", clientId},
    };
    if (isGroup) {
        params["grid"] = threadId;
        params["imei"] = m_imei;
        apiPost("group", "/api/group/sendlink", params, cb, {{"nretry", "0"}});
    } else {
        params["toId"] = threadId;
        params["mentionInfo"] = "";
        apiPost("chat", "/api/message/link", params, cb, {{"nretry", "0"}});
    }
}

void ZaloSession::sendMention(const QString& groupId, const QString& text, const QJsonArray& mentions, Callback cb,
                              const QString& cliMsgId, const QJsonArray& styles, qint64 ttl, int urgency) {
    const QString mentionInfo = Detail::mentionInfoJson(mentions, text.size());
    if (mentionInfo.isEmpty()) {
        sendText(groupId, true, text, cb, cliMsgId, styles, ttl, urgency);
        return;
    }
    const qint64 clientId = cliMsgId.isEmpty() ? QDateTime::currentMSecsSinceEpoch() : cliMsgId.toLongLong();
    QJsonObject params{{"message", text}, {"clientId", clientId},
                       {"mentionInfo", mentionInfo},
                       {"visibility", 0}, {"ttl", ttl}, {"grid", groupId}};
    if (const QString props = textPropertiesJson(styles); !props.isEmpty()) params.insert("textProperties", props);
    applyUrgency(params, urgency);
    apiPost("group", "/api/group/mention", params, cb, {{"nretry", "0"}});
}

void ZaloSession::sendDelivered(const QString& threadId, bool isGroup, const QJsonArray& msgs, Callback cb) {
    if (msgs.isEmpty()) return;
    auto flag = [](const QJsonValue& v) { return v.isUndefined() || v.isNull() ? -1 : 0; };
    QJsonArray data;
    for (const QJsonValue& v : msgs) {
        const QJsonObject m = v.toObject();
        const QString idTo = m.value("idTo").toVariant().toString();
        data.append(QJsonObject{
            {"cmi", m.value("cliMsgId").toVariant().toString()},
            {"gmi", m.value("msgId").toVariant().toString()},
            {"si", m.value("uidFrom").toVariant().toString()},
            {"di", idTo == m_uid ? QStringLiteral("0") : idTo},
            {"mt", m.value("msgType").toString()},
            {"st", flag(m.value("st"))},
            {"at", flag(m.value("at"))},
            {"cmd", flag(m.value("cmd"))},
            {"ts", m.value("ts").isUndefined() || m.value("ts").isNull() ? -1 : 0},
        });
        if (data.size() >= 50) break;
    }
    QJsonObject infos{{"seen", 0}, {"data", data}};
    if (isGroup) infos["grid"] = threadId;
    QJsonObject params{{"msgInfos", compactJson(infos)}};
    if (isGroup) params["imei"] = m_imei;
    if (isGroup) apiPost("group", "/api/group/deliveredv2", params, cb);
    else apiPost("chat", "/api/message/deliveredv2", params, cb);
}

void ZaloSession::sendContactCard(const QString& threadId, bool isGroup, const QString& contactId,
                                 const QString& qrCodeUrl, const QString& phone, const QString& cliMsgId, Callback cb) {
    QJsonObject msgInfo{{"contactUid", contactId}, {"qrCodeUrl", qrCodeUrl}};
    if (!phone.isEmpty()) msgInfo.insert("phone", phone);
    QJsonObject params{{"ttl", 0},
                       {"msgType", 6},
                       {"clientId", cliMsgId.isEmpty() ? QString::number(QDateTime::currentMSecsSinceEpoch()) : cliMsgId},
                       {"msgInfo", compactJson(msgInfo)}};
    if (isGroup) {
        params["grid"] = threadId;
        params["visibility"] = 0;
        apiPost("file", "/api/group/forward", params, cb);
    } else {
        params["toId"] = threadId;
        params["imei"] = m_imei;
        apiPost("file", "/api/message/forward", params, cb);
    }
}

int ZaloSession::clientMessageType(const QString& msgType) {
    static const QHash<QString, int> kClientTypes{
        {"webchat", 1}, {"chat.voice", 31}, {"chat.photo", 32}, {"chat.sticker", 36}, {"chat.doodle", 37},
        {"chat.recommended", 38}, {"chat.link", 38}, {"chat.video.msg", 44}, {"share.file", 46},
        {"chat.gif", 49}, {"chat.location.new", 43},
    };
    return kClientTypes.value(msgType, 1);
}

void ZaloSession::createPoll(const QString& groupId, const QString& question, const QStringList& options,
                             const QVariantMap& settings, Callback cb) {
    QJsonArray optArr;
    for (const QString& opt : options) {
        const QString trimmed = opt.trimmed();
        if (!trimmed.isEmpty()) {
            optArr.append(trimmed);
        }
    }
    const QJsonObject params{
        {"group_id", groupId},
        {"question", question},
        {"options", optArr},
        {"expired_time", settings.value("expiredTime").toLongLong()},
        {"pinAct", settings.value("pinAct").toBool()},
        {"allow_multi_choices", settings.value("allowMultiChoices").toBool()},
        {"allow_add_new_option", settings.value("allowAddNewOption").toBool()},
        {"is_hide_vote_preview", settings.value("hideVotePreview").toBool()},
        {"is_anonymous", settings.value("isAnonymous").toBool()},
        {"poll_type", 0},
        {"src", 1},
        {"imei", m_imei}
    };
    apiPost("group", "/api/poll/create", params, cb);
}

void ZaloSession::votePoll(qint64 pollId, const QList<int>& optionIds, Callback cb) {
    QJsonArray optArr;
    for (int id : optionIds) {
        optArr.append(id);
    }
    const QJsonObject params{
        {"poll_id", pollId},
        {"option_ids", optArr},
        {"imei", m_imei}
    };
    apiGet("group", "/api/poll/vote", params, cb);
}

void ZaloSession::addPollOptions(qint64 pollId, const QJsonArray& newOptions, const QList<int>& votedOptionIds, Callback cb) {
    QJsonArray votedArr;
    for (int id : votedOptionIds) votedArr.append(id);
    const QJsonObject params{
        {"poll_id", pollId},
        {"new_options", compactJsonArray(newOptions)},
        {"voted_option_ids", votedArr},
    };
    apiGet("group", "/api/poll/option/add", params, cb);
}

void ZaloSession::sharePoll(qint64 pollId, Callback cb) {
    apiPost("group", "/api/poll/share", {{"poll_id", pollId}, {"imei", m_imei}}, cb);
}

void ZaloSession::lockPoll(qint64 pollId, Callback cb) {
    const QJsonObject params{
        {"poll_id", pollId},
        {"imei", m_imei}
    };
    apiPost("group", "/api/poll/end", params, cb);
}

void ZaloSession::fetchPollDetail(qint64 pollId, Callback cb) {
    apiPost("group", "/api/poll/detail", {{"poll_id", pollId}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchGroupPins(const QString& groupId, qint64 boardVersion, Callback cb) {
    apiGet("group_board", "/api/board/pin/list", {{"groupId", groupId}, {"boardVersion", boardVersion}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchGroupBoardList(const QString& groupId, Callback cb) {
    apiGet("group_board", "/api/board/list",
           {{"group_id", groupId}, {"board_type", 0}, {"page", 0}, {"count", 50},
            {"last_id", 0}, {"last_type", 0}, {"imei", m_imei}}, cb);
}

void ZaloSession::createGroupPin(const QString& groupId, const QJsonObject& topic, Callback cb) {
    QJsonObject params{{"grid", groupId},
                       {"type", topic.value("type").toInt(2)},
                       {"color", topic.value("color").toInt(-16777216)},
                       {"emoji", topic.value("emoji").toString()},
                       {"startTime", -1},
                       {"duration", -1},
                       {"params", compactJson(topic.value("params").toObject())},
                       {"pinAct", 1},
                       {"repeat", 0},
                       {"src", -1},
                       {"imei", m_imei}};
    apiPost("group_board", "/api/board/topic/createv2", params, cb);
}

void ZaloSession::unpinGroupPins(const QString& groupId, const QJsonArray& topics, qint64 boardVersion, Callback cb) {
    if (topics.size() == 1) {
        apiGet("group_board", "/api/board/unpinv2",
               {{"grid", groupId}, {"imei", m_imei}, {"topic", topics.first()}, {"boardVersion", boardVersion}}, cb);
    } else {
        apiGet("group_board", "/api/board/multi_unpin", {{"grid", groupId}, {"topics", topics}, {"boardVersion", boardVersion}}, cb);
    }
}

void ZaloSession::reorderGroupPins(const QString& groupId, const QJsonArray& topics, qint64 boardVersion, Callback cb) {
    apiPost("group_board", "/api/board/pin/update", {{"groupId", groupId}, {"topics", topics}, {"boardVersion", boardVersion}}, cb);
}

void ZaloSession::createReminder(const QString& threadId, bool isGroup, const QString& title, const QString& emoji,
                                 qint64 startTime, int repeat, Callback cb) {
    const QString glyph = emoji.isEmpty() ? QStringLiteral("⏰") : emoji;
    const qint64 when = startTime > 0 ? startTime : QDateTime::currentMSecsSinceEpoch();
    if (isGroup) {
        QJsonObject params{{"grid", threadId}, {"type", 0}, {"color", -16245706}, {"emoji", glyph},
                           {"startTime", when}, {"duration", -1},
                           {"params", compactJson(QJsonObject{{"title", title}})},
                           {"repeat", repeat}, {"src", 1}, {"imei", m_imei}, {"pinAct", 0}};
        apiPost("group_board", "/api/board/topic/createv2", params, cb);
        return;
    }
    const QJsonObject objectData{{"toUid", threadId}, {"type", 0}, {"color", -16245706}, {"emoji", glyph},
                                 {"startTime", when}, {"duration", -1},
                                 {"params", QJsonObject{{"title", title}}}, {"needPin", false},
                                 {"repeat", repeat}, {"creatorUid", m_uid}, {"src", 1}};
    apiPost("group_board", "/api/board/oneone/create",
            {{"objectData", compactJson(objectData)}, {"imei", m_imei}}, cb);
}

void ZaloSession::listReminders(const QString& threadId, bool isGroup, Callback cb) {
    const QJsonObject objectData = isGroup
        ? QJsonObject{{"group_id", threadId}, {"board_type", 1}, {"page", 1}, {"count", 20}, {"last_id", 0}, {"last_type", 0}}
        : QJsonObject{{"uid", threadId}, {"board_type", 1}, {"page", 1}, {"count", 20}, {"last_id", 0}, {"last_type", 0}};
    QJsonObject params{{"objectData", compactJson(objectData)}};
    if (isGroup) params.insert("imei", m_imei);
    apiGet("group_board", isGroup ? "/api/board/listReminder" : "/api/board/oneone/list", params, cb, true);
}

void ZaloSession::removeReminder(const QString& threadId, bool isGroup, const QString& reminderId, Callback cb) {
    if (isGroup) {
        apiPost("group_board", "/api/board/topic/remove",
                {{"grid", threadId}, {"topicId", reminderId}, {"imei", m_imei}}, cb);
        return;
    }
    apiPost("group_board", "/api/board/oneone/remove", {{"uid", threadId}, {"reminderId", reminderId}}, cb);
}

void ZaloSession::createNote(const QString& groupId, const QString& title, bool pin, Callback cb) {
    QJsonObject params{{"grid", groupId}, {"type", 0}, {"color", -16777216}, {"emoji", QString()},
                       {"startTime", -1}, {"duration", -1},
                       {"params", compactJson(QJsonObject{{"title", title}})},
                       {"repeat", 0}, {"src", 1}, {"imei", m_imei}, {"pinAct", pin ? 1 : 0}};
    apiPost("group_board", "/api/board/topic/createv2", params, cb);
}

void ZaloSession::editReminder(const QString& threadId, bool isGroup, const QString& reminderId, const QString& title,
                               const QString& emoji, qint64 startTime, int repeat, Callback cb) {
    const QString glyph = emoji.isEmpty() ? QStringLiteral("⏰") : emoji;
    if (isGroup) {
        QJsonObject params{{"grid", threadId}, {"type", 0}, {"color", -16245706}, {"emoji", glyph},
                           {"startTime", startTime}, {"duration", -1},
                           {"params", compactJson(QJsonObject{{"title", title}})},
                           {"topicId", reminderId}, {"repeat", repeat}, {"imei", m_imei}, {"pinAct", 2}};
        apiPost("group_board", "/api/board/topic/updatev2", params, cb);
        return;
    }
    const QJsonObject objectData{{"toUid", threadId}, {"type", 0}, {"color", -16245706}, {"emoji", glyph},
                                 {"startTime", startTime}, {"duration", -1},
                                 {"params", QJsonObject{{"title", title}}}, {"needPin", false},
                                 {"reminderId", reminderId}, {"repeat", repeat}};
    apiPost("group_board", "/api/board/oneone/update", {{"objectData", compactJson(objectData)}}, cb);
}

void ZaloSession::fetchReminderDetail(const QString& reminderId, Callback cb) {
    apiGet("group_board", "/api/board/topic/getReminder", {{"eventId", reminderId}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchReminderResponses(const QString& reminderId, Callback cb) {
    apiGet("group_board", "/api/board/topic/listResponseEvent", {{"eventId", reminderId}}, cb);
}

void ZaloSession::respondReminder(const QString& groupId, const QString& reminderId, int response, Callback cb) {
    apiPost("group_board", "/api/board/topic/updateEventResponse",
            {{"grid", groupId}, {"type", response}, {"eventId", reminderId}, {"imei", m_imei}}, cb);
}

void ZaloSession::editNote(const QString& groupId, const QString& topicId, const QString& title, Callback cb) {
    QJsonObject params{{"grid", groupId}, {"type", 0}, {"color", -16777216}, {"emoji", QString()},
                       {"startTime", -1}, {"duration", -1},
                       {"params", compactJson(QJsonObject{{"title", title}})},
                       {"topicId", topicId}, {"repeat", 0}, {"imei", m_imei}, {"pinAct", 2}};
    apiPost("group_board", "/api/board/topic/updatev2", params, cb);
}

void ZaloSession::fetchFriendPins(const QString& userId, qint64 version, Callback cb) {
    apiGet("friend_board", "/api/friendboard/list", {{"conversationId", userId}, {"version", version}, {"imei", m_imei}}, cb);
}

void ZaloSession::createFriendPin(const QString& userId, const QJsonObject& topic, qint64 version, Callback cb) {
    QJsonObject t = topic;
    t.insert("params", compactJson(topic.value("params").toObject()));
    t.insert("src", -1);
    t.insert("pinAct", 1);
    apiGet("friend_board", "/api/friendboard/create",
           {{"conversationId", userId}, {"topic", t}, {"version", version}, {"lang", m_language}}, cb);
}

void ZaloSession::unpinFriendPins(const QString& userId, const QJsonArray& topics, qint64 version, Callback cb) {
    apiGet("friend_board", "/api/friendboard/multi_unpin",
           {{"conversationId", userId}, {"topics", topics}, {"version", version}, {"lang", m_language}}, cb);
}

void ZaloSession::reorderFriendPins(const QString& userId, const QJsonArray& topics, qint64 version, Callback cb) {
    apiGet("friend_board", "/api/friendboard/reorder",
           {{"conversationId", userId}, {"topics", topics}, {"version", version}, {"lang", m_language}}, cb);
}

}
