#include "poll_board.h"

#include "models/poll_view.h"
#include "base/bounded_hash.h"
#include "base/json_view.h"
#include "zalo_session.h"

#include <QDateTime>
#include <QJsonArray>
#include <QSet>
#include <QTimer>

#include <utility>

namespace Zalos::Core::Network {

namespace {
constexpr int kClosedPollError = 166;
constexpr qint64 kFreshMs = 30000;
constexpr int kVoteSettleMs = 2000;
}

PollBoard::PollBoard(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

void PollBoard::reset() {
    dropPendingReplies();
    m_fetchedAt.clear();
    m_details.clear();
    m_groups.clear();
    for (auto it = m_objects.begin(); it != m_objects.end(); ++it) it.value()->deleteLater();
    m_objects.clear();
    closeDialog();
}

void PollBoard::create(const QString& groupId, const QString& question, const QStringList& options, const QVariantMap& settings) {
    if (groupId.isEmpty()) return;
    const QString problem = draftError(question, options);
    if (!problem.isEmpty()) {
        notice(problem);
        return;
    }
    ZaloSession* s = session();
    if (!s) {
        notice(t("Cần kết nối để tạo bình chọn", "Creating a poll needs a connection"));
        return;
    }
    QStringList clean;
    for (const QString& option : options) {
        if (!option.trimmed().isEmpty()) clean.append(option.trimmed());
    }
    s->createPoll(groupId, question.trimmed(), clean, settings,
        whileCurrent([this, groupId](bool ok, const QJsonValue& data, const QString& error, int code) {
            if (!ok) {
                failPoll("Tạo bình chọn thất bại: ", "Couldn't create the poll: ", error, code);
                return;
            }
            const QJsonObject detail = data.toObject();
            const qint64 pollId = detail.value("poll_id").toVariant().toLongLong();
            if (pollId > 0) {
                m_groups.insert(pollId, groupId);
                store(pollId, detail);
            }
            emit created();
        }));
}

void PollBoard::createFromDraft(const QString& groupId, const QString& question, Models::PollCreateDraft* draft) {
    if (!draft || draft->submitting()) return;
    const QString problem = draftError(question, draft->options());
    if (!problem.isEmpty()) {
        notice(problem);
        return;
    }
    draft->setSubmitting(true);
    create(groupId, question, draft->options(), draft->requestSettings(QDateTime::currentMSecsSinceEpoch()));
}

void PollBoard::openDialog(qint64 pollId, const QString& groupId, bool voters) {
    if (pollId <= 0) return;
    if (!groupId.isEmpty()) m_groups.insert(pollId, groupId);
    m_dialogId = pollId;
    m_dialogGroupId = groupId.isEmpty() ? m_groups.value(pollId) : groupId;
    m_dialogVoters = voters;
    emit dialogChanged();
    refresh(pollId, true);
}

void PollBoard::closeDialog() {
    if (m_dialogId == 0) return;
    m_dialogId = 0;
    m_dialogVoters = false;
    emit dialogChanged();
}

void PollBoard::submitDraft(qint64 pollId, Models::PollVoteDraft* draft) {
    if (!draft || !draft->canSubmit()) return;
    submitChoices(pollId, draft->selectedIds(), draft->addedTexts(), draft->addedVotes());
    draft->markClean();
    draft->clearAdded();
    closeDialog();
}

void PollBoard::submitChoices(qint64 pollId, const QVariantList& selectedIds, const QStringList& newOptions,
                              const QVariantList& newVoted) {
    if (pollId <= 0) return;
    ZaloSession* s = session();
    if (!s) {
        notice(t("Cần kết nối để bình chọn", "Voting needs a connection"));
        return;
    }
    const QJsonObject detail = m_details.value(pollId);
    const bool multi = detail.value("allow_multi_choices").toBool();
    QList<int> ids;
    for (const QVariant& v : selectedIds) {
        const int id = v.toInt();
        if (id > 0 && !ids.contains(id)) ids.append(id);
    }
    QSet<QString> existing;
    const QJsonArray currentOptions = detail.value("options").toArray();
    for (const QJsonValue& v : currentOptions)
        existing.insert(v.toObject().value("content").toString().simplified().toCaseFolded());
    QJsonArray added;
    int newVotedCount = 0;
    for (int i = 0; i < newOptions.size(); ++i) {
        const QString text = newOptions.at(i).trimmed();
        if (text.isEmpty()) continue;
        const QString key = text.simplified().toCaseFolded();
        if (text.size() > 120) {
            notice(t("Mỗi phương án tối đa 120 ký tự.", "Each option can be at most 120 characters."));
            return;
        }
        if (existing.contains(key)) {
            notice(t("Phương án được thêm đã tồn tại", "That option already exists"));
            return;
        }
        existing.insert(key);
        const bool voted = i < newVoted.size() && newVoted.at(i).toBool();
        if (voted) ++newVotedCount;
        added.append(QJsonObject{{"voted", voted}, {"content", text}});
    }
    if (currentOptions.size() + added.size() > 30) {
        notice(t("Bạn đã tạo quá số lựa chọn cho phép (30).", "A poll can have at most 30 options."));
        return;
    }
    if (!multi && ids.size() + newVotedCount > 1) {
        notice(t("Bình chọn này chỉ cho chọn một phương án.", "This poll allows only one choice."));
        return;
    }
    const bool wasJoined = detail.value("joined").toBool();
    if (ids.isEmpty() && added.isEmpty() && !wasJoined) {
        notice(selectedIds.isEmpty()
                        ? t("Hãy chọn một phương án trước khi bình chọn", "Choose an option before voting")
                        : t("Không xác định được phương án đã chọn, vui lòng thử lại", "Couldn't identify the selected option, please try again"));
        return;
    }
    const auto done = whileCurrent([this, pollId, ids](bool ok, const QJsonValue& data, const QString& error, int code) {
        if (!ok) {
            failPoll("Bình chọn thất bại: ", "Vote failed: ", error, code);
            refresh(pollId, true);
            return;
        }
        applyVote(pollId, ids, data.toObject().value("options").toArray());
        refresh(pollId, true);
        QTimer::singleShot(kVoteSettleMs, this, whileCurrent([this, pollId]() { refresh(pollId, true); }));
    });
    if (!added.isEmpty()) s->addPollOptions(pollId, added, ids, done);
    else s->votePoll(pollId, ids, done);
}

void PollBoard::applyVote(qint64 pollId, const QList<int>& ids, const QJsonArray& options) {
    if (!m_details.contains(pollId)) return;
    QJsonObject detail = m_details.value(pollId);
    QJsonArray merged = options;
    if (merged.isEmpty()) {
        for (const QJsonValue& value : detail.value("options").toArray()) {
            QJsonObject option = value.toObject();
            option["voted"] = ids.contains(option.value("option_id").toInt());
            merged.append(option);
        }
    }
    bool joined = false;
    for (const QJsonValue& value : std::as_const(merged)) joined = joined || value.toObject().value("voted").toBool();
    detail["options"] = merged;
    detail["joined"] = joined;
    store(pollId, detail);
}

void PollBoard::share(qint64 pollId) {
    ZaloSession* s = session();
    if (!s || pollId <= 0) return;
    s->sharePoll(pollId, whileCurrent([this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) { failNotice("Không chia sẻ được bình chọn: ", "Failed to share poll: ", error, code); return; }
        notice(t("Đã chia sẻ bình chọn vào nhóm", "Poll shared to the group"));
    }));
}

void PollBoard::lock(qint64 pollId) {
    ZaloSession* s = session();
    if (!s || pollId <= 0) return;
    if (m_details.contains(pollId) && !canManage(pollId, m_details.value(pollId))) {
        notice(t("Bạn không có quyền khóa bình chọn này", "You can't close this poll"));
        return;
    }
    s->lockPoll(pollId, whileCurrent([this, pollId](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) {
            failPoll("Không khóa được bình chọn: ", "Couldn't close the poll: ", error, code);
            return;
        }
        refresh(pollId, true);
        notice(t("Đã khóa bình chọn", "Poll closed"));
    }));
}

void PollBoard::refresh(qint64 pollId, bool force) {
    ZaloSession* s = session();
    if (!s || pollId <= 0) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!force && now - m_fetchedAt.value(pollId) < kFreshMs) {
        if (m_details.contains(pollId)) publish(pollId);
        return;
    }
    m_fetchedAt.insert(pollId, now);
    s->fetchPollDetail(pollId, whileCurrent([this, pollId](bool ok, const QJsonValue& data, const QString&, int) {
        if (ok) store(pollId, data.toObject());
        else if (m_dialogId == pollId) notice(t("Có lỗi xảy ra khi lấy thông tin bình chọn", "Couldn't load the poll"));
    }));
}

void PollBoard::store(qint64 pollId, const QJsonObject& detail) {
    if (pollId <= 0 || detail.isEmpty()) return;
    m_details.insert(pollId, detail);
    const QVariantMap v = view(pollId);
    emit viewChanged(pollId, v, m_groups.value(pollId));
    if (auto it = m_objects.find(pollId); it != m_objects.end()) it.value()->apply(pollId, v);
}

void PollBoard::publish(qint64 pollId) {
    emit viewChanged(pollId, view(pollId), m_groups.value(pollId));
}

void PollBoard::trimMemory(const QString& keepConvId) {
    m_fetchedAt.clear();
    for (const qint64 id : m_objects.keys()) {
        const bool keep = id == m_dialogId || (!keepConvId.isEmpty() && m_groups.value(id) == keepConvId);
        if (!keep) {
            if (auto* obj = m_objects.take(id)) obj->deleteLater();
        }
    }
    for (const qint64 id : m_details.keys()) {
        if (id != m_dialogId && !m_objects.contains(id)) m_details.remove(id);
    }
}

Zalos::Core::Models::PollView* PollBoard::object(qint64 pollId) {
    if (auto it = m_objects.find(pollId); it != m_objects.end()) return it.value();
    if (m_objects.size() >= kMaxTrackedIds) {
        if (auto* oldest = m_objects.takeOldest()) oldest->deleteLater();
    }
    auto* object = new Models::PollView(this);
    m_objects.insert(pollId, object);
    object->apply(pollId, view(pollId));
    return object;
}

bool PollBoard::canManage(qint64 pollId, const QJsonObject& detail) const {
    const QString me = m_hooks.myUid();
    if (me.isEmpty()) return false;
    return idOf(detail.value("creator")) == me || m_hooks.managesGroup(m_groups.value(pollId, m_dialogGroupId));
}

QVariantMap PollBoard::view(qint64 pollId) const {
    const auto it = m_details.constFind(pollId);
    if (it == m_details.cend()) return {{"poll_id", pollId}, {"loaded", false}};
    return buildView(it.value(), m_hooks.myUid(), canManage(pollId, it.value()), QDateTime::currentMSecsSinceEpoch(), m_hooks.person);
}

QVariantMap PollBoard::buildView(const QJsonObject& d, const QString& myUid, bool canManage, qint64 nowMs,
                                      const PersonLookup& person) {
    const bool closed = d.value("closed").toBool();
    const bool joined = d.value("joined").toBool();
    const bool hidePreview = d.value("is_hide_vote_preview").toBool();
    const bool anonymous = d.value("is_anonymous").toBool();
    const qint64 expiredTime = d.value("expired_time").toVariant().toLongLong();
    const bool expired = expiredTime > 0 && expiredTime <= nowMs;
    const QString creator = idOf(d.value("creator"));
    const QJsonArray rawOptions = d.value("options").toArray();
    int totalVotes = 0;
    QSet<QString> distinctVoters;
    for (const QJsonValue& v : rawOptions) {
        const QJsonObject o = v.toObject();
        totalVotes += o.value("votes").toInt();
        for (const QJsonValue& u : o.value("voters").toArray()) distinctVoters.insert(idOf(u));
    }
    int voterCount = d.value("num_vote").toInt();
    if (voterCount <= 0) voterCount = int(distinctVoters.size());
    const bool hideResults = hidePreview && !joined;
    const bool afterVoteLock = joined && hidePreview;
    const bool canVote = !closed && !expired && !afterVoteLock;

    QVariantList options;
    for (const QJsonValue& v : rawOptions) {
        const QJsonObject o = v.toObject();
        const int votes = o.value("votes").toInt();
        QVariantList voters;
        for (const QJsonValue& u : o.value("voters").toArray()) {
            const QString uid = idOf(u);
            if (uid.isEmpty()) continue;
            const auto who = person ? person(uid) : qMakePair(QString(), QString());
            voters.append(QVariantMap{{"uid", uid}, {"name", who.first.isEmpty() ? uid : who.first},
                                      {"avatar", who.second}, {"isMe", uid == myUid}});
        }
        const double weight = totalVotes > 0 ? double(votes) / totalVotes : 0.0;
        const int optionId = [&o] {
            for (const char* key : {"option_id", "optionId", "id"}) {
                if (const int v = o.value(QLatin1String(key)).toVariant().toInt(); v > 0) return v;
            }
            return 0;
        }();
        options.append(QVariantMap{{"option_id", optionId},
                                   {"content", o.value("content").toString()},
                                   {"votes", votes},
                                   {"voted", o.value("voted").toBool()},
                                   {"weight", weight},
                                   {"percent", qRound(weight * 100)},
                                   {"voters", voters},
                                   {"preview", voters.mid(0, 2)}});
    }
    const QString lockReason = closed ? QStringLiteral("closed")
                             : expired ? QStringLiteral("expired")
                             : afterVoteLock ? QStringLiteral("after_vote") : QString();
    const QString action = !canVote ? QStringLiteral("view") : joined ? QStringLiteral("change") : QStringLiteral("vote");
    const auto creatorInfo = (person && !creator.isEmpty()) ? person(creator) : qMakePair(QString(), QString());
    QStringList cardVi, cardEn, fullVi, fullEn;
    if (expiredTime > 0) {
        const QString at = QDateTime::fromMSecsSinceEpoch(expiredTime).toString(QStringLiteral("HH:mm dd/MM/yyyy"));
        cardVi << QStringLiteral("Kết thúc lúc ") + at;
        cardEn << QStringLiteral("Ends at ") + at;
    }
    fullVi = cardVi;
    fullEn = cardEn;
    const bool multi = d.value("allow_multi_choices").toBool();
    if (multi) {
        cardVi << QStringLiteral("Chọn nhiều phương án");
        cardEn << QStringLiteral("Multiple choices");
    }
    fullVi << (multi ? QStringLiteral("Chọn nhiều phương án") : QStringLiteral("Chỉ chọn một phương án"));
    fullEn << (multi ? QStringLiteral("Multiple choices") : QStringLiteral("Single choice"));
    if (d.value("allow_add_new_option").toBool()) {
        fullVi << QStringLiteral("Có thể thêm phương án");
        fullEn << QStringLiteral("Options can be added");
    }
    if (anonymous) {
        cardVi << QStringLiteral("Ẩn người bình chọn");
        cardEn << QStringLiteral("Voters hidden");
        fullVi << QStringLiteral("Ẩn người bình chọn");
        fullEn << QStringLiteral("Voters hidden");
    }
    if (hidePreview) {
        cardVi << QStringLiteral("Ẩn kết quả khi chưa bình chọn");
        cardEn << QStringLiteral("Results hidden until you vote");
        fullVi << QStringLiteral("Ẩn kết quả khi chưa bình chọn");
        fullEn << QStringLiteral("Results hidden until you vote");
    }
    const QString sep = QStringLiteral(" · ");
    return {
        {"poll_id", d.value("poll_id").toVariant().toLongLong()},
        {"loaded", true},
        {"question", d.value("question").toString()},
        {"closed", closed},
        {"joined", joined},
        {"expired", expired},
        {"expired_time", expiredTime},
        {"created_time", d.value("created_time").toVariant().toLongLong()},
        {"creator", creator},
        {"creator_name", creatorInfo.first},
        {"creator_is_me", !creator.isEmpty() && creator == myUid},
        {"allow_multi_choices", d.value("allow_multi_choices").toBool()},
        {"allow_add_new_option", d.value("allow_add_new_option").toBool()},
        {"is_anonymous", anonymous},
        {"is_hide_vote_preview", hidePreview},
        {"total_votes", totalVotes},
        {"voter_count", voterCount},
        {"hide_results", hideResults},
        {"can_vote", canVote},
        {"can_add_option", canVote && d.value("allow_add_new_option").toBool() && rawOptions.size() < 30},
        {"can_manage", canManage},
        {"can_view_voters", !anonymous && !hideResults && voterCount > 0},
        {"lock_reason", lockReason},
        {"action", action},
        {"settings_card_vi", cardVi.join(sep)},
        {"settings_card_en", cardEn.join(sep)},
        {"settings_full_vi", fullVi.join(sep)},
        {"settings_full_en", fullEn.join(sep)},
        {"options", options},
    };
}

QString PollBoard::draftCode(const QString& question, const QStringList& options) {
    const QString q = question.trimmed();
    if (q.isEmpty()) return QStringLiteral("question");
    if (q.size() > 200) return QStringLiteral("question_length");
    QStringList clean;
    QSet<QString> seen;
    for (const QString& o : options) {
        const QString t = o.trimmed();
        if (t.isEmpty()) continue;
        if (t.size() > 120) return QStringLiteral("option_length");
        const QString key = t.simplified().toCaseFolded();
        if (seen.contains(key)) return QStringLiteral("duplicate");
        seen.insert(key);
        clean.append(t);
    }
    if (clean.size() < 2) return QStringLiteral("min_options");
    if (clean.size() > 30) return QStringLiteral("max_options");
    return {};
}

QString PollBoard::draftError(const QString& question, const QStringList& options) const {
    const QString code = draftCode(question, options);
    if (code == QLatin1String("question")) return t("Vui lòng đặt câu hỏi cho bình chọn.", "Please enter a poll question.");
    if (code == QLatin1String("question_length"))
        return t("Câu hỏi bình chọn tối đa 200 ký tự.", "The poll question can be at most 200 characters.");
    if (code == QLatin1String("option_length"))
        return t("Mỗi phương án tối đa 120 ký tự.", "Each option can be at most 120 characters.");
    if (code == QLatin1String("duplicate")) return t("Bạn đã tạo trùng phương án.", "You entered the same option twice.");
    if (code == QLatin1String("min_options"))
        return t("Bạn không thể tạo bình chọn ít hơn 2 phương án.", "A poll needs at least 2 options.");
    if (code == QLatin1String("max_options"))
        return t("Bạn đã tạo quá số lựa chọn cho phép (30).", "A poll can have at most 30 options.");
    return {};
}

QString PollBoard::templateText(const QString& raw) {
    QString t = raw;
    t.remove(QStringLiteral("%1$s"));
    t.remove(QStringLiteral("%2$s"));
    t.remove(QStringLiteral("\"\""));
    t.remove(QStringLiteral("“”"));
    return t.simplified();
}

void PollBoard::failPoll(const QString& vi, const QString& en, const QString& error, int code) const {
    if (code == kClosedPollError) notice(t("Bình chọn đã bị khóa nên không thể thay đổi.", "The poll is closed, so it can't be changed."));
    else failNotice(vi, en, error, code);
}

}
