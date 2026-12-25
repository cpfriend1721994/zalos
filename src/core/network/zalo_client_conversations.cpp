#include "epoch_time.h"
#include "network/group_admin.h"
#include "network/label_manager.h"
#include "views/label_views.h"
#include "network/zalo_api_client.h"
#include "offline/media_archive.h"
#include "zalo_client_internal.h"
#include "background_job.h"
#include "bank_catalog.h"
#include "platform/app_settings.h"
#include "json_view.h"
#include "guarded_network_access_manager.h"

#include <QPointer>

#include <functional>
#include <memory>
#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;
bool ZaloClient::currentConversationIsGroup() const {
    return !m_currentConvId.isEmpty() &&
           (m_groupIds.contains(m_currentConvId) || m_conversationModel->conversation(m_currentConvId).isGroup);
}

int ZaloClient::currentConversationMemberCount() const {
    return m_groups.value(m_currentConvId).memberCount;
}

int ZaloClient::currentGroupPendingCount() const {
    return m_groupAdmin->pendingCountFor(m_currentConvId);
}

bool ZaloClient::currentConversationPinned() const {
    return m_conversationModel->conversation(m_currentConvId).isPinned;
}

bool ZaloClient::currentConversationMuted() const {
    return m_mutedIds.contains(m_currentConvId);
}

QString ZaloClient::myCloudId() const {
    return m_apiClient->session()->send2meId();
}

QString ZaloClient::myCloudAvatar() const {
    const QString id = myCloudId();
    if (id.isEmpty()) return {};
    const QString u = m_users.value(id).avatar;
    if (!u.isEmpty()) return u;
    if (m_conversationModel) {
        const QString c = m_conversationModel->conversation(id).avatarUrl;
        if (!c.isEmpty()) return c;
    }
    return currentConversationIsCloud() ? m_currentConvAvatar : QString();
}

void ZaloClient::openMyCloud() {
    const QString id = myCloudId();
    if (id.isEmpty()) {
        emit notice(L("My Documents chưa sẵn sàng.", "My Documents isn't available yet."));
        return;
    }
    openConversationWithContact(id, L("My Documents", "My Documents"), m_users.value(id).avatar);
}

void ZaloClient::openMessagesTab() {
    setCurrentNavigationTab(QStringLiteral("messages"));
    const QString cloud = myCloudId();
    if (m_currentConvId.isEmpty() || cloud.isEmpty() || m_currentConvId != cloud) return;
    if (!m_lastChatId.isEmpty() && m_lastChatId != cloud && m_conversationModel->contains(m_lastChatId)) {
        selectConversation(m_lastChatId, QString(), QString());
    } else {
        openWelcomeScreen();
    }
}

QVariantList ZaloClient::cloudSharedItems(const QString& kind) const {
    QVariantList items = cloudSharedItemsUnkeyed(kind);
    for (auto& item : items) {
        QVariantMap m = item.toMap();
        const qint64 ts = m.value(QStringLiteral("ts")).toLongLong();
        m[QStringLiteral("dayKey")] = ts >= 946684800000LL
            ? QDateTime::fromMSecsSinceEpoch(ts).toString(QStringLiteral("yyyy-MM-dd"))
            : QString();
        item = m;
    }
    return items;
}

QVariantList ZaloClient::cloudSharedItemsUnkeyed(const QString& kind) const {
    const QString cloudId = myCloudId();
    if (cloudId.isEmpty() || !m_isLoggedIn) {
        return {};
    }

    auto tagList = [this](const QVariantList& list, const QString& type) {
        QVariantList out;
        out.reserve(list.size());
        for (const QVariant& item : list) {
            QVariantMap m = item.toMap();
            const bool isVideo = m.value(QStringLiteral("isVideo")).toBool();
            const QString itemType = type == QLatin1String("media") && isVideo ? QStringLiteral("video") : type;
            m[QStringLiteral("itemType")] = itemType;
            if (m.value(QStringLiteral("title")).toString().isEmpty()) {
                QString fallback = L("Liên kết", "Link");
                if (itemType == QLatin1String("media")) {
                    fallback = L("Hình ảnh", "Photo");
                } else if (itemType == QLatin1String("video")) {
                    fallback = QStringLiteral("Video");
                } else if (itemType == QLatin1String("file")) {
                    fallback = L("Tập tin", "File");
                } else if (itemType == QLatin1String("voice")) {
                    fallback = L("Tin nhắn thoại", "Voice message");
                } else if (itemType == QLatin1String("map")) {
                    fallback = L("Vị trí được chia sẻ", "Shared location");
                } else if (itemType == QLatin1String("bank")) {
                    fallback = L("Thông tin chuyển khoản", "Bank transfer details");
                }
                m[QStringLiteral("title")] = fallback;
            }
            out.append(m);
        }
        return out;
    };
    auto onlyType = [](const QVariantList& list, const QString& type) {
        QVariantList out;
        for (const QVariant& item : list) {
            if (item.toMap().value(QStringLiteral("itemType")).toString() == type) out.append(item);
        }
        return out;
    };

    if (m_currentConvId == cloudId && m_messageModel) {
        if (kind == QLatin1String("media") || kind == QLatin1String("video"))
            return onlyType(tagList(m_messageModel->sharedItems(QStringLiteral("media"), 200), QStringLiteral("media")), kind);
        if (kind == QLatin1String("file") || kind == QLatin1String("link") || kind == QLatin1String("voice")
            || kind == QLatin1String("map") || kind == QLatin1String("bank"))
            return tagList(m_messageModel->sharedItems(kind, 100), kind);
        QVariantList all;
        for (const QString& part : {QStringLiteral("media"), QStringLiteral("file"), QStringLiteral("link"),
                                    QStringLiteral("voice"), QStringLiteral("map"), QStringLiteral("bank")}) {
            all.append(tagList(m_messageModel->sharedItems(part, 50), part));
        }
        std::sort(all.begin(), all.end(), [](const QVariant& a, const QVariant& b) {
            return a.toMap().value("ts").toLongLong() > b.toMap().value("ts").toLongLong();
        });
        return all;
    }

    if (!m_offlineStore) return {};
    const auto msgs = m_offlineStore->loadMessages(cloudId, nullptr, 300);
    static const QRegularExpression urlRegex(QStringLiteral(R"(https?://[^\s<>"']+)"));

    QVariantList mediaList;
    QVariantList videoList;
    QVariantList fileList;
    QVariantList voiceList;
    QVariantList linkList;
    QVariantList mapList;
    QVariantList bankList;

    for (int i = msgs.size() - 1; i >= 0; --i) {
        const auto& m = msgs.at(i);
        if (m.isRecalled) continue;
        QVariantMap e{
            {QStringLiteral("msgId"), m.id},
            {QStringLiteral("senderName"), resolvedSenderName(m)},
            {QStringLiteral("ts"), m.ts},
            {QStringLiteral("timeStr"), m.timeStr}
        };

        if (m.messageType == QLatin1String("image") || m.messageType == QLatin1String("video")) {
            if (m.mediaUrl.isEmpty()) continue;
            const bool isVid = (m.messageType == QLatin1String("video"));
            e[QStringLiteral("itemType")] = isVid ? QStringLiteral("video") : QStringLiteral("media");
            e[QStringLiteral("thumb")] = m.mediaUrl;
            e[QStringLiteral("url")] = m.href.isEmpty() ? m.mediaUrl : m.href;
            e[QStringLiteral("isVideo")] = isVid;
            e[QStringLiteral("title")] = m.text.isEmpty() ? (isVid ? QStringLiteral("Video") : L("Hình ảnh", "Photo")) : m.text;
            if (isVid) {
                e[QStringLiteral("fileSize")] = m.fileSize;
                videoList.append(e);
            } else {
                mediaList.append(e);
            }
        } else if (m.messageType == QLatin1String("file")) {
            e[QStringLiteral("itemType")] = QStringLiteral("file");
            e[QStringLiteral("title")] = m.text.isEmpty() ? L("Tập tin", "File") : m.text;
            e[QStringLiteral("url")] = m.href.isEmpty() ? m.mediaUrl : m.href;
            e[QStringLiteral("fileSize")] = m.fileSize;
            fileList.append(e);
        } else if (m.messageType == QLatin1String("voice")) {
            if (m.href.isEmpty()) continue;
            e[QStringLiteral("itemType")] = QStringLiteral("voice");
            e[QStringLiteral("title")] = m.text.isEmpty() ? L("Tin nhắn thoại", "Voice message") : m.text;
            e[QStringLiteral("url")] = m.href;
            e[QStringLiteral("fileSize")] = m.fileSize;
            voiceList.append(e);
        } else if (m.messageType == QLatin1String("link")) {
            e[QStringLiteral("itemType")] = QStringLiteral("link");
            e[QStringLiteral("url")] = m.href;
            e[QStringLiteral("title")] = m.text.isEmpty() ? m.href : m.text;
            e[QStringLiteral("thumb")] = m.mediaUrl;
            linkList.append(e);
        } else if (m.messageType == QLatin1String("location")) {
            e[QStringLiteral("itemType")] = QStringLiteral("map");
            e[QStringLiteral("url")] = m.href;
            e[QStringLiteral("title")] = m.text.isEmpty() ? L("Vị trí được chia sẻ", "Shared location") : m.text;
            e[QStringLiteral("thumb")] = m.mediaUrl;
            mapList.append(e);
        } else if (m.messageType == QLatin1String("bankcard")) {
            e[QStringLiteral("itemType")] = QStringLiteral("bank");
            e[QStringLiteral("title")] = m.text.isEmpty() ? L("Thông tin chuyển khoản", "Bank transfer details") : m.text;
            e[QStringLiteral("binBank")] = m.extra.value(QStringLiteral("binBank")).toInt();
            bankList.append(e);
        } else {
            const auto match = urlRegex.match(m.text);
            if (match.hasMatch()) {
                QString link = match.captured(0);
                while (!link.isEmpty() && QStringLiteral(".,;:!?)]}").contains(link.back())) link.chop(1);
                e[QStringLiteral("itemType")] = QStringLiteral("link");
                e[QStringLiteral("url")] = link;
                e[QStringLiteral("title")] = link;
                linkList.append(e);
            }
        }
    }

    if (kind == QLatin1String("media")) return mediaList;
    if (kind == QLatin1String("video")) return videoList;
    if (kind == QLatin1String("file")) return fileList;
    if (kind == QLatin1String("link")) return linkList;
    if (kind == QLatin1String("voice")) return voiceList;
    if (kind == QLatin1String("map")) return mapList;
    if (kind == QLatin1String("bank")) return bankList;

    QVariantList all = mediaList;
    all.append(videoList);
    all.append(fileList);
    all.append(linkList);
    all.append(voiceList);
    all.append(mapList);
    all.append(bankList);
    std::sort(all.begin(), all.end(), [](const QVariant& a, const QVariant& b) {
        return a.toMap().value("ts").toLongLong() > b.toMap().value("ts").toLongLong();
    });
    return all;
}

void ZaloClient::openConversationWithContact(const QString& id, const QString& name, const QString& avatarUrl) {
    if (!id.isEmpty() && id == m_myUid) {
        openMyCloud();
        return;
    }
    const bool isGroup = isGroupThread(id);
    if (!m_conversationModel->contains(id)) {
        ensureConversation(id, isGroup);
        m_conversationModel->updateProfile(id, name, avatarUrl);
        if (m_offlineStore && m_conversationModel->contains(id)) m_offlineStore->saveConversation(m_conversationModel->conversation(id));
    }
    setCurrentNavigationTab("messages");
    selectConversation(id, name, avatarUrl);
}

void ZaloClient::openContactAtRow(int row) {
    if (!m_contactModel) return;
    const QString id = m_contactModel->idAtRow(row);
    if (id.isEmpty()) return;
    if (id != myCloudId() && m_contactModel->isPersonAtRow(row)) {
        viewProfile(id);
        return;
    }
    openConversationWithContact(id, m_contactModel->nameAtRow(row), m_contactModel->avatarAtRow(row));
}

void ZaloClient::openConversationAtRow(int row) {
    if (!m_conversationModel) return;
    const QString targetId = m_conversationModel->idAtRow(row);
    if (targetId.isEmpty()) return;
    if (needsHiddenPin(targetId)) {
        requestHiddenFlow(QStringLiteral("open"), targetId, false);
        return;
    }
    selectConversation(targetId, QString(), QString());
}

void ZaloClient::findUserByPhone(const QString& phone) {
    if (!m_isLoggedIn) {
        emit userSearchFinished(false, {}, L("Bạn cần đăng nhập trước.", "Please sign in first."));
        return;
    }
    const QString cleaned = phone.trimmed();
    m_apiClient->session()->findUserByPhone(cleaned, [this, cleaned](bool ok, const QJsonValue& data, const QString& error, int code) {
        const QJsonObject obj = data.toObject();
        const QString uid = idOf(obj.value("uid"));
        if (!ok || uid.isEmpty()) {
            QString msg;
            if (code == 312 || code == 313) {
                msg = L("Bạn đã vượt quá giới hạn tìm kiếm theo số điện thoại trong giờ. Vui lòng thử lại sau.",
                        "Hourly phone search limit reached. Please try again later.");
            } else if (code == 216 || ok) {
                msg = L("Số điện thoại chưa đăng ký Zalo hoặc không cho phép tìm kiếm.",
                        "This number isn't on Zalo or doesn't allow search.");
            } else {
                msg = L("Không tìm được: ", "Search failed: ") + friendlyError(error, code);
            }
            emit userSearchFinished(false, {}, msg);
            return;
        }
        QVariantMap profile;
        profile["uid"] = uid;
        profile["name"] = pickName(obj);
        profile["avatar"] = obj.value("avatar").toString();
        profile["isFriend"] = m_friendIds.contains(uid);
        profile["subtitle"] = cleaned;
        m_users[uid] = {profile["name"].toString(), profile["avatar"].toString(), 0};
        noteAccountFlags(uid, obj);
        emit userSearchFinished(true, profile, QString());
    });
}

void ZaloClient::sendFriendRequest(const QString& uid, const QString& message) {
    m_apiClient->session()->sendFriendRequest(uid, message, [this, uid](bool ok, const QJsonValue&, const QString& error, int code) {
        if (ok) setProfileFriendRequestState(uid, 1);
        emit friendRequestFinished(ok, ok ? L("Đã gửi lời mời kết bạn.", "Friend request sent.")
                                          : L("Không gửi được lời mời: ", "Couldn't send the request: ") + friendlyError(error, code));
    });
}

void ZaloClient::createGroup(const QString& name, const QStringList& members) {
    if (members.size() < 2) {
        emit groupCreateFinished(false, L("Nhóm cần ít nhất 3 thành viên (gồm cả bạn).",
                                          "A group needs at least 3 members including you."));
        return;
    }
    m_apiClient->session()->createGroup(name, members,
        [this, name](bool ok, const QJsonValue& data, const QString& error, int code) {
            if (!ok) {
                emit groupCreateFinished(false, L("Không tạo được nhóm: ", "Couldn't create the group: ") + friendlyError(error, code));
                return;
            }
            const QString groupId = idOf(data.toObject().value("groupId"));
            emit groupCreateFinished(true, L("Đã tạo nhóm.", "Group created."));
            if (!groupId.isEmpty()) {
                m_groupIds.insert(groupId);
                m_groups[groupId] = {name, QString(), 0};
                loadGroupInfo({groupId});
                openConversationWithContact(groupId, name, QString());
            }
        });
}

void ZaloClient::pinConversation(const QString& id) {
    if (id.isEmpty()) return;
    const bool pinned = !m_conversationModel->conversation(id).isPinned;
    const bool isGroup = isGroupThread(id);
    m_apiClient->session()->apiPost("conversation", "/api/pinconvers/updatev2",
        {{"actionType", pinned ? 1 : 2}, {"conversations", QJsonArray{(isGroup ? "g" : "u") + id}}},
        [this, id, pinned](bool ok, const QJsonValue&, const QString&, int) {
            if (!ok) {
                emit notice(L("Không thể cập nhật ghim hội thoại.", "Couldn't update the pinned state."));
                return;
            }
            m_conversationModel->setPinned(id, pinned);
            if (m_offlineStore && m_conversationModel->contains(id)) m_offlineStore->saveConversation(m_conversationModel->conversation(id));
            emit currentConversationFlagsChanged();
        });
}

void ZaloClient::muteConversation(const QString& id) {
    if (id.isEmpty()) return;
    muteConversationFor(id, isThreadMuted(id) ? 0 : -1);
}

void ZaloClient::muteConversationFor(const QString& id, int seconds) {
    if (id.isEmpty()) return;
    setMuteWithResult(id, seconds, [this](bool ok, const QString& error, int code) {
        failNoticeIf(ok, "Không thể thay đổi thông báo của hội thoại: ", "Couldn't change notifications for this chat: ", error, code);
    });
}

void ZaloClient::setMuteWithResult(const QString& id, int seconds, BulkStepDone done) {
    qint64 duration = seconds;
    if (seconds == -2) {
        const QDateTime now = QDateTime::currentDateTime();
        QDateTime next(now.date(), QTime(8, 0));
        if (now.time().hour() >= 8) next = next.addDays(1);
        duration = qMax<qint64>(60, now.secsTo(next));
    }
    const bool mute = duration != 0;
    const quint64 gen = m_logoutGen;
    m_apiClient->session()->setMute(id, isGroupThread(id), duration,
        [this, id, mute, duration, gen, done](bool ok, const QJsonValue&, const QString& error, int code) {
            if (gen != m_logoutGen) return;
            if (ok) {
                ++m_muteSyncEpoch;
                if (mute) {
                    m_mutedIds.insert(id);
                    m_muteUntil.insert(id, duration > 0 ? QDateTime::currentMSecsSinceEpoch() + duration * 1000 : 0);
                } else {
                    m_mutedIds.remove(id);
                    m_muteUntil.remove(id);
                }
                m_conversationModel->setMuted(id, mute);
                if (m_offlineStore && m_conversationModel->contains(id)) m_offlineStore->saveConversation(m_conversationModel->conversation(id));
                emit currentConversationFlagsChanged();
            }
            done(ok, error, code);
        });
}

bool ZaloClient::isThreadMuted(const QString& threadId) {
    if (!m_mutedIds.contains(threadId)) return false;
    const qint64 until = m_muteUntil.value(threadId, 0);
    if (until > 0 && until <= QDateTime::currentMSecsSinceEpoch()) {
        m_mutedIds.remove(threadId);
        m_muteUntil.remove(threadId);
        m_conversationModel->setMuted(threadId, false);
        if (m_offlineStore && m_conversationModel->contains(threadId)) m_offlineStore->saveConversation(m_conversationModel->conversation(threadId));
        return false;
    }
    return true;
}

void ZaloClient::toggleUnreadMark(const QString& id) {
    if (id.isEmpty() || !m_isLoggedIn) return;
    setUnreadMarkWithResult(id, !m_markedUnread.contains(id), [this](bool ok, const QString& error, int code) {
        failNoticeIf(ok, "Không thể đánh dấu hội thoại: ", "Couldn't mark the conversation: ", error, code);
    });
}

void ZaloClient::setUnreadMarkWithResult(const QString& id, bool unread, BulkStepDone done) {
    const quint64 gen = m_logoutGen;
    m_apiClient->session()->setUnreadMark(id, isGroupThread(id), unread,
        [this, id, unread, gen, done](bool ok, const QJsonValue&, const QString& error, int code) {
            if (gen != m_logoutGen) return;
            if (ok) {
                if (unread) {
                    m_markedUnread.insert(id);
                    if (m_conversationModel->conversation(id).unreadCount == 0) m_conversationModel->setUnreadCount(id, 1);
                } else {
                    m_markedUnread.remove(id);
                    m_conversationModel->clearUnread(id);
                }
                if (m_offlineStore && m_conversationModel->contains(id)) m_offlineStore->saveConversation(m_conversationModel->conversation(id));
            }
            done(ok, error, code);
        });
}

void ZaloClient::deleteConversation(const QString& id) {
    if (id.isEmpty()) return;
    if (m_readOnlyThreads.contains(id)) {
        purgeConversation(id, [](bool) {});
        if (!isGroupChatDeleted(id)) {
            m_readOnlyThreads.remove(id);
            saveReadOnlyThreads();
        }
        emit notice(L("Đã xóa hội thoại.", "Conversation deleted."));
        return;
    }
    auto restore = [this, id]() {
        if (m_deleteRestore.contains(id)) m_conversationModel->upsertConversation(m_deleteRestore.take(id));
    };
    if (!m_isLoggedIn) {
        restore();
        return;
    }
    const QString lastId = m_messageModel->latestMessageId(id);
    const QJsonObject last = rawMessage(lastId);
    if (last.isEmpty()) {
        restore();
        emit notice(L("Chưa tải được tin nhắn mới nhất của hội thoại nên chưa thể xóa. Hãy mở hội thoại rồi thử lại.",
                      "The latest message of this chat isn't loaded yet. Open the chat and try again."));
        return;
    }
    m_apiClient->session()->deleteConversation(id, isGroupThread(id), last,
        [this, id, lastId, restore](bool ok, const QJsonValue&, const QString& error, int code) {
            if (!ok) {
                restore();
                failNotice("Không thể xóa hội thoại: ", "Couldn't delete the conversation: ", error, code);
                return;
            }
            const bool undoFlow = m_deleteRestore.contains(id);
            const auto restoredItem = m_deleteRestore.take(id);
            m_messageModel->removeMessagesUpTo(id, lastId);
            const bool partial = m_messageModel->threadSize(id) > 0;
            if (partial) {
                if (undoFlow) m_conversationModel->upsertConversation(restoredItem);
            } else {
                if (id == m_currentConvId) openWelcomeScreen();
                m_messageModel->clearThread(id);
                m_conversationModel->removeConversation(id);
                m_historyLoaded.remove(id);
                m_historyExhausted.remove(id);
                m_cloudPageState.remove(id);
                m_markedUnread.remove(id);
                if (m_mediaArchive) m_mediaArchive->removeForConversation(id);
            }
            deleteLocalHistoryAsync(id, lastId, !partial, [this, undoFlow](bool localOk) {
                if (!localOk) {
                    emit notice(L("Đã xóa trên Zalo nhưng chưa xóa được lịch sử trên máy.",
                                  "Deleted on Zalo, but its local history couldn't be cleared."));
                } else if (!undoFlow) {
                    emit notice(L("Đã xóa hội thoại.", "Conversation deleted."));
                }
            });
        });
}

void ZaloClient::purgeConversation(const QString& id, std::function<void(bool)> done) {
    if (id == m_currentConvId) openWelcomeScreen();
    m_messageModel->clearThread(id);
    m_conversationModel->removeConversation(id);
    m_historyLoaded.remove(id);
    m_historyExhausted.remove(id);
    m_cloudPageState.remove(id);
    m_markedUnread.remove(id);
    m_groupIds.remove(id);
    m_groups.remove(id);
    m_groupVersions.remove(id);
    m_groupRosters.remove(id);
    m_groupMembersCache.remove(id);
    deleteLocalHistoryAsync(id, QString(), true, std::move(done));
    if (m_mediaArchive) m_mediaArchive->removeForConversation(id);
    rebuildContacts();
}

void ZaloClient::deleteLeftGroupChat(const QString& groupId) {
    m_readOnlyThreads.insert(groupId, QStringLiteral("deleted"));
    saveReadOnlyThreads();
    dropLockedDraft(groupId);
    purgeConversation(groupId, [this](bool localOk) {
        emit notice(localOk ? L("Đã rời nhóm và xóa cuộc trò chuyện", "Left the group and deleted the chat")
                            : L("Đã rời nhóm nhưng chưa xóa được lịch sử trên máy.",
                                "Left the group, but its local history couldn't be cleared."));
    });
}

void ZaloClient::restoreDeletedGroupChat(const QString& groupId) {
    if (!isGroupChatDeleted(groupId)) return;
    m_readOnlyThreads.remove(groupId);
    saveReadOnlyThreads();
}

void ZaloClient::deleteLocalHistoryAsync(const QString& convId, const QString& lastMsgId, bool wholeConversation,
                                         std::function<void(bool)> done) {
    if (!m_offlineStore) {
        QMetaObject::invokeMethod(this, [done]() { done(true); }, Qt::QueuedConnection);
        return;
    }
    const QString path = m_offlineStore->databasePath();
    runInBackground<bool>(
        this,
        [path, convId, lastMsgId, wholeConversation]() {
            return Offline::ZaloOfflineStore::deleteMessagesUpToAt(path, convId, lastMsgId, wholeConversation);
        },
        [this, done](bool ok) {
            emit notificationSourcesChanged();
            done(ok);
        });
}

void ZaloClient::deleteConversationWithUndo(const QString& id) {
    if (id.isEmpty() || !m_conversationModel->contains(id)) return;
    stageConversationDeletes({id});
}

void ZaloClient::stageConversationDeletes(const QStringList& ids) {
    commitPendingDelete();
    m_conversationModel->beginBatch();
    for (const QString& id : ids) {
        if (!m_conversationModel->contains(id)) continue;
        m_pendingDeleteItems.append(m_conversationModel->conversation(id));
        if (id == m_currentConvId) openWelcomeScreen();
        m_conversationModel->removeConversation(id);
    }
    m_conversationModel->endBatch();
    if (m_pendingDeleteItems.isEmpty()) return;
    m_pendingDeleteTimer->start();
    emit pendingDeleteChanged();
}

void ZaloClient::undoDeleteConversation() {
    if (m_pendingDeleteItems.isEmpty()) return;
    m_pendingDeleteTimer->stop();
    m_conversationModel->beginBatch();
    for (const Models::ConversationItem& item : std::as_const(m_pendingDeleteItems)) m_conversationModel->upsertConversation(item);
    m_conversationModel->endBatch();
    m_pendingDeleteItems.clear();
    emit pendingDeleteChanged();
}

void ZaloClient::commitPendingDelete() {
    if (m_pendingDeleteItems.isEmpty()) return;
    m_pendingDeleteTimer->stop();
    const QVector<Models::ConversationItem> items = std::exchange(m_pendingDeleteItems, {});
    for (const Models::ConversationItem& item : items) m_deleteRestore.insert(item.id, item);
    emit pendingDeleteChanged();
    for (const Models::ConversationItem& item : items) m_deleteQueue.append(item.id);
    pumpDeleteQueue();
}

void ZaloClient::pumpDeleteQueue() {
    if (m_deleteQueue.isEmpty() || m_deleteQueueTimer->isActive()) return;
    deleteConversation(m_deleteQueue.takeFirst());
    m_deleteQueueTimer->start();
}


QStringList ZaloClient::selectableConversationIds(const QStringList& ids) const {
    QStringList out;
    out.reserve(ids.size());
    const bool revealHidden = m_conversationModel->hiddenPinReveal();
    for (const QString& id : ids) {
        if (id.isEmpty() || out.contains(id) || !m_conversationModel->contains(id)) continue;
        if (!revealHidden && isConversationHidden(id)) continue;
        out.append(id);
    }
    return out;
}

Views::ConversationBulkState* ZaloClient::bulkStateOf(const QStringList& ids) {
    Views::ConversationBulkState::Snapshot snap;
    const QStringList live = selectableConversationIds(ids);
    snap.ids = live;
    snap.count = static_cast<int>(live.size());
    if (snap.count > 0) {
        snap.allPinned = true;
        snap.allMuted = true;
        snap.allArchived = true;
        snap.commonLabelId = m_conversationModel->conversation(live.constFirst()).labelId;
    }
    for (const QString& id : live) {
        const Models::ConversationItem item = m_conversationModel->conversation(id);
        snap.allPinned = snap.allPinned && item.isPinned;
        snap.allMuted = snap.allMuted && item.isMuted;
        snap.allArchived = snap.allArchived && m_archivedThreads.contains(id);
        snap.anyUnread = snap.anyUnread || item.unreadCount > 0 || m_markedUnread.contains(id);
        if (item.labelId != snap.commonLabelId) snap.commonLabelId = 0;
    }
    m_bulkState->apply(snap);
    return m_bulkState;
}

bool ZaloClient::requireOnlineForBulk() {
    if (m_isLoggedIn && m_apiClient->session()) return true;
    emit notice(L("Cần kết nối tới Zalo để thực hiện thao tác này.", "Connect to Zalo to do this."));
    return false;
}

ZaloClient::BulkStepDone ZaloClient::bulkTally(int total, const QString& vi, const QString& en) {
    struct Tally {
        int pending{0};
        int failed{0};
        QString error;
        int code{0};
    };
    auto tally = std::make_shared<Tally>();
    tally->pending = total;
    QPointer<ZaloClient> self(this);
    return [self, tally, total, vi, en](bool ok, const QString& error, int code) {
        if (!ok) {
            ++tally->failed;
            tally->error = error;
            tally->code = code;
        }
        if (--tally->pending > 0 || !self || tally->failed == 0) return;
        self->failNotice(vi.arg(tally->failed).arg(total), en.arg(tally->failed).arg(total), tally->error, tally->code);
    };
}

void ZaloClient::pinConversations(const QStringList& ids, bool pin) {
    QStringList targets;
    for (const QString& id : selectableConversationIds(ids)) {
        if (m_conversationModel->conversation(id).isPinned != pin) targets.append(id);
    }
    if (targets.isEmpty() || !requireOnlineForBulk()) return;
    QJsonArray convs;
    for (const QString& id : std::as_const(targets)) convs.append((isGroupThread(id) ? "g" : "u") + id);
    const quint64 gen = m_logoutGen;
    m_apiClient->session()->apiPost("conversation", "/api/pinconvers/updatev2",
        {{"actionType", pin ? 1 : 2}, {"conversations", convs}},
        [this, targets, pin, gen](bool ok, const QJsonValue&, const QString& error, int code) {
            if (gen != m_logoutGen) return;
            if (!ok) {
                if (pin) failNotice("Không thể ghim hội thoại: ", "Couldn't pin the conversations: ", error, code);
                else failNotice("Không thể bỏ ghim hội thoại: ", "Couldn't unpin the conversations: ", error, code);
                return;
            }
            m_conversationModel->beginBatch();
            if (m_offlineStore) m_offlineStore->beginBatch();
            for (const QString& id : targets) {
                m_conversationModel->setPinned(id, pin);
                if (m_offlineStore && m_conversationModel->contains(id)) m_offlineStore->saveConversation(m_conversationModel->conversation(id));
            }
            if (m_offlineStore) m_offlineStore->endBatch();
            m_conversationModel->endBatch();
            if (targets.contains(m_currentConvId)) emit currentConversationFlagsChanged();
            const QString n = QString::number(targets.size());
            emit notice(pin ? L("Đã ghim %1 hội thoại", "Pinned %1 conversations").arg(n)
                            : L("Đã bỏ ghim %1 hội thoại", "Unpinned %1 conversations").arg(n));
        });
}

void ZaloClient::markConversationsRead(const QStringList& ids) {
    QStringList marked;
    QStringList unread;
    for (const QString& id : selectableConversationIds(ids)) {
        if (m_markedUnread.contains(id)) marked.append(id);
        else if (m_conversationModel->conversation(id).unreadCount > 0) unread.append(id);
    }
    markReadAndDismiss(unread);
    if (marked.isEmpty() || !requireOnlineForBulk()) return;
    const BulkStepDone done = bulkTally(static_cast<int>(marked.size()),
                                        QStringLiteral("Không thể đánh dấu đã đọc %1/%2 hội thoại: "),
                                        QStringLiteral("Couldn't mark %1/%2 conversations as read: "));
    for (const QString& id : std::as_const(marked)) setUnreadMarkWithResult(id, false, done);
}

void ZaloClient::markConversationsUnread(const QStringList& ids) {
    QStringList targets;
    for (const QString& id : selectableConversationIds(ids)) {
        if (!m_markedUnread.contains(id) && m_conversationModel->conversation(id).unreadCount == 0) targets.append(id);
    }
    if (targets.isEmpty() || !requireOnlineForBulk()) return;
    const BulkStepDone done = bulkTally(static_cast<int>(targets.size()),
                                        QStringLiteral("Không thể đánh dấu chưa đọc %1/%2 hội thoại: "),
                                        QStringLiteral("Couldn't mark %1/%2 conversations as unread: "));
    for (const QString& id : std::as_const(targets)) setUnreadMarkWithResult(id, true, done);
}

void ZaloClient::muteConversationsFor(const QStringList& ids, int seconds) {
    QStringList targets;
    for (const QString& id : selectableConversationIds(ids)) {
        if (seconds != 0 || m_conversationModel->conversation(id).isMuted) targets.append(id);
    }
    if (targets.isEmpty() || !requireOnlineForBulk()) return;
    const BulkStepDone done = bulkTally(static_cast<int>(targets.size()),
                                        QStringLiteral("Không thể thay đổi thông báo của %1/%2 hội thoại: "),
                                        QStringLiteral("Couldn't change notifications for %1/%2 chats: "));
    for (const QString& id : std::as_const(targets)) setMuteWithResult(id, seconds, done);
}

void ZaloClient::archiveConversations(const QStringList& ids, bool archive) {
    QStringList targets;
    for (const QString& id : selectableConversationIds(ids)) {
        if (m_archivedThreads.contains(id) != archive) targets.append(id);
    }
    if (targets.isEmpty() || !requireOnlineForBulk()) return;
    const BulkStepDone done = bulkTally(static_cast<int>(targets.size()),
                                        QStringLiteral("Không thể chuyển %1/%2 hội thoại: "),
                                        QStringLiteral("Couldn't move %1/%2 conversations: "));
    for (const QString& id : std::as_const(targets)) archiveConversationWithResult(id, archive, done);
}

void ZaloClient::labelConversations(const QStringList& ids, int labelId) {
    const QStringList targets = selectableConversationIds(ids);
    if (targets.isEmpty() || labelId <= 0 || !requireOnlineForBulk()) return;
    m_labelManager->assignMany(targets, labelId);
}

void ZaloClient::deleteConversationsWithUndo(const QStringList& ids) {
    const QStringList live = selectableConversationIds(ids);
    if (live.isEmpty()) return;
    QStringList ready;
    int notLoaded = 0;
    int needsOnline = 0;
    for (const QString& id : live) {
        if (m_readOnlyThreads.contains(id)) ready.append(id);
        else if (!m_isLoggedIn) ++needsOnline;
        else if (rawMessage(m_messageModel->latestMessageId(id)).isEmpty()) ++notLoaded;
        else ready.append(id);
    }
    if (needsOnline > 0) {
        requireOnlineForBulk();
        return;
    }
    if (notLoaded > 0) {
        emit notice(L("%1/%2 hội thoại chưa tải được tin nhắn mới nhất nên chưa xóa. Hãy mở hội thoại đó rồi thử lại.",
                      "%1/%2 chats haven't loaded their latest message, so they weren't deleted. Open them and try again.")
                        .arg(notLoaded).arg(live.size()));
    }
    if (!ready.isEmpty()) stageConversationDeletes(ready);
}

}
