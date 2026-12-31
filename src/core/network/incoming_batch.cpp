#include "incoming_batch.h"

#include "base/json_view.h"
#include "message_removal.h"

#include <algorithm>

namespace Zalos::Core::Network {

QString actorOf(const QString& uid, const QString& myUid) {
    return uid == QLatin1String("0") ? myUid : uid;
}

qulonglong numericMessageId(const QString& msgId) {
    bool ok = false;
    const qulonglong id = msgId.toULongLong(&ok);
    return ok ? id : 0;
}

IncomingRecalls recallsIn(const QJsonArray& messages, bool isGroup, const QString& myUid, const RecallTexts& texts) {
    IncomingRecalls found;
    found.carriers.fill(false, messages.size());
    for (qsizetype i = 0; i < messages.size(); ++i) {
        const QJsonObject msg = messages.at(i).toObject();
        const QString target = MessageRemoval::undoTargetOf(msg);
        if (target.isEmpty()) continue;
        found.carriers[i] = true;
        const QString from = idOf(msg.value(QLatin1String("uidFrom")));
        const bool own = from == QLatin1String("0") || from == myUid;
        const bool deleted = jsonStringIs(msg.value(QLatin1String("msgType")), QLatin1StringView("chat.delete.everyone"));
        found.byTarget.insert(target, Recall{isGroup || own ? idOf(msg.value(QLatin1String("idTo"))) : from,
                                             deleted ? texts.deleted : texts.recalled,
                                             deleted ? QStringLiteral("delete") : QStringLiteral("undo"), actorOf(from, myUid),
                                             msg.value(QLatin1String("ts")).toVariant().toLongLong()});
    }
    return found;
}

bool mentionsUser(const Models::MessageItem& item, const QString& myUid) {
    const auto& mentions = item.mentions();
    return !myUid.isEmpty() && std::any_of(mentions.cbegin(), mentions.cend(), [&myUid](const Models::MessageMention& mention) {
        return mention.uid == myUid || mention.uid == QLatin1String("-1");
    });
}

NoticePlan noticePlan(const NoticeRules& rules, const NoticeScene& scene) {
    if (!rules.whileOpen && scene.chatOpen && scene.focused) return {};
    return {rules.sound && !scene.callRinging, rules.popup && (rules.whileOpen || !scene.focused)};
}

PendingNotice noticeFor(const Models::MessageItem& item, const QString& groupName, bool isGroup, const QString& sender,
                        const QString& preview) {
    const bool named = isGroup && item.type() != Models::MessageType::System && !sender.isEmpty();
    return {isGroup ? groupName : sender, named ? sender + QStringLiteral(": ") + preview : preview, item.id};
}

}
