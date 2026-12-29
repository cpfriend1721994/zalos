#include "reminder_board.h"

#include "base/epoch_time.h"
#include "base/json_view.h"
#include "base/text_fold.h"
#include "reminder_presets.h"
#include "zalo_session.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>

#include <utility>

namespace Zalos::Core::Network {

ReminderBoard::ReminderBoard(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

void ReminderBoard::reset() {
    dropPendingReplies();
    m_items.clear();
    m_detail.clear();
    m_loadedConversation.clear();
    emit changed();
    emit detailChanged();
}

void ReminderBoard::conversationOpened() {
    m_loadedConversation = conversation();
    closeDetail();
    m_items.clear();
    emit changed();
    load();
}

void ReminderBoard::load() {
    ZaloSession* s = session();
    const QString conv = conversation();
    if (!s || conv.isEmpty()) return;
    s->listReminders(conv, m_hooks.isGroup(conv), whileCurrent([this, conv](bool ok, const QJsonValue& data, const QString&, int) {
        if (conv == conversation()) applyList(conv, ok, data);
    }));
}

void ReminderBoard::applyList(const QString& conv, bool ok, const QJsonValue& data) {
    QJsonArray rows = data.toArray();
    if (!data.isArray()) {
        const QJsonObject object = data.toObject();
        for (const char* key : {"list", "items", "data", "reminders", "topics"}) {
            if (!object.value(QLatin1String(key)).isArray()) continue;
            rows = object.value(QLatin1String(key)).toArray();
            break;
        }
    }
    if (ok) {
        m_items.clear();
        for (const QJsonValue& row : std::as_const(rows)) {
            const QVariantMap reminder = reminderFromJson(row.toObject());
            if (!reminder.isEmpty()) m_items.append(reminder);
        }
        emit changed();
    }

    const QString detailId = m_detail.value("id").toString();
    if (detailId.isEmpty() || m_detail.value("convId").toString() != conv) return;
    const bool isGroup = m_detail.value("isGroup").toBool();
    QVariantMap fresh = known(detailId);
    if (!fresh.isEmpty()) {
        if (!isGroup) fresh.insert("loading", false);
        mergeDetail(fresh);
    } else if (!isGroup && m_detail.value("loading").toBool()) {
        detailUnavailable(ok);
    }
}

QVariantMap ReminderBoard::known(const QString& reminderId) const {
    for (const QVariant& item : m_items) {
        const QVariantMap reminder = item.toMap();
        if (reminder.value("id").toString() == reminderId) return reminder;
    }
    return {};
}

QVariantMap ReminderBoard::reminderFromJson(const QJsonObject& r) {
    QString id = r.value("id").toVariant().toString();
    if (id.isEmpty()) id = r.value("topicId").toVariant().toString();
    if (id.isEmpty()) id = r.value("reminderId").toVariant().toString();
    const QJsonValue pv = r.value("params");
    const QString title = pv.isObject() ? pv.toObject().value("title").toString()
                        : (pv.isString() ? QJsonDocument::fromJson(pv.toString().toUtf8()).object().value("title").toString()
                                         : r.value("title").toString());
    if (id.isEmpty() && title.isEmpty()) return {};
    QString creator = r.value("creatorUid").toVariant().toString();
    if (creator.isEmpty()) creator = r.value("creatorId").toVariant().toString();
    QVariantMap out{{"id", id}, {"title", title}, {"emoji", r.value("emoji").toString()},
                    {"startTime", r.value("startTime").toVariant().toLongLong()},
                    {"repeat", r.value("repeat").toInt()},
                    {"creatorUid", creator}};
    const QJsonObject resp = r.value("responseMem").toObject();
    if (!resp.isEmpty()) {
        out.insert("acceptCount", resp.value("acceptMember").toInt());
        out.insert("rejectCount", resp.value("rejectMember").toInt());
        out.insert("myResponse", resp.value("myResp").toInt());
    }
    return out;
}

QString ReminderBoard::topicIdOf(const QJsonObject& reminder) {
    for (const char* key : {"topicId", "reminderId", "id"}) {
        const QString id = jsonStr(reminder.value(QLatin1String(key)));
        if (!id.isEmpty() && id != QLatin1String("0")) return id;
    }
    return {};
}

ReminderBoard::Due ReminderBoard::dueFromJson(const QJsonObject& event, qint64 now) {
    constexpr qint64 kClockSlackMs = 5 * 60 * 1000;
    constexpr int kMaxTitle = 200;
    Due due;
    due.id = topicIdOf(event);
    QString title = event.value("msg").toString().trimmed();
    if (title.size() >= 2 && title.startsWith(QLatin1Char('"')) && title.endsWith(QLatin1Char('"'))) title = title.sliced(1, title.size() - 2);
    if (title.trimmed().isEmpty()) title = reminderFromJson(event).value("title").toString();
    due.title = leftWhole(title.simplified(), kMaxTitle);
    const int kind = jsonInt32(event.value("remindType"), -1);
    due.lead = kind == 0 ? Lead::HalfHour : (kind == 2 ? Lead::Day : Lead::Now);
    const auto plausible = [now](qint64 at) { return at >= kMinPlausibleEpochMs && at <= now + kClockSlackMs; };
    const qint64 sent = epochMs(jsonInt64(event.value("time")));
    const qint64 start = epochMs(jsonInt64(event.value("startTime")));
    due.at = plausible(sent) ? sent : (due.lead == Lead::Now && plausible(start) ? start : 0);
    return due;
}

void ReminderBoard::mergeDetail(const QVariantMap& fields) {
    m_detail.insert(fields);
    emit detailChanged();
}

void ReminderBoard::detailUnavailable(bool deleted) {
    closeDetail();
    notice(deleted ? t("Nhắc hẹn này đã bị xóa", "This reminder was deleted")
                   : t("Không tải được nhắc hẹn", "Couldn't load the reminder"));
}

void ReminderBoard::openDetail(const QString& reminderId) {
    ZaloSession* s = session();
    const QString conv = conversation();
    if (!s || conv.isEmpty() || reminderId.isEmpty()) return;
    const bool isGroup = m_hooks.isGroup(conv);
    const QVariantMap item = known(reminderId);
    m_detail = QVariantMap{{"id", reminderId}, {"convId", conv}, {"isGroup", isGroup},
                           {"acceptNames", QVariantList{}}, {"rejectNames", QVariantList{}}};
    m_detail.insert(item);
    m_detail.insert("loading", isGroup || item.isEmpty());
    emit detailChanged();
    if (!isGroup) {
        if (item.isEmpty()) load();
        return;
    }
    s->fetchReminderDetail(reminderId, whileCurrent([this, reminderId](bool ok, const QJsonValue& data, const QString&, int) {
        if (!isDetail(reminderId)) return;
        QVariantMap fresh = ok ? reminderFromJson(data.toObject()) : QVariantMap{};
        if (fresh.isEmpty() && m_detail.value("title").toString().isEmpty()) {
            detailUnavailable(ok);
            return;
        }
        fresh.insert("loading", false);
        mergeDetail(fresh);
    }));
    loadResponses(reminderId);
}

void ReminderBoard::loadResponses(const QString& reminderId) {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchReminderResponses(reminderId, whileCurrent([this, reminderId](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok || !isDetail(reminderId)) return;
        const auto people = [this](const QJsonValue& ids) {
            QVariantList out;
            for (const QJsonValue& id : ids.toArray()) {
                const QString uid = id.toVariant().toString();
                if (!uid.isEmpty()) out.append(QVariantMap{{"id", uid}, {"name", m_hooks.displayName(uid)}, {"avatar", m_hooks.avatar(uid)}});
            }
            return out;
        };
        const QJsonObject members = data.toObject();
        const QVariantList accept = people(members.value("acceptMember"));
        const QVariantList reject = people(members.value("rejectMember"));
        mergeDetail({{"acceptNames", accept}, {"rejectNames", reject}, {"acceptCount", accept.size()}, {"rejectCount", reject.size()}});
    }));
}

void ReminderBoard::closeDetail() {
    if (m_detail.isEmpty()) return;
    m_detail.clear();
    emit detailChanged();
}

void ReminderBoard::reloadIfOpen(const QString& conv) {
    if (conv == conversation()) load();
}

void ReminderBoard::respond(int response) {
    ZaloSession* s = session();
    const QString reminderId = m_detail.value("id").toString();
    const QString conv = m_detail.value("convId").toString();
    if (!s || reminderId.isEmpty() || !m_detail.value("isGroup").toBool()) return;
    if (response != 1 && response != 2) return;
    s->respondReminder(conv, reminderId, response,
        whileCurrent([this, reminderId, conv, response](bool ok, const QJsonValue&, const QString& error, int code) {
            if (!ok) {
                failNotice("Không gửi được phản hồi: ", "Couldn't send your answer: ", error, code);
                return;
            }
            notice(response == 1 ? t("Bạn đã tham gia nhắc hẹn", "You joined the reminder")
                                 : t("Bạn đã từ chối nhắc hẹn", "You declined the reminder"));
            if (isDetail(reminderId)) {
                mergeDetail({{"myResponse", response}});
                loadResponses(reminderId);
            }
            reloadIfOpen(conv);
        }));
}

void ReminderBoard::edit(const QString& reminderId, const QString& title, qint64 startTimeMs, const QString& emoji, int repeat) {
    ZaloSession* s = session();
    const QString conv = conversation();
    if (!s || conv.isEmpty() || reminderId.isEmpty() || title.trimmed().isEmpty()) return;
    s->editReminder(conv, m_hooks.isGroup(conv), reminderId, title.trimmed(), emoji, startTimeMs, repeat,
        whileCurrent([this, conv](bool ok, const QJsonValue&, const QString& error, int code) {
            if (!ok) { failNotice("Không thể sửa nhắc hẹn: ", "Couldn't edit reminder: ", error, code); return; }
            notice(t("Đã cập nhật nhắc hẹn", "Reminder updated"));
            reloadIfOpen(conv);
        }));
}

void ReminderBoard::create(const QString& title, qint64 startTimeMs, const QString& emoji, int repeat) {
    ZaloSession* s = session();
    const QString conv = conversation();
    if (!s || conv.isEmpty() || title.trimmed().isEmpty()) return;
    s->createReminder(conv, m_hooks.isGroup(conv), title.trimmed(), emoji, startTimeMs, repeat,
        whileCurrent([this, conv](bool ok, const QJsonValue&, const QString& error, int code) {
            if (!ok) { failNotice("Không thể tạo nhắc hẹn: ", "Couldn't create reminder: ", error, code); return; }
            notice(t("Đã tạo nhắc hẹn", "Reminder created"));
            reloadIfOpen(conv);
        }));
}

void ReminderBoard::remindMessage(const QString& msgId, const QString& preset) {
    if (!session()) return;
    const QDateTime now = QDateTime::currentDateTime();
    if (!ReminderPresets::available(preset, now)) {
        notice(t("Mốc nhắc này đã qua, hãy chọn mốc khác.", "That reminder time has passed. Choose another one."));
        return;
    }
    const QString title = ReminderPresets::titleFrom(m_hooks.messageText(msgId));
    if (!title.isEmpty()) create(title, ReminderPresets::startMs(preset, now), ReminderPresets::defaultEmoji(), 0);
}

bool ReminderBoard::presetAvailable(const QString& preset) const {
    return ReminderPresets::available(preset, QDateTime::currentDateTime());
}

void ReminderBoard::remove(const QString& reminderId) {
    ZaloSession* s = session();
    const QString conv = conversation();
    if (!s || conv.isEmpty() || reminderId.isEmpty()) return;
    s->removeReminder(conv, m_hooks.isGroup(conv), reminderId,
        whileCurrent([this, conv, reminderId](bool ok, const QJsonValue&, const QString& error, int code) {
            if (!ok) { failNotice("Không thể xóa nhắc hẹn: ", "Couldn't delete reminder: ", error, code); return; }
            reloadIfOpen(conv);
            if (isDetail(reminderId)) closeDetail();
        }));
}

}
