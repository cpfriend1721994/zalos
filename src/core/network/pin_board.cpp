#include "pin_board.h"

#include "base/json_view.h"
#include "base/url_policy.h"
#include "zalo_session.h"

#include <QJsonDocument>
#include <QPointer>
#include <QSet>

namespace Zalos::Core::Network {

namespace {

constexpr int kStaleBoardVersion = 183;

const QSet<QString>& pinActs() {
    static const QSet<QString> acts{"pin_topic", "unpin_topic", "update_pin_topic", "reorder_pin_topic"};
    return acts;
}

}

PinBoard::PinBoard(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

QVariantMap PinBoard::normalizeTopic(const QJsonValue& raw) {
    QJsonObject o = jsonObjectOf(raw);
    const int boardType = o.value("boardType").toVariant().toInt();
    if (o.contains("data") && !o.contains("params")) o = jsonObjectOf(o.value("data"));
    const qint64 pollId = o.value("poll_id").toVariant().toLongLong();
    QString id = jsonIdText(o.contains("id") ? o.value("id") : o.value("topicId"));
    if (id.isEmpty() && pollId > 0) id = QStringLiteral("poll-%1").arg(pollId);
    if (id.isEmpty()) return {};
    int type = (o.contains("type") ? o.value("type") : o.value("topicType")).toVariant().toInt();
    if (type == 0 && (boardType == 3 || pollId > 0)) type = 3;
    const QJsonObject p = jsonObjectOf(o.value("params"));
    QString title = p.value("title").toString();
    if (title.isEmpty()) title = p.value("linkCaption").toString();
    if (title.isEmpty()) title = o.value("question").toString();
    return {{"id", id},
            {"pollId", pollId > 0 ? pollId : p.value("pollId").toVariant().toLongLong()},
            {"type", type},
            {"title", title},
            {"senderUid", jsonIdText(p.value("senderUid"))},
            {"senderName", p.value("senderName").toString()},
            {"msgId", jsonIdText(p.value("global_msg_id"))},
            {"cliMsgId", jsonIdText(p.value("client_msg_id"))},
            {"msgType", p.value("msg_type").toVariant().toInt()},
            {"thumb", UrlPolicy::sanitizeRemoteReference(p.value("thumb").toString())},
            {"href", UrlPolicy::sanitizeRemoteReference(p.value("href").toString())}};
}

QString PinBoard::detailText(const QString& topicId) const {
    return detail(topicId).value(QStringLiteral("text")).toString();
}

QString PinBoard::topicText(const QString& title, int msgType, bool english) const {
    const auto pick = [english](const QString& vi, const QString& en) { return english ? en : vi; };
    QString tag;
    switch (msgType) {
    case 31: tag = pick(QStringLiteral("[Tin nhắn thoại]"), QStringLiteral("[Voice message]")); break;
    case 32: tag = pick(QStringLiteral("[Hình ảnh]"), QStringLiteral("[Photo]")); break;
    case 36: tag = QStringLiteral("[Sticker]"); break;
    case 37: tag = pick(QStringLiteral("[Hình vẽ]"), QStringLiteral("[Doodle]")); break;
    case 43: tag = pick(QStringLiteral("[Vị trí]"), QStringLiteral("[Location]")); break;
    case 44: tag = QStringLiteral("[Video]"); break;
    case 46: tag = QStringLiteral("[File]"); break;
    case 49: tag = QStringLiteral("[GIF]"); break;
    default: break;
    }
    if (tag.isEmpty()) return title.isEmpty() ? pick(QStringLiteral("[Tin nhắn]"), QStringLiteral("[Message]")) : title;
    return title.isEmpty() ? tag : tag + QLatin1Char(' ') + title;
}

QVariantMap PinBoard::detail(const QString& topicId) const {
    QVariantMap out;
    for (const QVariant& v : m_boards.value(m_current).topics) {
        if (v.toMap().value("id").toString() == topicId) out = v.toMap();
    }
    if (out.isEmpty()) return out;
    QString text = out.value("title").toString();
    QString href = out.value("href").toString();
    const QString msgId = out.value("msgId").toString();
    const QJsonObject raw = (m_hooks.rawMessage && !msgId.isEmpty()) ? m_hooks.rawMessage(msgId) : QJsonObject();
    if (!raw.isEmpty()) {
        const QJsonValue content = raw.value("content");
        if (content.isString()) {
            if (!content.toString().isEmpty()) text = content.toString();
        } else {
            const QJsonObject c = content.toObject();
            if (!c.value("title").toString().isEmpty()) text = c.value("title").toString();
            if (!c.value("href").toString().isEmpty()) href = c.value("href").toString();
        }
    }
    const QStringList images = mediaCandidates(out, raw, true);
    href = UrlPolicy::sanitizeRemoteReference(href);
    out.insert("text", text);
    out.insert("image", images.value(0));
    out.insert("images", images);
    out.insert("href", href);
    out.insert("local", !raw.isEmpty());
    return out;
}

QStringList PinBoard::previewUrls(const QString& topicId) const {
    if (topicId.isEmpty()) return {};
    for (const QVariant& v : m_boards.value(m_current).topics) {
        const QVariantMap topic = v.toMap();
        if (topic.value("id").toString() != topicId) continue;
        const QString msgId = topic.value("msgId").toString();
        const QJsonObject raw = (m_hooks.rawMessage && !msgId.isEmpty()) ? m_hooks.rawMessage(msgId) : QJsonObject();
        return mediaCandidates(topic, raw, false);
    }
    return {};
}

QStringList PinBoard::mediaCandidates(const QVariantMap& topic, const QJsonObject& rawMessage, bool preferLarge) {
    QStringList out;
    const auto add = [&out](const QString& url) {
        const QString u = url.trimmed();
        if (UrlPolicy::isWebUrl(u) && !out.contains(u)) out.append(u);
    };
    const int type = topic.value("msgType").toInt();
    const bool picture = type == 32 || type == 37 || type == 49;
    const QJsonValue content = rawMessage.value("content");
    const QJsonObject c = content.isObject() ? content.toObject() : QJsonObject();
    const QJsonObject extra = jsonObjectOf(c.value("params"));
    const auto addLarge = [&]() {
        if (!picture) return;
        for (const char* key : {"hdUrl", "href", "normalUrl", "oriUrl"}) add(c.value(QLatin1String(key)).toString());
        add(extra.value("hd").toString());
        add(topic.value("href").toString());
    };
    const auto addSmall = [&]() {
        for (const char* key : {"thumb", "thumbUrl"}) add(c.value(QLatin1String(key)).toString());
        add(topic.value("thumb").toString());
    };
    if (preferLarge) {
        addLarge();
        addSmall();
    } else {
        addSmall();
        addLarge();
    }
    return out;
}

QVariantList PinBoard::parseList(const QJsonObject& data, bool isGroup, qint64* version, int* limit) {
    QJsonArray items;
    if (isGroup) {
        items = data.value("items").toArray();
        if (items.isEmpty()) items = data.value("topics").toArray();
        if (version) *version = data.value("boardVersion").toVariant().toLongLong();
        if (limit) *limit = data.value("pinLimit").toInt();
    } else {
        items = data.value("data").toArray();
        if (items.isEmpty()) items = data.value("topics").toArray();
        if (version) *version = data.value("version").toVariant().toLongLong();
        if (limit) *limit = data.value("pinLimit").toInt();
    }
    QVariantList out;
    for (const QJsonValue& v : items) {
        const QVariantMap t = normalizeTopic(v);
        if (!t.isEmpty()) out.append(t);
    }
    return out;
}

QJsonObject PinBoard::topicForMessage(const QJsonObject& msg, const QString& myUid, const QString& senderName) {
    QString sender = jsonIdText(msg.value("uidFrom"));
    if (sender.isEmpty() || sender == "0") sender = myUid;
    const QString type = msg.value("msgType").toString();
    QJsonObject params{{"client_msg_id", jsonIdText(msg.value("cliMsgId"))},
                       {"global_msg_id", jsonIdText(msg.value("msgId"))},
                       {"senderUid", sender},
                       {"senderName", senderName},
                       {"msg_type", ZaloSession::clientMessageType(type)}};
    const QJsonValue content = msg.value("content");
    if (content.isString()) {
        params.insert("title", content.toString());
    } else {
        const QJsonObject c = content.toObject();
        if (!c.value("title").toString().isEmpty()) params.insert("title", c.value("title").toString());
        const QString thumb = c.value("thumb").toString();
        if (!thumb.isEmpty()) params.insert("thumb", thumb);
        if (!c.value("href").toString().isEmpty()) params.insert("href", c.value("href").toString());
        if (type == "share.file" && c.value("params").isString()) params.insert("extra", c.value("params").toString());
    }
    return {{"type", kMessageTopic}, {"color", kDefaultColor}, {"emoji", ""}, {"duration", -1}, {"startTime", -1},
            {"repeat", 0}, {"params", params}};
}

void PinBoard::setCurrent(const QString& convId) {
    if (convId == m_current) return;
    m_current = convId;
    emit pinsChanged();
    if (!convId.isEmpty() && !m_boards.value(convId).loaded) load(convId);
}

void PinBoard::reset() {
    dropPendingReplies();
    m_boards.clear();
    m_current.clear();
    emit pinsChanged();
}

void PinBoard::reload() {
    if (!m_current.isEmpty()) load(m_current);
}

void PinBoard::createNote(const QString& title) {
    ZaloSession* s = session();
    const QString conv = m_current;
    if (!s || conv.isEmpty() || title.trimmed().isEmpty()) return;
    if (!isGroup(conv)) {
        notice(t("Ghi chú chỉ dùng trong nhóm", "Notes are only available in groups"));
        return;
    }
    s->createNote(conv, title.trimmed(), true, whileCurrent([this, conv](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) { failNotice("Không thể tạo ghi chú: ", "Couldn't create note: ", error, code); return; }
        notice(t("Đã tạo ghi chú", "Note created"));
        if (conv == m_current) reload();
    }));
}

void PinBoard::editNote(const QString& topicId, const QString& title) {
    ZaloSession* s = session();
    const QString conv = m_current;
    if (!s || conv.isEmpty() || topicId.isEmpty() || title.trimmed().isEmpty() || !isGroup(conv)) return;
    s->editNote(conv, topicId, title.trimmed(), whileCurrent([this, conv](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) { failNotice("Không thể sửa ghi chú: ", "Couldn't edit note: ", error, code); return; }
        notice(t("Đã cập nhật ghi chú", "Note updated"));
        if (conv == m_current) reload();
    }));
}

void PinBoard::load(const QString& convId, const std::function<void(bool)>& after) {
    ZaloSession* s = session();
    if (!s || convId.isEmpty()) {
        if (after) after(false);
        return;
    }
    const bool group = isGroup(convId);
    auto done = whileCurrent([this, convId, group, after](bool ok, const QJsonValue& data, const QString&, int) {
        const QJsonObject obj = data.toObject();
        if (ok && (!group || !parseList(obj, true, nullptr, nullptr).isEmpty())) {
            applyList(convId, obj, group);
            if (after) after(true);
            return;
        }
        if (!group) {
            if (after) after(false);
            return;
        }
        ZaloSession* fallbackSession = session();
        if (!fallbackSession) {
            if (ok) applyList(convId, obj, true);
            if (after) after(ok);
            return;
        }
        fallbackSession->fetchGroupBoardList(
            convId, whileCurrent([this, convId, ok, obj, after](bool boardOk, const QJsonValue& boardData, const QString&, int) {
                if (boardOk) applyList(convId, boardData.toObject(), true);
                else if (ok) applyList(convId, obj, true);
                if (after) after(boardOk || ok);
            }));
    });
    if (group) s->fetchGroupPins(convId, 0, done);
    else s->fetchFriendPins(convId, 0, done);
}

void PinBoard::applyList(const QString& convId, const QJsonObject& data, bool group) {
    Board& b = m_boards[convId];
    qint64 version = 0;
    int limit = 0;
    b.topics = parseList(data, group, &version, &limit);
    b.version = version;
    if (limit > 0) b.limit = limit;
    b.loaded = true;
    changed(convId);
}

bool PinBoard::isPinned(const QString& msgId) const {
    if (msgId.isEmpty()) return false;
    for (const QVariant& v : m_boards.value(m_current).topics) {
        if (v.toMap().value("msgId").toString() == msgId) return true;
    }
    return false;
}

QJsonArray PinBoard::topicRefs(const QStringList& ids, const QString& convId) const {
    QJsonArray refs;
    for (const QString& id : ids) {
        int type = kMessageTopic;
        for (const QVariant& v : m_boards.value(convId).topics) {
            if (v.toMap().value("id").toString() == id) type = v.toMap().value("type").toInt();
        }
        refs.append(QJsonObject{{"topicId", id}, {"topicType", type}});
    }
    return refs;
}

void PinBoard::pinMessage(const QString& msgId) {
    ZaloSession* s = session();
    const QString convId = m_current;
    if (convId.isEmpty() || msgId.isEmpty()) return;
    if (!s) {
        notice(t("Cần kết nối tới Zalo để ghim tin nhắn", "Connect to Zalo to pin messages"));
        return;
    }
    const QJsonObject raw = m_hooks.rawMessage ? m_hooks.rawMessage(msgId) : QJsonObject();
    if (raw.isEmpty()) {
        notice(t("Chỉ ghim được tin nhắn đã gửi tới máy chủ", "Only messages on the server can be pinned"));
        return;
    }
    if (isPinned(msgId)) {
        notice(t("Tin nhắn này đã được ghim", "This message is already pinned"));
        return;
    }
    QString senderUid = jsonIdText(raw.value("uidFrom"));
    const QString me = m_hooks.myUid ? m_hooks.myUid() : QString();
    QString senderName = raw.value("dName").toString();
    if (senderUid.isEmpty() || senderUid == "0" || senderUid == me) senderName = m_hooks.myName ? m_hooks.myName() : QString();
    else if (senderName.isEmpty() && m_hooks.displayName) senderName = m_hooks.displayName(senderUid);
    pinAttempt(convId, topicForMessage(raw, me, senderName), false);
}

void PinBoard::pinAttempt(const QString& convId, const QJsonObject& topic, bool retried) {
    ZaloSession* s = session();
    if (!s) return;
    auto done = whileCurrent([this, convId, topic, retried](bool ok, const QJsonValue&, const QString& e, int code) {
        if (ok) {
            notice(t("Đã ghim tin nhắn", "Message pinned"));
            load(convId);
            return;
        }
        if (retried || isGroup(convId) || code != kStaleBoardVersion) {
            notice(t("Không ghim được tin nhắn: ", "Could not pin the message: ") + err(e, code));
            return;
        }
        load(convId, whileCurrent([this, convId, topic, e, code](bool loaded) {
            if (loaded) pinAttempt(convId, topic, true);
            else notice(t("Không ghim được tin nhắn: ", "Could not pin the message: ") + err(e, code));
        }));
    });
    if (isGroup(convId)) s->createGroupPin(convId, topic, done);
    else s->createFriendPin(convId, topic, m_boards.value(convId).version, done);
}

void PinBoard::unpin(const QString& topicId) {
    const QString convId = m_current;
    if (convId.isEmpty() || topicId.isEmpty()) return;
    unpinAttempt(convId, topicId, false);
}

void PinBoard::unpinAttempt(const QString& convId, const QString& topicId, bool retried) {
    ZaloSession* s = session();
    if (!s) return;
    auto done = whileCurrent([this, convId, topicId, retried](bool ok, const QJsonValue&, const QString& e, int code) {
        if (ok) {
            notice(t("Đã bỏ ghim", "Unpinned"));
            load(convId);
            return;
        }
        if (retried) {
            notice(t("Không bỏ ghim được: ", "Could not unpin: ") + err(e, code));
            load(convId);
            return;
        }
        load(convId, whileCurrent([this, convId, topicId, e, code](bool loaded) {
            if (!loaded) {
                notice(t("Không bỏ ghim được: ", "Could not unpin: ") + err(e, code));
                return;
            }
            if (!hasTopic(convId, topicId)) {
                notice(t("Đã bỏ ghim", "Unpinned"));
                return;
            }
            if (code == kStaleBoardVersion) {
                unpinAttempt(convId, topicId, true);
                return;
            }
            notice(t("Không bỏ ghim được: ", "Could not unpin: ") + err(e, code));
        }));
    });
    const QJsonArray refs = topicRefs({topicId}, convId);
    const qint64 version = m_boards.value(convId).version;
    if (isGroup(convId)) s->unpinGroupPins(convId, refs, version, done);
    else s->unpinFriendPins(convId, refs, version, done);
}

bool PinBoard::hasTopic(const QString& convId, const QString& topicId) const {
    for (const QVariant& v : m_boards.value(convId).topics) {
        if (v.toMap().value("id").toString() == topicId) return true;
    }
    return false;
}

void PinBoard::unpinMessage(const QString& msgId) {
    for (const QVariant& v : m_boards.value(m_current).topics) {
        if (v.toMap().value("msgId").toString() == msgId) {
            unpin(v.toMap().value("id").toString());
            return;
        }
    }
}

void PinBoard::moveToTop(const QString& topicId) {
    ZaloSession* s = session();
    const QString convId = m_current;
    if (!s || convId.isEmpty()) return;
    QStringList order{topicId};
    for (const QVariant& v : m_boards.value(convId).topics) {
        const QString id = v.toMap().value("id").toString();
        if (id != topicId) order << id;
    }
    auto done = whileCurrent([this, convId](bool ok, const QJsonValue&, const QString& e, int code) {
        if (!ok) notice(t("Không sắp xếp được tin ghim: ", "Could not reorder pins: ") + err(e, code));
        load(convId);
    });
    const QJsonArray refs = topicRefs(order, convId);
    const qint64 version = m_boards.value(convId).version;
    if (isGroup(convId)) s->reorderGroupPins(convId, refs, version, done);
    else s->reorderFriendPins(convId, refs, version, done);
}

bool PinBoard::handleControl(const QString& act, const QJsonValue& data) {
    if (!pinActs().contains(act)) return false;
    const QJsonObject d = jsonObjectOf(data);
    QString convId;
    for (const char* key : {"groupId", "grid", "conversationId", "userId", "toid", "uidTo", "fromUid"}) {
        convId = jsonIdText(d.value(QLatin1String(key)));
        if (!convId.isEmpty()) break;
    }
    if (convId.startsWith('g') && convId.size() > 1 && convId.at(1).isDigit()) convId = convId.mid(1);
    if (convId.isEmpty() || !m_boards.contains(convId)) convId = m_current;
    if (!convId.isEmpty()) load(convId);
    return true;
}

}
