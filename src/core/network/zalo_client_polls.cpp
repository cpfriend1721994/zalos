#include "zalo_client_internal.h"

namespace Zalos::Core::Network {

using namespace Detail;

void ZaloClient::createPoll(const QString& groupId, const QString& question, const QStringList& options,
                            const QVariantMap& settings) {
    if (groupId.isEmpty()) return;
    const QString problem = pollDraftError(question, options);
    if (!problem.isEmpty()) {
        emit notice(problem);
        return;
    }
    if (!m_isLoggedIn) {
        emit notice(L("Cần kết nối để tạo bình chọn", "Creating a poll needs a connection"));
        return;
    }
    QStringList clean;
    for (const QString& o : options) {
        if (!o.trimmed().isEmpty()) clean.append(o.trimmed());
    }
    m_apiClient->session()->createPoll(groupId, question.trimmed(), clean, settings,
        [this, groupId](bool ok, const QJsonValue& data, const QString& err, int code) {
            if (!ok) {
                emit notice(pollErrorText(L("Tạo bình chọn thất bại: ", "Couldn't create the poll: "), err, code));
                return;
            }
            const QJsonObject detail = data.toObject();
            const qint64 pollId = detail.value("poll_id").toVariant().toLongLong();
            if (pollId > 0) {
                m_pollGroups.insert(pollId, groupId);
                storePollDetail(pollId, detail);
            }
            m_ui->closeCreatePollModal();
        });
}

void ZaloClient::openPollDialog(qint64 pollId, const QString& groupId, bool voters) {
    if (pollId <= 0) return;
    if (!groupId.isEmpty()) m_pollGroups.insert(pollId, groupId);
    m_pollDialogId = pollId;
    m_pollDialogGroupId = groupId.isEmpty() ? m_pollGroups.value(pollId) : groupId;
    m_pollDialogVoters = voters;
    emit pollDialogChanged();
    refreshPoll(pollId, true);
}

void ZaloClient::closePollDialog() {
    if (m_pollDialogId == 0) return;
    m_pollDialogId = 0;
    m_pollDialogVoters = false;
    emit pollDialogChanged();
}

void ZaloClient::submitPollChoices(qint64 pollId, const QVariantList& selectedIds, const QStringList& newOptions,
                                   const QVariantList& newVoted) {
    if (pollId <= 0) return;
    if (!m_isLoggedIn) {
        emit notice(L("Cần kết nối để bình chọn", "Voting needs a connection"));
        return;
    }
    const QJsonObject detail = m_pollDetails.value(pollId);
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
            emit notice(L("Mỗi phương án tối đa 120 ký tự.", "Each option can be at most 120 characters."));
            return;
        }
        if (existing.contains(key)) {
            emit notice(L("Phương án được thêm đã tồn tại", "That option already exists"));
            return;
        }
        existing.insert(key);
        const bool voted = i < newVoted.size() && newVoted.at(i).toBool();
        if (voted) ++newVotedCount;
        added.append(QJsonObject{{"voted", voted}, {"content", text}});
    }
    if (currentOptions.size() + added.size() > 30) {
        emit notice(L("Bạn đã tạo quá số lựa chọn cho phép (30).", "A poll can have at most 30 options."));
        return;
    }
    if (!multi && ids.size() + newVotedCount > 1) {
        emit notice(L("Bình chọn này chỉ cho chọn một phương án.", "This poll allows only one choice."));
        return;
    }
    const bool wasJoined = detail.value("joined").toBool();
    if (ids.isEmpty() && added.isEmpty() && !wasJoined) {
        emit notice(selectedIds.isEmpty()
                        ? L("Hãy chọn một phương án trước khi bình chọn", "Choose an option before voting")
                        : L("Không xác định được phương án đã chọn, vui lòng thử lại", "Couldn't identify the selected option, please try again"));
        return;
    }
    auto done = [this, pollId, ids](bool ok, const QJsonValue& data, const QString& err, int code) {
        if (!ok) {
            emit notice(pollErrorText(L("Bình chọn thất bại: ", "Vote failed: "), err, code));
            refreshPoll(pollId, true);
            return;
        }
        const QJsonArray options = data.toObject().value("options").toArray();
        if (m_pollDetails.contains(pollId)) {
            QJsonObject merged = m_pollDetails.value(pollId);
            if (!options.isEmpty()) {
                merged["options"] = options;
            } else {
                QJsonArray marked;
                for (const QJsonValue& v : merged.value("options").toArray()) {
                    QJsonObject o = v.toObject();
                    o["voted"] = ids.contains(o.value("option_id").toInt());
                    marked.append(o);
                }
                merged["options"] = marked;
            }
            bool joined = false;
            for (const QJsonValue& v : merged.value("options").toArray()) joined = joined || v.toObject().value("voted").toBool();
            merged["joined"] = joined;
            storePollDetail(pollId, merged);
        }
        refreshPoll(pollId, true);
        QTimer::singleShot(2000, this, [this, pollId]() { refreshPoll(pollId, true); });
    };
    if (!added.isEmpty()) m_apiClient->session()->addPollOptions(pollId, added, ids, done);
    else m_apiClient->session()->votePoll(pollId, ids, done);
}

void ZaloClient::sharePoll(qint64 pollId) {
    if (pollId <= 0 || !m_isLoggedIn) return;
    m_apiClient->session()->sharePoll(pollId, [this](bool ok, const QJsonValue&, const QString& err, int code) {
        if (!ok) {
            emit notice(L("Không chia sẻ được bình chọn: ", "Failed to share poll: ") + friendlyError(err, code));
            return;
        }
        emit notice(L("Đã chia sẻ bình chọn vào nhóm", "Poll shared to the group"));
    });
}

void ZaloClient::lockPoll(qint64 pollId) {
    if (pollId <= 0 || !m_isLoggedIn) return;
    if (m_pollDetails.contains(pollId) && !canManagePoll(pollId, m_pollDetails.value(pollId))) {
        emit notice(L("Bạn không có quyền khóa bình chọn này", "You can't close this poll"));
        return;
    }
    m_apiClient->session()->lockPoll(pollId, [this, pollId](bool ok, const QJsonValue&, const QString& err, int code) {
        if (!ok) {
            emit notice(pollErrorText(L("Không khóa được bình chọn: ", "Couldn't close the poll: "), err, code));
            return;
        }
        refreshPoll(pollId, true);
        emit notice(L("Đã khóa bình chọn", "Poll closed"));
    });
}

void ZaloClient::refreshPoll(qint64 pollId, bool force) {
    if (!m_isLoggedIn || pollId <= 0) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!force && now - m_pollFetchedAt.value(pollId) < 30000) {
        if (m_pollDetails.contains(pollId)) m_messageModel->setPollData(pollId, pollView(pollId), m_pollGroups.value(pollId));
        return;
    }
    if (!m_pollFetchedAt.contains(pollId)) dropOldestIfFull(m_pollFetchedAt);
    m_pollFetchedAt.insert(pollId, now);
    m_apiClient->session()->fetchPollDetail(pollId, [this, pollId](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) {
            if (m_pollDialogId == pollId)
                emit notice(L("Có lỗi xảy ra khi lấy thông tin bình chọn", "Couldn't load the poll"));
            return;
        }
        storePollDetail(pollId, data.toObject());
    });
}

void ZaloClient::storePollDetail(qint64 pollId, const QJsonObject& detail) {
    if (pollId <= 0 || detail.isEmpty()) return;
    if (!m_pollDetails.contains(pollId)) dropOldestIfFull(m_pollDetails);
    m_pollDetails.insert(pollId, detail);
    m_messageModel->setPollData(pollId, pollView(pollId), m_pollGroups.value(pollId));
    refreshPollObject(pollId);
    ++m_pollRevision;
    emit pollRevisionChanged();
}

Zalos::Core::Models::PollView* ZaloClient::pollObject(qint64 pollId) {
    if (auto it = m_pollObjects.find(pollId); it != m_pollObjects.end()) return it.value();
    if (m_pollObjects.size() >= kMaxTrackedIds) {
        const QList<qint64> ids = m_pollObjects.keys();
        if (auto* oldest = m_pollObjects.take(ids.first())) oldest->deleteLater();
    }
    auto* view = new Models::PollView(this);
    m_pollObjects.insert(pollId, view);
    view->apply(pollId, pollView(pollId));
    return view;
}

void ZaloClient::refreshPollObject(qint64 pollId) {
    if (auto it = m_pollObjects.find(pollId); it != m_pollObjects.end()) it.value()->apply(pollId, pollView(pollId));
}

bool ZaloClient::canManagePoll(qint64 pollId, const QJsonObject& detail) const {
    if (m_myUid.isEmpty()) return false;
    if (idOf(detail.value("creator")) == m_myUid) return true;
    const QString gid = m_pollGroups.value(pollId, m_pollDialogGroupId);
    const auto roster = m_groupRosters.constFind(gid);
    return roster != m_groupRosters.cend() && (roster->creator == m_myUid || roster->admins.contains(m_myUid));
}

bool ZaloClient::pollCanPick(qint64 pollId) const {
    const QVariantMap view = pollView(pollId);
    return view.value("can_vote").toBool() && view.value("lock_reason").toString().isEmpty();
}

bool ZaloClient::pollJoined(qint64 pollId) const {
    return pollView(pollId).value("joined").toBool();
}

bool ZaloClient::pollMultiChoice(qint64 pollId) const {
    return pollView(pollId).value("allow_multi_choices").toBool();
}

QVariantMap ZaloClient::pollView(qint64 pollId) const {
    const auto it = m_pollDetails.constFind(pollId);
    if (it == m_pollDetails.cend()) return {{"poll_id", pollId}, {"loaded", false}};
    return buildPollView(it.value(), m_myUid, canManagePoll(pollId, it.value()), QDateTime::currentMSecsSinceEpoch(),
                         [this](const QString& uid) {
                             if (uid == m_myUid) return qMakePair(m_userName, m_userAvatar);
                             return qMakePair(displayNameOf(uid), avatarOf(uid));
                         });
}

QVariantMap ZaloClient::buildPollView(const QJsonObject& d, const QString& myUid, bool canManage, qint64 nowMs,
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

QString ZaloClient::pollDraftCode(const QString& question, const QStringList& options) {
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

QString ZaloClient::pollDraftError(const QString& question, const QStringList& options) const {
    const QString code = pollDraftCode(question, options);
    if (code == QLatin1String("question")) return L("Vui lòng đặt câu hỏi cho bình chọn.", "Please enter a poll question.");
    if (code == QLatin1String("question_length"))
        return L("Câu hỏi bình chọn tối đa 200 ký tự.", "The poll question can be at most 200 characters.");
    if (code == QLatin1String("option_length"))
        return L("Mỗi phương án tối đa 120 ký tự.", "Each option can be at most 120 characters.");
    if (code == QLatin1String("duplicate")) return L("Bạn đã tạo trùng phương án.", "You entered the same option twice.");
    if (code == QLatin1String("min_options"))
        return L("Bạn không thể tạo bình chọn ít hơn 2 phương án.", "A poll needs at least 2 options.");
    if (code == QLatin1String("max_options"))
        return L("Bạn đã tạo quá số lựa chọn cho phép (30).", "A poll can have at most 30 options.");
    return {};
}

QString ZaloClient::pollTemplateText(const QString& raw) {
    QString t = raw;
    t.remove(QStringLiteral("%1$s"));
    t.remove(QStringLiteral("%2$s"));
    t.remove(QStringLiteral("\"\""));
    t.remove(QStringLiteral("“”"));
    return t.simplified();
}

QString ZaloClient::pollErrorText(const QString& prefix, const QString& err, int code) const {
    if (code == 166) return L("Bình chọn đã bị khóa nên không thể thay đổi.", "The poll is closed, so it can't be changed.");
    return prefix + friendlyError(err, code);
}

}
