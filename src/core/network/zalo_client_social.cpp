#include "epoch_time.h"
#include "message_copy_format.h"
#include "call/call_bridge.h"
#include "models/cloud_items_model.h"
#include "models/message_search_model.h"
#include "models/text_fold.h"
#include "network/bank_directory.h"
#include "network/business_tools.h"
#include "network/hidden_chats.h"
#include "network/label_manager.h"
#include "network/pin_board.h"
#include "network/sticker_store.h"
#include "network/update_controller.h"
#include "network/url_policy.h"
#include "network/zalo_api_client.h"
#include "offline/data_transfer.h"
#include "offline/media_archive.h"
#include "platform/app_lock.h"
#include "platform/avatar_image_provider.h"
#include "platform/desktop_notifications.h"
#include "platform/shortcut_map.h"
#include "platform/sound_engine.h"
#include "platform/ui_state.h"
#include "sync/mobile_history_sync.h"
#include "views/bank_views.h"
#include "views/chat_pin_views.h"
#include "views/chat_reaction_views.h"
#include "views/label_views.h"
#include "views/social_views.h"
#include <QClipboard>
#include <QCryptographicHash>
#include <QGuiApplication>
#include "file_name_policy.h"
#include "zalo_client_internal.h"
#include "background_job.h"
#include "platform/app_settings.h"
#include "bank_catalog.h"
#include "vietqr.h"
#include "../offline/search_query.h"

namespace Zalos::Core::Network {

using namespace Detail;

QString ZaloClient::threadOfMessage(const QString& msgId) const {
    return m_messageThread.value(msgId, m_currentConvId);
}

bool ZaloClient::isGroupThread(const QString& threadId) const {
    return m_groupIds.contains(threadId) || m_conversationModel->conversation(threadId).isGroup;
}

void ZaloClient::sendFile(const QString& fileUrlOrPath, const QString& caption) {
    sendFileWithAlbum(fileUrlOrPath, caption, QJsonObject());
}

void ZaloClient::sendPhotoAlbum(const QStringList& fileUrls) {
    QStringList photos;
    for (const QString& u : fileUrls) {
        const QString ext = QFileInfo(QUrl(u).isLocalFile() ? QUrl(u).toLocalFile() : u).suffix().toLower();
        if (ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "webp") photos << u;
    }
    if (photos.size() < 2) {
        for (const QString& u : fileUrls) sendFile(u);
        return;
    }
    const QString layoutId = QString::number(QDateTime::currentMSecsSinceEpoch());
    for (int i = 0; i < photos.size(); ++i) {
        sendFileWithAlbum(photos.at(i), QString(), QJsonObject{
            {"groupLayoutId", layoutId},
            {"isGroupLayout", 1},
            {"idInGroup", i},
            {"totalItemInGroup", int(photos.size())},
            {"extMsgProp", QStringLiteral("{\"groupMediaMsg\":{\"groupLayoutId\":\"%1\"}}").arg(layoutId)},
        });
    }
    for (const QString& u : fileUrls) {
        if (!photos.contains(u)) sendFile(u);
    }
}

void ZaloClient::sendFileWithAlbum(const QString& fileUrlOrPath, const QString& caption, const QJsonObject& album) {
    if (m_currentConvId.isEmpty()) return;
    sendFileToWithAlbum(m_currentConvId, currentConversationIsGroup(), fileUrlOrPath, caption, album);
}

void ZaloClient::sendFileToConversation(const QString& convId, const QString& fileUrlOrPath) {
    sendFileToWithAlbum(convId, isGroupThread(convId), fileUrlOrPath, QString(), QJsonObject());
}

void ZaloClient::sendFileToWithAlbum(const QString& convId, bool isGroup, const QString& fileUrlOrPath, const QString& caption, const QJsonObject& album) {
    if (convId.isEmpty() || !m_isLoggedIn) return;
    const QUrl url(fileUrlOrPath);
    const QString path = url.isLocalFile() ? url.toLocalFile() : fileUrlOrPath;
    const QFileInfo info(path);
    if (!info.isFile()) {
        emit notice(L("Không đọc được tệp đã chọn.", "Couldn't read the selected file."));
        return;
    }

    const QString ext = info.suffix().toLower();
    const bool isGif = ext == "gif";
    const bool isImage = FileNamePolicy::isImageExt(ext);
    const bool isVideo = FileNamePolicy::isVideoExt(ext);

    if (!caption.trimmed().isEmpty() && !isImage) sendMessage(caption);

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    Models::MessageItem local = newLocalOutgoingItem(now);
    local.messageType = Zalos::Core::Network::FileNamePolicy::localAttachmentType(ext);
    local.mediaUrl = (isImage || isVideo) ? QUrl::fromLocalFile(path).toString() : QString();
    if (isGif) local.extra.insert(QStringLiteral("animatedUrl"), local.mediaUrl);
    if (!album.isEmpty()) local.extra.insert(QStringLiteral("groupLayoutId"), album.value("groupLayoutId").toString());
    local.text = isImage ? caption.trimmed() : info.fileName();
    m_messageModel->mergeMessages(convId, {local});
    m_conversationModel->recordMessage(convId, isImage ? L("[Hình ảnh]", "[Photo]") : (isVideo ? L("[Video] ", "[Video] ") + info.fileName() : L("[Tệp] ", "[File] ") + info.fileName()),
                                       L("Bạn: ", "You: "), now, false);

    const QString localId = local.id;
    const QString cliMsgId = local.cliMsgId;
    const qint64 ttl = m_autoDeleteTtl.value(convId, 0);
    if (!album.isEmpty()) m_apiClient->session()->setPhotoSendExtras(cliMsgId, album);
    m_apiClient->session()->sendAttachment(convId, isGroup, path, isImage ? caption.trimmed() : QString(),
        [this, convId, localId](bool ok, const QJsonValue& data, const QString& error, int code) {
            if (!ok) {
                m_messageModel->setStatus(convId, localId, QStringLiteral("failed"));
                QString reason = friendlyError(error, code);
                if (code == -2) reason = L("tệp quá lớn", "the file is too large");
                else if (code == -3) reason = L("định dạng tệp bị Zalo chặn", "Zalo blocks this file type");
                emit notice(L("Không gửi được tệp: ", "Couldn't send the file: ") + reason);
                return;
            }
            const QString serverId = idOf(data.toObject().value("msgId"));
            const QString cdnUrl = data.toObject().value("cdnUrl").toString();
            if (!cdnUrl.isEmpty()) m_messageModel->setMedia(convId, localId, cdnUrl);
            m_messageModel->setStatus(convId, localId, QStringLiteral("sent"));
            if (!serverId.isEmpty()) m_messageModel->confirmMessage(convId, localId, serverId);
        }, cliMsgId, ttl);
}

QString ZaloClient::stickerSuggestionKeyword(const QString& draft) {
    const QString trimmed = draft.trimmed();
    if (trimmed.contains(QLatin1Char('\n'))) return {};
    const QStringList words = trimmed.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (words.isEmpty()) return {};
    const QString word = words.constLast();
    return word.size() >= 2 && word.size() <= 32 ? word : QString();
}

void ZaloClient::updateStickerSuggestions(const QString& draft) {
    m_stickerSuggestDraft = draft;
    if (!m_stickerSuggestTimer) {
        m_stickerSuggestTimer = new QTimer(this);
        m_stickerSuggestTimer->setSingleShot(true);
        m_stickerSuggestTimer->setInterval(350);
        connect(m_stickerSuggestTimer, &QTimer::timeout, this, &ZaloClient::runStickerSuggestions);
    }
    m_stickerSuggestTimer->start();
}

void ZaloClient::runStickerSuggestions() {
    constexpr int kSuggestionLimit = 12;
    const QString fallback = stickerSuggestionKeyword(m_stickerSuggestDraft);
    const QString keyword = m_stickerStore && m_isLoggedIn ? m_stickerStore->suggestKeyword(m_stickerSuggestDraft, fallback) : fallback;
    const quint64 seq = ++m_stickerSuggestSeq;
    if (!m_stickerSuggestions.isEmpty()) {
        m_stickerSuggestions.clear();
        emit stickerSuggestionsChanged();
    }
    if (keyword.isEmpty() || !m_isLoggedIn || !m_stickerStore) return;
    m_stickerStore->lookup(keyword, kSuggestionLimit, [this, seq](const QVariantList& list) {
        if (seq != m_stickerSuggestSeq || !m_isLoggedIn) return;
        m_stickerSuggestions = list;
        emit stickerSuggestionsChanged();
    });
}

QString ZaloClient::composerPhoneCandidate(const QString& draft) {
    const QString trimmed = draft.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 20) return {};
    int digits = 0;
    for (qsizetype i = 0; i < trimmed.size(); ++i) {
        const QChar ch = trimmed.at(i);
        if (ch.isDigit() && ch.unicode() < 128) {
            ++digits;
        } else if (ch == QLatin1Char('+')) {
            if (i != 0) return {};
        } else if (ch != QLatin1Char(' ') && ch != QLatin1Char('.') && ch != QLatin1Char('-')) {
            return {};
        }
    }
    if (digits < 9 || digits > 13) return {};
    const QString normalized = ZaloSession::normalizePhoneForSearch(trimmed);
    if (!normalized.startsWith(QLatin1String("84")) || normalized.size() < 11 || normalized.size() > 12) return {};
    return normalized;
}

void ZaloClient::setPhoneCard(const QVariantMap& card) {
    if (m_phoneCard == card) return;
    m_phoneCard = card;
    emit phoneCardSuggestionChanged();
}

void ZaloClient::updatePhoneCardSuggestion(const QString& draft) {
    const QString phone = composerPhoneCandidate(draft);
    m_phoneCardDraftPhone = phone;
    if (phone.isEmpty() || m_phoneCardDismissed.contains(phone)) {
        if (m_phoneCardTimer) m_phoneCardTimer->stop();
        setPhoneCard({});
        return;
    }
    if (m_phoneCard.value("phone").toString() == phone) return;
    setPhoneCard({});
    if (!m_phoneCardTimer) {
        m_phoneCardTimer = new QTimer(this);
        m_phoneCardTimer->setSingleShot(true);
        m_phoneCardTimer->setInterval(700);
        connect(m_phoneCardTimer, &QTimer::timeout, this, &ZaloClient::runPhoneCardLookup);
    }
    m_phoneCardTimer->start();
}

void ZaloClient::runPhoneCardLookup() {
    const QString phone = m_phoneCardDraftPhone;
    if (phone.isEmpty() || !m_isLoggedIn || !m_apiClient->session()) return;
    const auto cached = m_phoneCardCache.constFind(phone);
    if (cached != m_phoneCardCache.constEnd()) {
        setPhoneCard(cached.value());
        return;
    }
    if (m_phoneCardLimited) return;
    QPointer<ZaloClient> self(this);
    m_apiClient->session()->findUserByPhone(phone, [self, phone](bool ok, const QJsonValue& data, const QString&, int code) {
        if (!self) return;
        if (code == 312 || code == 313) {
            self->m_phoneCardLimited = true;
            return;
        }
        const QJsonObject obj = data.toObject();
        const QString uid = idOf(obj.value("uid"));
        if (!ok && uid.isEmpty() && code != 216) return;
        QVariantMap card;
        if (!uid.isEmpty()) {
            card = QVariantMap{{"uid", uid}, {"name", pickName(obj)}, {"avatar", obj.value("avatar").toString()}, {"phone", phone}};
            if (card.value("name").toString().isEmpty()) card.insert("name", self->displayNameOf(uid));
        }
        self->m_phoneCardCache.insert(phone, card);
        if (self->m_phoneCardDraftPhone == phone && !self->m_phoneCardDismissed.contains(phone)) self->setPhoneCard(card);
    });
}

bool ZaloClient::sendPhoneCardSuggestion() {
    const QString uid = m_phoneCard.value("uid").toString();
    if (uid.isEmpty() || m_currentConvId.isEmpty()) return false;
    sendContactCard(m_currentConvId, uid, m_phoneCard.value("name").toString(),
                    normalizeDisplayPhone(m_phoneCard.value("phone").toString()));
    setPhoneCard({});
    return true;
}

void ZaloClient::dismissPhoneCardSuggestion() {
    const QString phone = m_phoneCard.value("phone").toString();
    if (!phone.isEmpty()) m_phoneCardDismissed.insert(phone);
    setPhoneCard({});
}

void ZaloClient::sendStickerItem(qint64 stickerId, qint64 cateId, int type) {
    if (m_currentConvId.isEmpty() || !m_isLoggedIn) return;
    const QString convId = m_currentConvId;
    const bool isGroup = currentConversationIsGroup();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    Models::MessageItem local = newLocalOutgoingItem(now);
    const QString cliMsgId = local.cliMsgId;
    local.messageType = QStringLiteral("sticker");
    local.text = L("[Sticker]", "[Sticker]");
    local.mediaUrl = stickerThumb(QString::number(stickerId));
    m_messageModel->mergeMessages(convId, {local});
    m_conversationModel->recordMessage(convId, L("[Sticker]", "[Sticker]"), L("Bạn: ", "You: "), now, false);

    const QString localId = local.id;
    const qint64 ttl = m_autoDeleteTtl.value(convId, 0);
    m_apiClient->session()->sendSticker(convId, isGroup, stickerId, cateId, type,
        [this, convId, localId](bool ok, const QJsonValue& data, const QString& error, int code) {
            if (ok) {
                m_messageModel->setStatus(convId, localId, QStringLiteral("sent"));
                const QString serverId = idOf(data.toObject().value("msgId"));
                if (!serverId.isEmpty()) m_messageModel->confirmMessage(convId, localId, serverId);
            } else {
                m_messageModel->setStatus(convId, localId, QStringLiteral("failed"));
                failNotice("Không gửi được sticker: ", "Couldn't send the sticker: ", error, code);
            }
        }, cliMsgId, ttl);
}

QString ZaloClient::stickerThumb(const QString& stickerId) const {
    return m_stickerStore->info(stickerId).value("url").toString();
}

void ZaloClient::prefetchStickers(const QVariantList& stickers) {
    m_stickerStore->prefetch(stickers, [this]() { emit stickerRevisionChanged(); });
}

void ZaloClient::resolveSticker(const QString& convId, const QString& msgId, qint64 stickerId) {
    m_stickerStore->resolve(stickerId, [this, convId, msgId](const QVariantMap& info) {
        m_messageModel->setSticker(convId, msgId, info);
        persistMessage(convId, msgId);
    });
}

namespace {
QString localPath(const QString& fileUrlOrPath) {
    const QUrl url(fileUrlOrPath);
    return url.isLocalFile() ? url.toLocalFile() : fileUrlOrPath;
}
int reactionTypeOf(const QJsonValue& value) {
    if (value.isDouble()) return value.toInt(-1);
    if (value.isString()) {
        bool ok = false;
        const int type = value.toString().trimmed().toInt(&ok);
        return ok ? type : -1;
    }
    return -1;
}
}

void ZaloClient::changeMyAvatar(const QString& fileUrlOrPath) {
    if (!m_isLoggedIn) {
        emit notice(L("Cần kết nối tới Zalo để đổi ảnh đại diện.", "Connect to Zalo to change your avatar."));
        return;
    }
    emit notice(L("Đang tải ảnh đại diện lên…", "Uploading your avatar…"));
    m_apiClient->session()->uploadProfileAvatar(localPath(fileUrlOrPath), [this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (failNoticeIf(ok, "Không đổi được ảnh đại diện: ", "Couldn't change your avatar: ", error, code)) return;
        m_apiClient->session()->fetchAccountInfo([this](bool ok2, const QJsonValue& data, const QString&, int) {
            if (ok2) {
                const QString avatar = data.toObject().value("profile").toObject().value("avatar").toString();
                if (!avatar.isEmpty()) {
                    m_userAvatar = avatar;
                    m_myProfile.avatar = avatar;
                    if (m_activeProfile.userId == m_myUid) m_activeProfile.avatar = avatar;
                    m_calls->setLocalUser(m_myUid, m_userName, m_userAvatar);
                    emit userProfileChanged();
                    emit currentProfileChanged();
                }
            }
            emit notice(L("Đã đổi ảnh đại diện.", "Avatar changed."));
        });
    });
}

void ZaloClient::findUserByUsername(const QString& username) {
    const QString uname = m_social->normalizeUsernameQuery(username);
    if (!m_isLoggedIn) {
        emit userSearchFinished(false, {}, L("Bạn cần đăng nhập trước.", "Please sign in first."));
        return;
    }
    if (uname.isEmpty()) {
        emit userSearchFinished(false, {}, L("Nhập tên người dùng để tìm.", "Enter a username to search."));
        return;
    }
    m_apiClient->session()->findUserByUsername(uname, [this, uname](bool ok, const QJsonValue& data, const QString& error, int code) {
        const QJsonObject obj = data.toObject();
        const QString uid = idOf(obj.value("uid"));
        if (!ok || uid.isEmpty()) {
            emit userSearchFinished(false, {}, code == 216 || ok
                ? L("Không tìm thấy người dùng với tên này.", "No user found with this username.")
                : L("Không tìm được: ", "Search failed: ") + friendlyError(error, code));
            return;
        }
        QVariantMap profile;
        profile["uid"] = uid;
        profile["name"] = pickName(obj);
        profile["avatar"] = obj.value("avatar").toString();
        profile["isFriend"] = m_friendIds.contains(uid);
        profile["subtitle"] = QStringLiteral("@") + uname;
        m_users[uid] = {profile["name"].toString(), profile["avatar"].toString(), 0};
        noteAccountFlags(uid, obj);
        emit userSearchFinished(true, profile, QString());
    });
}

QVariantList ZaloClient::searchLocalPeople(const QString& query) const {
    QVariantList out;
    const QStringList terms = Models::foldTerms(query);
    if (terms.isEmpty()) return out;

    struct Candidate {
        QString uid;
        QString name;
        QString avatar;
        bool isFriend{false};
        QString subtitle;
    };
    QList<Candidate> found;
    QSet<QString> seen;

    auto tryAdd = [&](const QString& uid, const QString& name, const QString& avatar, bool isFriend, const QString& subtitle) {
        if (uid.isEmpty() || name.isEmpty() || uid == m_myUid || seen.contains(uid)) return;
        if (m_hiddenChats && m_hiddenChats->contains(uid)) return;
        if (!Models::containsAllTerms(Models::foldForSearch(name), terms)) return;
        seen.insert(uid);
        found.append({uid, name, avatar, isFriend, subtitle});
    };

    for (const QString& uid : std::as_const(m_friendIds)) {
        const Profile p = m_users.value(uid);
        tryAdd(uid, p.name, p.avatar, true, L("Bạn bè", "Friend"));
    }

    for (const Models::ConversationItem& c : m_conversationModel->conversations()) {
        if (c.isGroup || c.id.isEmpty()) continue;
        const bool isFr = m_friendIds.contains(c.id);
        tryAdd(c.id, c.name, c.avatarUrl, isFr, isFr ? L("Bạn bè", "Friend") : L("Đã trò chuyện", "Recent chat"));
    }

    for (auto it = m_users.cbegin(); it != m_users.cend(); ++it) {
        const bool isFr = m_friendIds.contains(it.key());
        tryAdd(it.key(), it.value().name, it.value().avatar, isFr, isFr ? L("Bạn bè", "Friend") : L("Người dùng đã biết", "Known user"));
    }

    std::stable_sort(found.begin(), found.end(), [](const Candidate& a, const Candidate& b) {
        if (a.isFriend != b.isFriend) return a.isFriend;
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });

    const int limit = qMin(found.size(), 12);
    for (int i = 0; i < limit; ++i) {
        const Candidate& c = found.at(i);
        out.append(QVariantMap{
            {"uid", c.uid},
            {"name", c.name},
            {"avatar", c.avatar},
            {"isFriend", c.isFriend},
            {"subtitle", c.subtitle},
        });
    }
    return out;
}

void ZaloClient::clearSidebarLookup() {
    ++m_sidebarLookupGen;
    const bool hadChange = m_sidebarLookupBusy || m_sidebarLookupHasResult || !m_sidebarLookupError.isEmpty();
    m_sidebarLookupBusy = false;
    m_sidebarLookupHasResult = false;
    m_sidebarLookupError.clear();
    if (m_sidebarLookupUser) m_sidebarLookupUser->clear();
    if (hadChange) emit sidebarLookupChanged();
}

void ZaloClient::lookupSidebarUser(const QString& query) {
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        clearSidebarLookup();
        return;
    }
    if (!m_isLoggedIn || !m_apiClient->session()) {
        ++m_sidebarLookupGen;
        m_sidebarLookupBusy = false;
        m_sidebarLookupHasResult = false;
        if (m_sidebarLookupUser) m_sidebarLookupUser->clear();
        m_sidebarLookupError = L("Bạn cần đăng nhập trước.", "Please sign in first.");
        emit sidebarLookupChanged();
        return;
    }

    const bool byPhone = m_social->looksLikePhone(trimmed);
    const QString uname = m_social->normalizeUsernameQuery(trimmed);
    if (!byPhone && uname.isEmpty()) {
        clearSidebarLookup();
        return;
    }

    const quint64 lookupGen = ++m_sidebarLookupGen;
    const quint64 logoutGen = m_logoutGen;
    m_sidebarLookupBusy = true;
    m_sidebarLookupHasResult = false;
    m_sidebarLookupError.clear();
    if (m_sidebarLookupUser) m_sidebarLookupUser->clear();
    emit sidebarLookupChanged();

    auto handleReply = [this, lookupGen, logoutGen, byPhone, trimmed, uname](bool ok, const QJsonValue& data, const QString& error, int code) {
        if (lookupGen != m_sidebarLookupGen || logoutGen != m_logoutGen) return;
        m_sidebarLookupBusy = false;
        const QJsonObject obj = data.toObject();
        const QString uid = idOf(obj.value("uid"));
        if (!ok || uid.isEmpty()) {
            m_sidebarLookupHasResult = false;
            if (m_sidebarLookupUser) m_sidebarLookupUser->clear();
            if (byPhone && (code == 312 || code == 313)) {
                m_sidebarLookupError = L("Bạn đã vượt quá giới hạn tìm kiếm theo số điện thoại trong giờ. Vui lòng thử lại sau.",
                                         "Hourly phone search limit reached. Please try again later.");
            } else if (code == 216 || ok) {
                m_sidebarLookupError = byPhone
                    ? L("Số điện thoại chưa đăng ký Zalo hoặc không cho phép tìm kiếm.",
                        "This number isn't on Zalo or doesn't allow search.")
                    : L("Không tìm thấy người dùng với tên này.", "No user found with this username.");
            } else {
                m_sidebarLookupError = L("Không tìm được: ", "Search failed: ") + friendlyError(error, code);
            }
            emit sidebarLookupChanged();
            return;
        }

        const QString name = pickName(obj);
        const QString avatar = obj.value("avatar").toString();
        const bool isFr = m_friendIds.contains(uid);
        m_users[uid] = {name, avatar, 0};
        noteAccountFlags(uid, obj);
        if (m_sidebarLookupUser) {
            m_sidebarLookupUser->apply(QVariantMap{
                {"uid", uid},
                {"name", name},
                {"avatar", avatar},
                {"isFriend", isFr},
                {"subtitle", byPhone ? trimmed : (QStringLiteral("@") + uname)},
            });
        }
        m_sidebarLookupHasResult = true;
        m_sidebarLookupError.clear();
        emit sidebarLookupChanged();
    };

    if (byPhone) {
        m_apiClient->session()->findUserByPhone(m_social->phoneDigits(trimmed), handleReply);
    } else {
        m_apiClient->session()->findUserByUsername(uname, handleReply);
    }
}

void ZaloClient::forwardMessageToMany(const QStringList& targetThreadIds, const QString& msgId) {
    QStringList targets;
    for (const QString& tid : targetThreadIds) {
        if (!tid.isEmpty()) targets.append(tid);
    }
    if (targets.isEmpty()) return;
    if (forwardTextToMany(targets, msgId)) return;
    forwardMessageSequentially(targets, msgId);
}

bool ZaloClient::forwardTextToMany(const QStringList& targets, const QString& msgId) {
    if (!m_isLoggedIn || !m_apiClient || !m_apiClient->session()) return false;
    const QVariantMap item = m_messageModel->getMessageById(msgId);
    if (item.isEmpty() || !(item.value("actions").toInt() & Models::MessageModel::ActionForward)) return false;
    if (item.value("messageType").toString() != QLatin1String("text")) return false;
    if (!item.value("href").toString().trimmed().isEmpty()) return false;
    const QString text = item.value("text").toString();
    if (text.trimmed().isEmpty()) return false;
    QStringList userIds;
    QStringList groupIds;
    for (const QString& tid : targets) {
        if (isGroupThread(tid)) groupIds.append(tid);
        else userIds.append(tid);
    }
    const int total = targets.size();
    QPointer<ZaloClient> guard(this);
    m_apiClient->session()->forwardTextMulti(userIds, groupIds, text,
        [guard, targets, msgId, total](bool ok, const QJsonValue&, const QString&, int errorCode) {
            if (!guard || !guard->m_isLoggedIn) return;
            if (ok) {
                emit guard->notice(guard->L("Đã chuyển tiếp %1/%2 hội thoại", "Forwarded to %1/%2 chats").arg(total).arg(total));
                return;
            }
            if (errorCode == -1) {
                emit guard->notice(guard->L("Chưa xác nhận được việc chuyển tiếp, hãy kiểm tra hội thoại nhận trước khi thử lại",
                                            "Forwarding could not be confirmed, check the receiving chats before retrying"));
                return;
            }
            guard->forwardMessageSequentially(targets, msgId);
        });
    return true;
}

void ZaloClient::forwardMessageSequentially(const QStringList& targets, const QString& msgId) {
    const int total = targets.size();
    auto remaining = std::make_shared<int>(total);
    auto succeeded = std::make_shared<int>(0);
    QPointer<ZaloClient> guard(this);
    for (const QString& tid : targets) {
        sendForward(tid, msgId, false, [guard, remaining, succeeded, total](bool ok) {
            if (ok) ++*succeeded;
            if (--*remaining > 0 || !guard) return;
            emit guard->notice(guard->L("Đã chuyển tiếp %1/%2 hội thoại", "Forwarded to %1/%2 chats").arg(*succeeded).arg(total));
        });
    }
}

void ZaloClient::refreshSentFriendRequests() {
    if (!m_isLoggedIn || !m_apiClient->session()) return;
    m_sentRequestsLoading = true;
    emit sentFriendRequestsChanged();
    QPointer<ZaloClient> self(this);
    m_apiClient->session()->fetchSentFriendRequests([self](bool ok, const QJsonValue& data, const QString&, int) {
        if (!self) return;
        self->m_sentRequestsLoading = false;
        if (!ok) {
            emit self->sentFriendRequestsChanged();
            return;
        }
        self->m_sentFriendRequests.clear();
        const QJsonObject obj = data.toObject();
        for (auto it = obj.begin(); it != obj.end(); ++it) {
            const QJsonObject r = it.value().toObject();
            const QString uid = idOf(r.value("userId"));
            if (uid.isEmpty()) continue;
            QVariantMap m;
            m["uid"] = uid;
            m["name"] = pickName(r);
            m["avatar"] = r.value("avatar").toString();
            m["message"] = r.value("fReqInfo").toObject().value("message").toString();
            self->m_sentFriendRequests.append(m);
        }
        emit self->sentFriendRequestsChanged();
    });
}

void ZaloClient::cancelSentFriendRequest(const QString& uid) {
    if (uid.isEmpty() || !m_apiClient->session()) return;
    m_apiClient->session()->undoFriendRequest(uid, [this, uid](bool ok, const QJsonValue&, const QString& error, int code) {
        if (failNoticeIf(ok, "Không thể thu hồi lời mời: ", "Couldn't cancel the request: ", error, code)) return;
        setProfileFriendRequestState(uid, 0);
        emit notice(L("Đã thu hồi lời mời kết bạn", "Friend request cancelled"));
        refreshSentFriendRequests();
    });
}

void ZaloClient::loadMyAvatarHistory() {
    if (!m_isLoggedIn || !m_apiClient->session()) return;
    m_apiClient->session()->fetchAvatarList([this](bool ok, const QJsonValue& data, const QString&, int) {
        m_myAvatarHistory.clear();
        if (ok) {
            const QJsonArray photos = data.toObject().value("photos").toArray();
            for (const QJsonValue& v : photos) {
                const QJsonObject p = v.toObject();
                QVariantMap m;
                m["photoId"] = p.value("photoId").toString();
                m["thumb"] = p.value("thumbnail").toString();
                m["url"] = p.value("url").toString();
                m_myAvatarHistory.append(m);
            }
        }
        emit myAvatarHistoryChanged();
    });
}

void ZaloClient::reuseMyAvatar(const QString& photoId) {
    if (photoId.isEmpty() || !m_apiClient->session()) return;
    m_apiClient->session()->reuseAvatar(photoId, [this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (failNoticeIf(ok, "Không thể đặt lại ảnh đại diện: ", "Couldn't set avatar: ", error, code)) return;
        m_apiClient->session()->fetchAccountInfo([this](bool ok2, const QJsonValue& data, const QString&, int) {
            if (ok2) {
                const QString avatar = data.toObject().value("profile").toObject().value("avatar").toString();
                if (!avatar.isEmpty()) {
                    m_userAvatar = avatar;
                    m_myProfile.avatar = avatar;
                    if (m_activeProfile.userId == m_myUid) m_activeProfile.avatar = avatar;
                    m_calls->setLocalUser(m_myUid, m_userName, m_userAvatar);
                    emit userProfileChanged();
                    emit currentProfileChanged();
                }
            }
            emit notice(L("Đã cập nhật ảnh đại diện", "Avatar updated"));
        });
        loadMyAvatarHistory();
    });
}

void ZaloClient::deleteMyAvatar(const QString& photoId) {
    if (photoId.isEmpty() || !m_apiClient->session()) return;
    m_apiClient->session()->deleteAvatarPhotos({photoId}, [this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (failNoticeIf(ok, "Không thể xóa ảnh: ", "Couldn't delete photo: ", error, code)) return;
        loadMyAvatarHistory();
    });
}

void ZaloClient::changeGroupAvatar(const QString& groupId, const QString& fileUrlOrPath) {
    if (!m_isLoggedIn || groupId.isEmpty()) {
        emit notice(L("Cần kết nối tới Zalo để đổi ảnh nhóm.", "Connect to Zalo to change the group photo."));
        return;
    }
    emit notice(L("Đang tải ảnh nhóm lên…", "Uploading the group photo…"));
    m_apiClient->session()->uploadGroupAvatar(groupId, localPath(fileUrlOrPath), [this, groupId](bool ok, const QJsonValue&, const QString& error, int code) {
        if (failNoticeIf(ok, "Không đổi được ảnh nhóm: ", "Couldn't change the group photo: ", error, code)) return;
        loadGroupInfo({groupId});
        emit notice(L("Đã đổi ảnh nhóm.", "Group photo changed."));
    });
}

void ZaloClient::loadSystemSoundsAsync() {
    if (m_systemSoundsLoaded || m_systemSoundsLoading) return;
    m_systemSoundsLoading = true;
    QPointer<ZaloClient> self(this);
    QThreadPool::globalInstance()->start([self]() {
        const QVariantList sounds = Platform::SoundEngine::systemSounds();
        QObject* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(app, [self, sounds]() {
            if (!self) return;
            self->m_cachedSystemSounds = sounds;
            self->m_systemSoundsLoaded = true;
            self->m_systemSoundsLoading = false;
            emit self->systemSoundsChanged();
        }, Qt::QueuedConnection);
    });
}

bool ZaloClient::isMediaTooLarge(const QString& url) const {
    return !url.isEmpty() && Platform::AvatarImageProvider::isTooLarge(url);
}

void ZaloClient::noteMediaFailure(const QString& url) {
    if (isMediaTooLarge(url)) emit mediaTooLargeChanged(url);
}

bool ZaloClient::isImageFailureTransient(const QString& url) const {
    return !url.isEmpty() && Platform::AvatarImageProvider::isTransientFailure(url);
}

QVariantList ZaloClient::reactionList() const {
    QVariantList out;
    for (const auto& r : kReactions)
        out.append(QVariantMap{{"key", QString::fromLatin1(r.key)}, {"emoji", QString::fromUtf8(r.emoji)}});
    return out;
}

void ZaloClient::reactToMessage(const QString& msgId, const QString& reactionKey) {
    if (!isServerMessageId(msgId)) return;
    const QJsonObject raw = rawMessage(msgId);
    if (raw.isEmpty() || !m_isLoggedIn) return;
    if (!(m_messageModel->getMessageById(msgId).value("actions").toInt() & Models::MessageModel::ActionReact)) return;
    const ReactionDef* def = nullptr;
    for (const auto& r : kReactions) {
        if (reactionKey == QLatin1String(r.key)) def = &r;
    }
    if (!def) return;
    const QString convId = threadOfMessage(msgId);
    const QString icon = QString::fromLatin1(def->icon);
    m_apiClient->session()->addReaction(convId, isGroupThread(convId), raw, icon, def->rType,
        [this, convId, msgId, icon](bool ok, const QJsonValue&, const QString&, int) {
            if (!ok) {
                emit notice(L("Không thả được cảm xúc.", "Couldn't add the reaction."));
                return;
            }
            addReactionEvent(msgId, m_myUid, icon, QStringLiteral("pending:%1").arg(QDateTime::currentMSecsSinceEpoch()),
                             QDateTime::currentMSecsSinceEpoch());
            refreshReactionSummary(convId, msgId);
        });
}

QVariantMap ZaloClient::reactionDetails(const QString& msgId) const {
    const QVector<Offline::ZaloOfflineStore::ReactionEvent> events =
        m_reactions.contains(msgId) ? m_reactions.value(msgId)
                                    : (m_offlineStore ? m_offlineStore->reactionEventsOf(msgId)
                                                      : QVector<Offline::ZaloOfflineStore::ReactionEvent>());
    QMap<QString, int> counts;
    QStringList order;
    struct Person { QMap<QString, int> perEmoji; QStringList emojiOrder; int total{0}; };
    QHash<QString, Person> byUser;
    QStringList userOrder;
    for (const auto& e : events) {
        const QString emoji = reactionEmoji(e.icon);
        if (!counts.contains(emoji)) order.append(emoji);
        counts[emoji]++;
        if (!byUser.contains(e.uid)) userOrder.append(e.uid);
        Person& p = byUser[e.uid];
        if (!p.perEmoji.contains(emoji)) p.emojiOrder.append(emoji);
        p.perEmoji[emoji]++;
        p.total++;
    }
    QVariantList people;
    for (const QString& uid : userOrder) {
        const Person& p = byUser.value(uid);
        const bool me = !m_myUid.isEmpty() && uid == m_myUid;
        QString name = me ? m_userName : displayNameOf(uid);
        if (name.isEmpty()) name = L("Người dùng Zalo", "Zalo user");
        QStringList emojis = p.emojiOrder;
        std::stable_sort(emojis.begin(), emojis.end(), [&p](const QString& a, const QString& b) {
            return p.perEmoji.value(a) > p.perEmoji.value(b);
        });
        QVariantMap perEmoji;
        for (auto it = p.perEmoji.cbegin(); it != p.perEmoji.cend(); ++it) perEmoji.insert(it.key(), it.value());
        people.append(QVariantMap{{"uid", uid}, {"name", name}, {"avatar", me ? m_userAvatar : m_users.value(uid).avatar},
                                  {"emoji", emojis.value(0)}, {"emojis", emojis.join(QString())}, {"count", p.total},
                                  {"perEmoji", perEmoji}, {"isMe", me}});
    }
    std::sort(people.begin(), people.end(), [](const QVariant& a, const QVariant& b) {
        const QVariantMap x = a.toMap(), y = b.toMap();
        if (x.value("isMe").toBool() != y.value("isMe").toBool()) return x.value("isMe").toBool();
        if (x.value("count").toInt() != y.value("count").toInt()) return x.value("count").toInt() > y.value("count").toInt();
        return QString::localeAwareCompare(x.value("name").toString(), y.value("name").toString()) < 0;
    });
    QVariantList groups;
    for (const QString& emoji : order) groups.append(QVariantMap{{"emoji", emoji}, {"count", counts.value(emoji)}});
    std::stable_sort(groups.begin(), groups.end(), [](const QVariant& a, const QVariant& b) {
        return a.toMap().value("count").toInt() > b.toMap().value("count").toInt();
    });
    return {{"total", int(events.size())}, {"known", !events.isEmpty()}, {"groups", groups}, {"people", people}};
}

void ZaloClient::removeMyReaction(const QString& msgId) {
    const QJsonObject raw = rawMessage(msgId);
    if (raw.isEmpty() || !m_isLoggedIn) return;
    bool mine = false;
    for (const auto& e : eventsOf(msgId)) mine = mine || e.uid == m_myUid;
    if (!mine) return;
    const QString convId = threadOfMessage(msgId);
    m_apiClient->session()->addReaction(convId, isGroupThread(convId), raw, QString(), -1,
        [this, convId, msgId](bool ok, const QJsonValue&, const QString&, int) {
            if (!ok) {
                emit notice(L("Không gỡ được cảm xúc.", "Couldn't remove the reaction."));
                return;
            }
            clearReactionsOf(msgId, m_myUid);
            refreshReactionSummary(convId, msgId);
        });
}

void ZaloClient::handleReactions(const QJsonArray& reactions, bool isGroup, bool live) {
    if (reactions.isEmpty()) return;
    if (m_offlineStore) m_offlineStore->beginBatch();
    QHash<QString, QString> dirty;
    bool unreadChanged = false;
    QHash<QString, QPair<QString, QString>> toNotify;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    struct ThreadKeys {
        QHash<QString, QString> idByCliMsgId;
        QHash<QString, bool> isMineByKey;
    };
    QHash<QString, ThreadKeys> threadKeys;
    const auto keysOf = [this, &threadKeys](const QString& convId) -> const ThreadKeys& {
        const auto found = threadKeys.constFind(convId);
        if (found != threadKeys.constEnd()) return found.value();
        ThreadKeys keys;
        for (const auto& item : m_messageModel->threadOf(convId)) {
            if (!item.cliMsgId.isEmpty() && !keys.idByCliMsgId.contains(item.cliMsgId)) keys.idByCliMsgId.insert(item.cliMsgId, item.id);
            if (!keys.isMineByKey.contains(item.id)) keys.isMineByKey.insert(item.id, item.isMine);
            if (!item.cliMsgId.isEmpty() && !keys.isMineByKey.contains(item.cliMsgId)) keys.isMineByKey.insert(item.cliMsgId, item.isMine);
        }
        return threadKeys.insert(convId, keys).value();
    };
    for (const QJsonValue& v : reactions) {
        const QJsonObject r = v.toObject();
        QString uidFrom = idOf(r.value("uidFrom"));
        const bool self = uidFrom == "0" || uidFrom == m_myUid;
        if (self) uidFrom = m_myUid;
        const QString thread = (isGroup || self) ? idOf(r.value("idTo")) : uidFrom;
        const QJsonObject content = r.value("content").toObject();
        QString icon = content.value("rIcon").toString();
        const int rType = reactionTypeOf(content.value("rType"));
        if (icon.isEmpty() && rType >= 0) {
            for (const auto& def : kReactions) {
                if (def.rType == rType) { icon = QString::fromLatin1(def.icon); break; }
            }
        }
        QString eventId = idOf(r.value("msgId"));
        if (eventId.isEmpty()) eventId = idOf(r.value("actionId"));
        if (eventId.isEmpty()) eventId = idOf(r.value("cliMsgId"));
        qint64 ts = r.value("ts").toVariant().toLongLong();
        ts = epochMs(ts);
        const bool removal = icon.isEmpty() || rType < 0;
        for (const QJsonValue& target : content.value("rMsg").toArray()) {
            const QJsonObject tObj = target.toObject();
            QString msgId = idOf(tObj.value("gMsgID"));
            const QString cliMsgId = idOf(tObj.value("cMsgID"));
            const bool usedCliId = msgId.isEmpty() || msgId == QLatin1String("0");
            if (usedCliId) msgId = cliMsgId;
            if (msgId.isEmpty() || msgId == QLatin1String("0")) continue;
            const QString convId = m_messageThread.value(msgId, thread == "0" ? m_myUid : thread);
            if (usedCliId) {
                QString resolved = keysOf(convId).idByCliMsgId.value(cliMsgId);
                if (resolved.isEmpty() && m_offlineStore) {
                    resolved = m_offlineStore->resolveMessageIdByCliId(convId, cliMsgId);
                }
                if (!resolved.isEmpty()) msgId = resolved;
            }
            if (removal) {
                clearReactionsOf(msgId, uidFrom, ts);
                if (!self && m_offlineStore && m_offlineStore->removeUnreadReactions(msgId, uidFrom)) unreadChanged = true;
            } else {
                const QString id = eventId.isEmpty()
                    ? QStringLiteral("anon:%1:%2:%3").arg(uidFrom, icon).arg(ts) : eventId;
                if (self) dropPendingReaction(msgId, icon);
                const bool fresh = addReactionEvent(msgId, uidFrom, icon, id, ts);
                int ownership = 0;
                if (!self) {
                    const ThreadKeys& keys = keysOf(convId);
                    const auto owner = keys.isMineByKey.constFind(msgId);
                    if (owner != keys.isMineByKey.constEnd()) ownership = owner.value() ? 1 : 0;
                    else ownership = m_offlineStore ? m_offlineStore->isMineMessage(msgId) : -1;
                }
                const bool canNotifyOwn = (ownership == 1) || (!isGroup && ownership == -1);
                if (fresh && !self && m_offlineStore && !m_hiddenChats->contains(convId) && canNotifyOwn
                    && m_offlineStore->addUnreadReaction(convId, msgId, id, uidFrom, icon, ts)) {
                    unreadChanged = true;
                    if (live && (ts <= 0 || now - ts < kReactionNotifyWindowMs)) toNotify.insert(msgId, {convId, uidFrom + QLatin1Char('|') + icon});
                }
            }
            dirty.insert(msgId, convId);
        }
    }
    for (auto it = dirty.cbegin(); it != dirty.cend(); ++it) {
        refreshReactionSummary(it.value(), it.key());
    }
    if (m_offlineStore) m_offlineStore->endBatch();
    pruneReactionCache();
    for (auto it = toNotify.cbegin(); it != toNotify.cend(); ++it) {
        const QString who = it.value().second.section(QLatin1Char('|'), 0, 0);
        const QString icon = it.value().second.section(QLatin1Char('|'), 1);
        showReactionNotification(it.value().first, it.key(), who, icon);
    }
    if (unreadChanged) refreshUnreadReactions();
}

QString ZaloClient::messageSnippet(const QString& convId, const QString& msgId) const {
    for (const auto& item : m_messageModel->threadOf(convId)) {
        if (item.id == msgId) return Models::leftWhole(item.text.simplified(), 80);
    }
    return m_offlineStore ? Models::leftWhole(m_offlineStore->messageText(msgId).simplified(), 80) : QString();
}

void ZaloClient::showReactionNotification(const QString& convId, const QString& msgId, const QString& uid,
                                          const QString& icon) {
    if (!m_notifyReactions || convId.isEmpty() || isThreadMuted(convId) || m_hiddenChats->contains(convId)) return;
    const auto* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance());
    const bool focused = app && app->focusWindow();
    const bool activeHere = focused && convId == m_currentConvId;
    if (activeHere) return;
    const bool callRinging = m_calls
        && (m_calls->phase() == QLatin1String("incoming") || m_calls->phase() == QLatin1String("outgoing"));
    if (m_notifySound && !callRinging) m_sound->play("notification", m_selectedNotiSound);
    const bool hide = m_antiPeeking || m_appLock->locked();
    const bool group = isGroupThread(convId);
    const QString who = displayNameOf(uid);
    Platform::DesktopNotifications::Request request;
    if (hide) {
        request.title = QStringLiteral("Zalos");
        request.body = L("Bạn có tương tác mới", "You have a new interaction");
    } else {
        request.title = group ? m_groups.value(convId).name : who;
        if (request.title.isEmpty()) request.title = QStringLiteral("Zalos");
        const QString snippet = messageSnippet(convId, msgId);
        const QString emoji = reactionEmoji(icon);
        request.body = (who.isEmpty() ? L("Có người", "Someone") : who)
                       + L(" đã bày tỏ cảm xúc ", " reacted ") + emoji
                       + (snippet.isEmpty() ? L(" với tin nhắn bạn gửi", " to your message")
                                            : L(" với tin nhắn: «", " to: «") + snippet + QStringLiteral("»"));
    }
    request.category = QStringLiteral("im.received");
    request.actions = {{QStringLiteral("default"), L("Mở", "Open")}};
    m_notifications->show(QStringLiteral("reaction:") + convId + QLatin1Char(':') + msgId, request);
}

void ZaloClient::refreshUnreadReactions() {
    emit notificationSourcesChanged();
    QStringList ids;
    QString icon;
    if (m_offlineStore && !m_currentConvId.isEmpty()) {
        for (const auto& r : m_offlineStore->unreadReactionsOf(m_currentConvId)) {
            if (!ids.contains(r.msgId)) ids.append(r.msgId);
            if (ids.size() == 1 && r.msgId == ids.first()) icon = r.icon;
        }
    }
    const QString emoji = icon.isEmpty() ? QString() : reactionEmoji(icon);
    if (ids == m_currentUnreadReactionIds && emoji == m_currentUnreadReactionIcon) return;
    m_currentUnreadReactionIds = ids;
    m_currentUnreadReactionIcon = emoji;
    m_messageModel->refreshUnreadReactions();
    emit unreadReactionsChanged();
}

QString ZaloClient::nextUnreadReactionMsgId() const {
    return m_currentUnreadReactionIds.isEmpty() ? QString() : m_currentUnreadReactionIds.first();
}

void ZaloClient::markReactionsSeen(const QString& msgId) {
    if (msgId.isEmpty() || !m_offlineStore || m_currentConvId.isEmpty()) return;
    QStringList eventIds;
    for (const auto& r : m_offlineStore->unreadReactionsOf(m_currentConvId)) {
        if (r.msgId == msgId) eventIds.append(r.eventId);
    }
    if (!m_offlineStore->removeUnreadReactions(msgId)) return;
    m_notifications->close(QStringLiteral("reaction:") + m_currentConvId + QLatin1Char(':') + msgId);
    refreshUnreadReactions();
    if (!m_isLoggedIn || !m_apiClient || !m_apiClient->session()) return;
    QStringList serverIds;
    for (const QString& e : std::as_const(eventIds)) {
        if (!e.startsWith(QLatin1String("anon:")) && !e.startsWith(QLatin1String("legacy:"))) serverIds.append(e);
    }
    if (!serverIds.isEmpty()) {
        m_apiClient->session()->sendReactSeen(m_currentConvId, isGroupThread(m_currentConvId), serverIds,
                                              [](bool, const QJsonValue&, const QString&, int) {});
    }
}

void ZaloClient::markReactionsSeenLater(const QString& msgId) {
    QMetaObject::invokeMethod(this, [this, msgId] { markReactionsSeen(msgId); }, Qt::QueuedConnection);
}

void ZaloClient::setNotifyReactions(bool on) {
    if (on == m_notifyReactions) return;
    m_notifyReactions = on;
    saveSession();
    emit settingsChanged();
}

void ZaloClient::setNotifyFriendRequests(bool on) {
    if (on == m_notifyFriendRequests) return;
    m_notifyFriendRequests = on;
    saveSession();
    emit settingsChanged();
}

QVector<Offline::ZaloOfflineStore::ReactionEvent>& ZaloClient::eventsOf(const QString& msgId) {
    auto it = m_reactions.find(msgId);
    if (it == m_reactions.end()) {
        it = m_reactions.insert(msgId, m_offlineStore ? m_offlineStore->reactionEventsOf(msgId)
                                                      : QVector<Offline::ZaloOfflineStore::ReactionEvent>());
    }
    return it.value();
}

bool ZaloClient::addReactionEvent(const QString& msgId, const QString& uid, const QString& icon, const QString& eventId,
                                  qint64 ts) {
    if (ts > 0 && ts < m_reactionClearedTs.value(msgId + QLatin1Char('|') + uid, 0)) return false;
    auto& events = eventsOf(msgId);
    for (const auto& e : std::as_const(events)) {
        if (e.eventId == eventId) return false;
    }
    events.append({uid, icon, eventId, ts});
    if (m_offlineStore) m_offlineStore->addReactionEvent(msgId, uid, icon, eventId, ts);
    return true;
}

void ZaloClient::dropPendingReaction(const QString& msgId, const QString& icon) {
    auto& events = eventsOf(msgId);
    for (int i = 0; i < events.size(); ++i) {
        const auto& e = events.at(i);
        if (e.uid == m_myUid && e.icon == icon && e.eventId.startsWith(QLatin1String("pending:"))) {
            if (m_offlineStore) m_offlineStore->removeReactionEvent(msgId, e.eventId);
            events.removeAt(i);
            return;
        }
    }
}

void ZaloClient::clearReactionsOf(const QString& msgId, const QString& uid, qint64 clearTs) {
    const qint64 clearedAt = clearTs > 0 ? clearTs : QDateTime::currentMSecsSinceEpoch();
    qint64& mark = m_reactionClearedTs[msgId + QLatin1Char('|') + uid];
    mark = qMax(mark, clearedAt);
    auto& events = eventsOf(msgId);
    events.erase(std::remove_if(events.begin(), events.end(), [&uid, clearTs](const auto& e) {
        return e.uid == uid && (clearTs <= 0 || e.ts <= clearTs);
    }), events.end());
    if (m_offlineStore) m_offlineStore->clearReactions(msgId, uid, clearTs);
}

void ZaloClient::refreshReactionSummary(const QString& convId, const QString& msgId) {
    QMap<QString, int> counts;
    QStringList order;
    for (const auto& e : eventsOf(msgId)) {
        const QString emoji = reactionEmoji(e.icon);
        if (!counts.contains(emoji)) order.append(emoji);
        counts[emoji]++;
    }
    std::stable_sort(order.begin(), order.end(), [&counts](const QString& a, const QString& b) {
        return counts.value(a) > counts.value(b);
    });
    int total = 0;
    for (int n : std::as_const(counts)) total += n;
    const QString summary = order.isEmpty() ? QString()
        : order.mid(0, 3).join("") + (total > 1 ? " " + QString::number(total) : QString());
    const Models::MessageItem current = m_messageModel->message(convId, msgId);
    if (!current.id.isEmpty() && current.reaction == summary) return;
    m_messageModel->setReaction(convId, msgId, summary);
    if (m_offlineStore) m_offlineStore->setMessageReaction(msgId, summary);
}

bool ZaloClient::isServerMessageId(const QString& msgId) {
    return Models::MessageModel::isServerId(msgId);
}

bool ZaloClient::canRecall(const QString& msgId) const {
    if (!isServerMessageId(msgId)) return false;
    const QJsonObject raw = rawMessage(msgId);
    if (raw.isEmpty()) return false;
    const QString from = idOf(raw.value("uidFrom"));
    return from == "0" || from == m_myUid;
}

void ZaloClient::recallMessage(const QString& msgId) {
    if (!isServerMessageId(msgId)) return;
    const QJsonObject raw = rawMessage(msgId);
    if (raw.isEmpty() || !m_isLoggedIn) return;
    if (msgId == m_pendingRecallId) return;
    commitPendingRecall();
    m_pendingRecallId = msgId;
    m_pendingRecallConvId = threadOfMessage(msgId);
    m_pendingRecallTimer->start();
    emit pendingRecallChanged();
}

void ZaloClient::undoRecallMessage() {
    if (m_pendingRecallId.isEmpty()) return;
    m_pendingRecallTimer->stop();
    m_pendingRecallId.clear();
    m_pendingRecallConvId.clear();
    emit pendingRecallChanged();
}

void ZaloClient::commitPendingRecall() {
    if (m_pendingRecallId.isEmpty()) return;
    m_pendingRecallTimer->stop();
    const QString convId = m_pendingRecallConvId;
    const QString msgId = m_pendingRecallId;
    m_pendingRecallId.clear();
    m_pendingRecallConvId.clear();
    emit pendingRecallChanged();
    sendRecall(convId, msgId);
}

void ZaloClient::sendRecall(const QString& convId, const QString& msgId) {
    const QJsonObject raw = rawMessage(msgId);
    if (raw.isEmpty() || !m_isLoggedIn) return;
    m_apiClient->session()->undoMessage(convId, isGroupThread(convId), raw,
        [this, convId, msgId](bool ok, const QJsonValue&, const QString& error, int code) {
            if (failNoticeIf(ok, "Không thu hồi được tin nhắn: ", "Couldn't recall the message: ", error, code)) return;
            const QString placeholder = L("Tin nhắn đã được thu hồi", "Message recalled");
            m_messageModel->markRecalled(convId, msgId, placeholder);
            forgetRecalledContent(msgId);
            persistMessage(convId, msgId);
            if (m_offlineStore && cacheUsable()) m_offlineStore->recordRecall(convId, msgId, QStringLiteral("undo"), m_myUid, placeholder, 0);
            if (m_mediaArchive) m_mediaArchive->removeForMessage(convId, msgId);
        });
}

bool ZaloClient::canModerateCurrent() const {
    if (!currentConversationIsGroup()) return false;
    const QString role = myGroupRole(m_currentConvId);
    return role == QLatin1String("owner") || role == QLatin1String("admin");
}

void ZaloClient::deleteMessageForEveryone(const QString& msgId) {
    const QJsonObject raw = rawMessage(msgId);
    const QString convId = threadOfMessage(msgId);
    if (raw.isEmpty() || !m_isLoggedIn || !isGroupThread(convId)) {
        emit notice(L("Chưa xóa được tin nhắn này cho mọi người.", "This message couldn't be deleted for everyone."));
        return;
    }
    const QString opKey = QStringLiteral("delete:%1").arg(msgId);
    if (!m_messageOps.claim(opKey)) return;
    m_apiClient->session()->deleteMessage(convId, true, raw, false,
        [this, convId, msgId, opKey](bool ok, const QJsonValue&, const QString& error, int code) {
            m_messageOps.release(opKey);
            if (failNoticeIf(ok, "Không xóa được tin nhắn: ", "Couldn't delete the message: ", error, code)) return;
            m_messageModel->removeMessage(convId, msgId);
            if (m_cloudItems) m_cloudItems->dropItems({msgId});
            m_rawMessages.remove(msgId);
            m_messageThread.remove(msgId);
            if (m_offlineStore) m_offlineStore->deleteMessage(msgId);
            if (m_mediaArchive) m_mediaArchive->removeForMessage(convId, msgId);
            revalidateReplyTarget();
            emit notice(L("Đã xóa tin nhắn cho mọi người.", "Message deleted for everyone."));
        });
}

void ZaloClient::deleteMessagesForMe(const QStringList& msgIds) {
    for (const QString& id : msgIds) deleteMessageForMe(id);
}

void ZaloClient::deleteCloudItems(const QStringList& msgIds) {
    const QString cloudId = myCloudId();
    if (cloudId.isEmpty()) return;
    for (const QString& id : msgIds) {
        if (id.isEmpty()) continue;
        if (!m_messageThread.contains(id)) m_messageThread.insert(id, cloudId);
        deleteMessageForMe(id);
    }
}

QString ZaloClient::copyMessages(const QStringList& msgIds) {
    const QString convId = m_currentConvId;
    QStringList lines;
    for (const auto& m : m_messageModel->threadOf(convId)) {
        if (!msgIds.contains(m.id) || !(Models::MessageModel::actionsFor(m) & Models::MessageModel::ActionCopy)) continue;
        const QString text = m.text.trimmed();
        if (text.isEmpty()) continue;
        lines << messageCopyLine(m.ts, m.senderName, text);
    }
    const QString joined = lines.join(QLatin1Char('\n'));
    if (!joined.isEmpty()) copyText(joined);
    return joined;
}

void ZaloClient::openForwardModalMulti(const QStringList& msgIds) {
    QStringList ordered;
    int skipped = 0;
    for (const auto& m : m_messageModel->threadOf(m_currentConvId)) {
        if (!msgIds.contains(m.id)) continue;
        if (Models::MessageModel::actionsFor(m) & Models::MessageModel::ActionForward) ordered << m.id;
        else ++skipped;
    }
    if (ordered.isEmpty()) {
        if (skipped > 0) emit notice(L("Không thể chuyển tiếp các tin nhắn đã chọn", "The selected messages can't be forwarded"));
        return;
    }
    if (skipped > 0)
        emit notice(L("Bỏ qua %1 tin nhắn không thể chuyển tiếp", "Skipped %1 messages that can't be forwarded").arg(skipped));
    m_ui->openForward({QStringLiteral("messages"), ordered.first(), ordered, L("%1 tin nhắn", "%1 messages").arg(ordered.size()), {}});
}

void ZaloClient::forwardMessagesTo(const QString& targetThreadId) {
    forwardMessageIdsTo(targetThreadId, m_ui->forwardSourceMsgIds());
}

void ZaloClient::sendForwardToMany(const QStringList& targets) {
    if (targets.isEmpty()) return;
    const QString mode = m_ui->forwardMode();
    const QString msgId = m_ui->forwardSourceMsgId();
    const QStringList msgIds = m_ui->forwardSourceMsgIds();
    const QString cardUid = m_ui->forwardCardUid();
    const QString filePath = m_ui->forwardFilePath();
    m_ui->closeForwardModal();
    auto queue = std::make_shared<QStringList>(targets);
    auto step = std::make_shared<std::function<void()>>();
    const std::weak_ptr<std::function<void()>> weakStep = step;
    QPointer<ZaloClient> guard(this);
    *step = [guard, queue, weakStep, mode, msgId, msgIds, cardUid, filePath]() {
        if (!guard || queue->isEmpty()) return;
        const QString target = queue->takeFirst();
        if (mode == QLatin1String("card")) guard->sendContactCard(target, cardUid, QString());
        else if (mode == QLatin1String("qrImage")) guard->sendFileToConversation(target, filePath);
        else if (mode == QLatin1String("messages")) guard->forwardMessageIdsTo(target, msgIds);
        else if (mode == QLatin1String("share")) guard->shareMessage(target, msgId);
        else guard->forwardMessage(target, msgId);
        if (queue->isEmpty()) return;
        if (const auto next = weakStep.lock()) QTimer::singleShot(400, guard, [next]() { (*next)(); });
    };
    (*step)();
}

void ZaloClient::forwardMessageIdsTo(const QString& targetThreadId, const QStringList& ids) {
    QPointer<ZaloClient> guard(this);
    if (targetThreadId.isEmpty() || ids.isEmpty()) {
        emit forwardResult(targetThreadId, false);
        return;
    }
    auto index = std::make_shared<int>(0);
    auto succeeded = std::make_shared<int>(0);
    auto step = std::make_shared<std::function<void()>>();
    *step = [guard, ids, targetThreadId, index, succeeded, step]() {
        if (!guard) return;
        if (*index >= ids.size()) {
            emit guard->forwardResult(targetThreadId, *succeeded > 0);
            return;
        }
        const QString id = ids.at((*index)++);
        guard->sendForward(targetThreadId, id, false, [guard, step, succeeded](bool ok) {
            if (ok) ++*succeeded;
            if (guard) QTimer::singleShot(150, guard, [step]() { (*step)(); });
        });
    };
    (*step)();
}

void ZaloClient::loadGifs(const QString& keyword) {
    if (!m_isLoggedIn) return;
    m_gifKeyword = keyword;
    const quint64 seq = ++m_gifSeq;
    m_gifLoading = true;
    emit gifResultsChanged();
    m_apiClient->session()->fetchGifs(keyword, 0, [this, seq](bool ok, const QJsonValue& data, const QString&, int) {
        if (seq != m_gifSeq) return;
        m_gifLoading = false;
        QVariantList items;
        if (ok) {
            const QJsonObject obj = data.toObject();
            const QJsonArray list = obj.value("data_list").toArray();
            for (const QJsonValue& v : list) {
                const QJsonObject g = v.toObject();
                auto media = [&g](const char* key) { return g.value(QLatin1String(key)).toObject(); };
                const QJsonObject preview = !media("normal").isEmpty() ? media("normal") : media("original");
                const QJsonObject full = !media("hd").isEmpty() ? media("hd") : (!media("original").isEmpty() ? media("original") : preview);
                const QString previewUrl = preview.value("url").toString();
                const QString fullUrl = full.value("url").toString();
                if (!UrlPolicy::isWebUrl(QUrl(previewUrl)) || !UrlPolicy::isWebUrl(QUrl(fullUrl))) continue;
                items.append(QVariantMap{{"id", g.value("id").toVariant().toString()},
                                         {"preview", previewUrl},
                                         {"url", fullUrl},
                                         {"width", preview.value("width").toInt()},
                                         {"height", preview.value("height").toInt()}});
            }
        }
        m_gifResults = items;
        emit gifResultsChanged();
    });
}

QVariantList ZaloClient::gifCategoriesFromJson(const QJsonObject& data) {
    QVariantList out;
    QSet<QString> seen;
    for (const QJsonValue& v : data.value("data_list").toArray()) {
        const QJsonObject c = v.toObject();
        const QString en = c.value("enName").toString().trimmed();
        QString vi = c.value("name").toString().trimmed();
        if (vi.isEmpty()) vi = en;
        QString query;
        for (const QJsonValue& k : c.value("keywords").toArray()) {
            query = k.toString().trimmed();
            if (!query.isEmpty()) break;
        }
        if (query.isEmpty()) query = vi;
        if (vi.isEmpty() || seen.contains(vi.toLower())) continue;
        seen.insert(vi.toLower());
        out.append(QVariantMap{{"id", c.value("id").toVariant().toString()},
                               {"name", vi},
                               {"enName", en.isEmpty() ? vi : en},
                               {"query", query}});
    }
    return out;
}

void ZaloClient::loadGifCategories() {
    if (!m_isLoggedIn || m_gifCategoriesRequested || !m_apiClient->session()) return;
    m_gifCategoriesRequested = true;
    QPointer<ZaloClient> self(this);
    m_apiClient->session()->fetchGiphyCategories([self](bool ok, const QJsonValue& data, const QString&, int) {
        if (!self) return;
        if (!ok) {
            self->m_gifCategoriesRequested = false;
            return;
        }
        self->m_gifCategories = gifCategoriesFromJson(data.toObject());
        emit self->gifCategoriesChanged();
    });
}

void ZaloClient::sendGifFromUrl(const QString& url) {
    if (!UrlPolicy::isWebUrl(QUrl(url)) || m_currentConvId.isEmpty()) return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/gifs");
    QDir().mkpath(dir);
    const QString path = dir + QLatin1Char('/')
                         + QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha1).toHex())
                         + QStringLiteral(".gif");
    const QString convId = m_currentConvId;
    auto send = [this, path, convId]() {
        if (m_currentConvId != convId) return;
        sendFile(QUrl::fromLocalFile(path).toString());
    };
    if (QFileInfo(path).size() > 0) {
        send();
        return;
    }
    downloadToFile(url, path, DownloadOrigin::Internal, [this, send](const QString& error) {
        if (!error.isEmpty()) {
            failNotice("Không tải được ảnh GIF: ", "Couldn't load the GIF: ", error);
            return;
        }
        send();
    });
}

void ZaloClient::setComposerUrgency(int urgency) {
    urgency = (urgency == 1 || urgency == 2) ? urgency : 0;
    if (m_composerUrgency == urgency) return;
    m_composerUrgency = urgency;
    emit composerUrgencyChanged();
}

void ZaloClient::deleteMessageForMe(const QString& msgId) {
    const QJsonObject raw = rawMessage(msgId);
    const QString convId = threadOfMessage(msgId);
    auto removeLocal = [this, convId, msgId]() {
        m_messageModel->removeMessage(convId, msgId);
        if (m_cloudItems) m_cloudItems->dropItems({msgId});
        m_rawMessages.remove(msgId);
        m_messageThread.remove(msgId);
        m_reactions.remove(msgId);
        if (m_offlineStore) m_offlineStore->deleteMessage(msgId);
        if (m_mediaArchive) m_mediaArchive->removeForMessage(convId, msgId);
        revalidateReplyTarget();
        refreshUnreadReactions();
    };
    if (raw.isEmpty() || !m_isLoggedIn) {
        removeLocal();
        return;
    }
    const QString opKey = QStringLiteral("delete:%1").arg(msgId);
    if (!m_messageOps.claim(opKey)) return;
    m_apiClient->session()->deleteMessage(convId, isGroupThread(convId), raw, true,
        [this, removeLocal, opKey](bool ok, const QJsonValue&, const QString& error, int code) {
            m_messageOps.release(opKey);
            if (failNoticeIf(ok, "Không xóa được tin nhắn: ", "Couldn't delete the message: ", error, code)) return;
            removeLocal();
        });
}

int ZaloClient::msgIndexIn(const QVariantList& rows, const QString& msgId) const {
    for (int i = 0; i < rows.size(); ++i) {
        if (rows.at(i).toMap().value(QStringLiteral("msgId")).toString() == msgId) return i;
    }
    return -1;
}

QVariantMap ZaloClient::cloudSharedSummary() const {
    int media = 0;
    int files = 0;
    int links = 0;
    int maps = 0;
    int banks = 0;
    qreal fileBytes = 0;
    const QVariantList items = cloudSharedItemsUnkeyed(QStringLiteral("all"));
    for (const QVariant& item : items) {
        const QVariantMap map = item.toMap();
        const QString type = map.value(QStringLiteral("itemType")).toString();
        if (type == QLatin1String("media") || type == QLatin1String("video")) {
            ++media;
        } else if (type == QLatin1String("file")) {
            ++files;
            fileBytes += map.value(QStringLiteral("fileSize")).toDouble();
        } else if (type == QLatin1String("link")) {
            ++links;
        } else if (type == QLatin1String("map")) {
            ++maps;
        } else if (type == QLatin1String("bank")) {
            ++banks;
        }
    }
    return {{QStringLiteral("mediaCount"), media}, {QStringLiteral("fileCount"), files},
            {QStringLiteral("linkCount"), links}, {QStringLiteral("mapCount"), maps},
            {QStringLiteral("bankCount"), banks}, {QStringLiteral("fileBytes"), fileBytes}};
}

QString ZaloClient::searchHitText(const Offline::ZaloOfflineStore::SearchHit& hit) const {
    if (!hit.text.trimmed().isEmpty()) return hit.text;
    if (hit.messageType == QLatin1String("image")) return L("[Hình ảnh]", "[Photo]");
    if (hit.messageType == QLatin1String("video")) return L("[Video]", "[Video]");
    if (hit.messageType == QLatin1String("voice")) return L("[Tin nhắn thoại]", "[Voice message]");
    if (hit.messageType == QLatin1String("file")) return L("[Tập tin]", "[File]");
    if (hit.messageType == QLatin1String("link")) return L("[Liên kết]", "[Link]");
    return hit.text;
}

void ZaloClient::requestConversationHits(const QString& query) {
    const quint64 gen = ++m_chatSearchGen;
    const QString convId = m_currentConvId;
    if (convId.isEmpty() || query.trimmed().isEmpty()) {
        emit conversationHitsReady({});
        return;
    }
    const bool useStore = cacheUsable();
    const QString path = useStore ? m_offlineStore->databasePath() : QString();
    const bool ftsUsable = useStore && m_offlineStore->ftsReady();
    const bool inMemory = !Offline::parseSearchQuery(query).hasFilters();
    const QVector<Models::MessageItem> loaded = inMemory ? m_messageModel->threadOf(convId) : QVector<Models::MessageItem>();
    runInBackground<QVector<Offline::ZaloOfflineStore::SearchHit>>(
        this,
        [path, query, convId, ftsUsable, inMemory, loaded]() {
            QVector<Offline::ZaloOfflineStore::SearchHit> hits;
            QSet<QString> seen;
            for (const auto& hit : Offline::ZaloOfflineStore::searchMessagesAt(path, query, convId, 500, ftsUsable)) {
                if (seen.contains(hit.msgId)) continue;
                seen.insert(hit.msgId);
                hits.append(hit);
            }
            if (inMemory) {
                const QStringList terms = Models::foldTerms(query);
                for (const auto& m : loaded) {
                    if (m.isRecalled || m.id.isEmpty() || seen.contains(m.id)) continue;
                    if (!Models::containsAllTerms(Models::foldForSearch(m.text), terms)) continue;
                    seen.insert(m.id);
                    Offline::ZaloOfflineStore::SearchHit hit;
                    hit.msgId = m.id;
                    hit.convId = convId;
                    hit.senderName = m.senderName;
                    hit.text = m.text;
                    hit.ts = m.ts;
                    hit.senderId = m.senderId;
                    hit.senderAvatar = m.senderAvatar;
                    hit.isMine = m.isMine;
                    hits.append(hit);
                }
            }
            std::stable_sort(hits.begin(), hits.end(), [](const auto& a, const auto& b) { return a.ts < b.ts; });
            return hits;
        },
        [this, gen, convId](QVector<Offline::ZaloOfflineStore::SearchHit> hits) {
            if (gen != m_chatSearchGen || convId != m_currentConvId) return;
            QVariantList out;
            out.reserve(hits.size());
            for (const auto& hit : hits) {
                QString name = hit.isMine ? L("Bạn", "You") : hit.senderName;
                if (name.isEmpty() && !hit.senderId.isEmpty()) name = displayNameOf(hit.senderId);
                if (name.isEmpty()) name = m_currentConvName;
                QString avatar = hit.isMine ? m_userAvatar : m_users.value(hit.senderId).avatar;
                if (avatar.isEmpty()) avatar = hit.senderAvatar;
                out.append(QVariantMap{{"msgId", hit.msgId}, {"senderName", name}, {"avatar", avatar},
                                       {"text", searchHitText(hit)}, {"ts", hit.ts}});
            }
            emit conversationHitsReady(out);
        });
}

void ZaloClient::revealMessageAsync(const QString& msgId, std::function<void(RevealResult)> done) {
    const QString convId = m_currentConvId;
    auto deferred = [this, done](RevealResult result) {
        QMetaObject::invokeMethod(this, [done, result]() { done(result); }, Qt::QueuedConnection);
    };
    if (msgId.isEmpty() || convId.isEmpty()) {
        deferred(RevealResult::Missing);
        return;
    }
    if (m_messageModel->rowOfMessage(msgId) >= 0) {
        deferred(RevealResult::Shown);
        return;
    }
    if (!cacheUsable()) {
        deferred(RevealResult::Missing);
        return;
    }
    const QString path = m_offlineStore->databasePath();
    const qint64 oldest = m_messageModel->oldestTimestamp(convId);
    const int maxGap = kMaxRevealGap;
    runInBackground<Offline::ZaloOfflineStore::RevealPlan>(
        this,
        [path, convId, msgId, oldest, maxGap]() {
            return Offline::ZaloOfflineStore::planRevealAt(path, convId, msgId, oldest, maxGap);
        },
        [this, convId, msgId, done](Offline::ZaloOfflineStore::RevealPlan plan) {
            using Outcome = Offline::ZaloOfflineStore::RevealPlan::Outcome;
            if (m_currentConvId != convId || !cacheUsable() || plan.outcome == Outcome::Missing) {
                done(RevealResult::Missing);
                return;
            }
            if (plan.outcome == Outcome::TooFar) {
                done(RevealResult::TooFar);
                return;
            }
            mergeCacheRows(convId, plan.rows, plan.raws);
            done(m_messageModel->rowOfMessage(msgId) >= 0 ? RevealResult::Shown : RevealResult::Missing);
        });
}

void ZaloClient::requestReveal(const QString& msgId) {
    revealMessageAsync(msgId, [this, msgId](RevealResult result) {
        if (result == RevealResult::TooFar) emit notice(revealTooFarText());
        emit revealFinished(msgId, static_cast<int>(result));
    });
}

QString ZaloClient::quoteFallbackId(const QString& replyId, const QString& quoteId) const {
    const QJsonObject quote = rawMessage(replyId).value(QStringLiteral("quote")).toObject();
    for (const char* key : {"cliMsgId", "globalMsgId", "msgId"}) {
        const QString id = idOf(quote.value(QLatin1String(key)));
        if (!id.isEmpty() && id != QLatin1String("0") && id != quoteId) return id;
    }
    return {};
}

QString ZaloClient::revealTooFarText() const {
    return L("Tin nhắn này nằm quá xa trong lịch sử. Hãy cuộn lên để xem dần.",
             "This message is too far back in the history. Scroll up to reach it.");
}

bool ZaloClient::openFirstPeopleHit() {
    const QVariantMap hit = m_peopleSearch->firstHitSummary();
    const QString convId = hit.value(QStringLiteral("convId")).toString();
    if (convId.isEmpty()) return false;
    openSearchResult(convId, hit.value(QStringLiteral("convName")).toString(), hit.value(QStringLiteral("avatar")).toString(),
                     hit.value(QStringLiteral("isGroup")).toBool());
    return true;
}

void ZaloClient::openSearchResult(const QString& id, const QString& name, const QString& avatar, bool isGroup) {
    if (id.isEmpty()) return;
    if (!m_conversationModel->contains(id)) {
        ensureConversation(id, isGroup);
        m_conversationModel->updateProfile(id, name, avatar);
    }
    setCurrentNavigationTab("messages");
    selectConversation(id, name, avatar);
}

void ZaloClient::openMessageFromSearch(const QString& convId, const QString& msgId) {
    if (convId.isEmpty()) return;
    if (convId != m_currentConvId) {
        const Models::ConversationItem conv = m_conversationModel->conversation(convId);
        selectConversation(convId, conv.name, conv.avatarUrl);
    }
    revealMessageAsync(msgId, [this, msgId](RevealResult result) {
        if (result == RevealResult::Shown) emit revealRequested(msgId);
        else if (result == RevealResult::TooFar) emit notice(revealTooFarText());
        else emit notice(L("Không mở được tin nhắn này trong lịch sử đã lưu", "Couldn't open this message in the stored history"));
    });
}

void ZaloClient::markMediaBroken(const QString& url) {
    if (url.isEmpty() || m_brokenMedia.contains(url)) return;
    m_brokenMedia.insert(url);
    ++m_brokenMediaRevision;
    emit brokenMediaChanged();
}

void ZaloClient::retryMedia(const QString& url) {
    if (!m_brokenMedia.remove(url)) return;
    ++m_brokenMediaRevision;
    emit brokenMediaChanged();
}

void ZaloClient::copyText(const QString& text) {
    if (auto* clipboard = QGuiApplication::clipboard()) clipboard->setText(text);
}

void ZaloClient::notifyTyping() {
    if (!m_isLoggedIn || m_blockTyping || m_currentConvId.isEmpty() || m_currentConvId == myCloudId()) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_lastTypingSent < 4000) return;
    m_lastTypingSent = now;
    m_apiClient->session()->sendTyping(m_currentConvId, currentConversationIsGroup(),
                                       [](bool, const QJsonValue&, const QString&, int) {});
}

void ZaloClient::handleTyping(const QString& threadId, const QString& userId, bool isGroup) {
    if (userId == m_myUid || threadId.isEmpty()) return;
    m_typingUntil[threadId] = QDateTime::currentMSecsSinceEpoch() + 6000;
    QString typingName;
    if (isGroup && !userId.isEmpty()) {
        m_typingUser[threadId] = userId;
        typingName = displayNameOf(userId);
    } else {
        m_typingUser.remove(threadId);
    }
    m_conversationModel->setTyping(threadId, true, typingName);
    if (!m_typingTimer->isActive()) m_typingTimer->start();
    if (threadId == m_currentConvId) emit conversationStatusChanged();
}

void ZaloClient::handleDeliveredReceipt(const QString& threadId, const QString& msgId, bool isGroup) {
    Q_UNUSED(isGroup);
    if (threadId.isEmpty() || msgId.isEmpty()) return;
    m_messageModel->markDeliveredUpTo(threadId, msgId);
}

void ZaloClient::handleSeen(const QString& threadId, const QString& msgId, const QString& userId, bool isGroup) {
    if (m_offlineStore && !m_seenBatchOpen) {
        m_seenBatchOpen = m_offlineStore->beginBatch();
        if (m_seenBatchOpen) {
            QTimer::singleShot(0, this, [this]() {
                if (m_offlineStore && m_seenBatchOpen) m_offlineStore->endBatch();
                m_seenBatchOpen = false;
            });
        }
    }
    if (userId == m_myUid) {
        if (isGroup && !threadId.isEmpty() && !msgId.isEmpty())
            applyReadPoints({QJsonObject{{"idTo", threadId}, {"lastMsgId", msgId}, {"isGroup", 1}}});
        return;
    }
    if (isGroup && !userId.isEmpty()) {
        m_messageModel->recordGroupSeen(threadId, msgId, userId);
        if (m_offlineStore) m_offlineStore->recordGroupSeen(msgId, userId);
    } else {
        m_messageModel->markSeenUpTo(threadId, msgId);
        if (m_offlineStore) m_offlineStore->markDirectSeenUpTo(threadId, msgId);
    }
}

void ZaloClient::sendSeenForCurrent() {
    if (m_currentConvId.isEmpty()) return;
    sendSeenFor(m_currentConvId, currentConversationIsGroup());
}

void ZaloClient::sendSeenFor(const QString& convId, bool isGroup) {
    if (!m_isLoggedIn || m_blockSeen || convId.isEmpty()) return;
    if (m_seenSent.size() > 5000) m_seenSent.clear();
    QJsonArray unseen;
    QStringList batchIds;
    const auto& thread = m_messageModel->threadOf(convId);
    for (auto it = thread.crbegin(); it != thread.crend(); ++it) {
        if (unseen.size() >= 50) break;
        if (it->isMine || it->isRecalled || m_seenSent.contains(it->id) || m_seenInFlight.contains(it->id)) continue;
        if (it->senderId == QLatin1String("0") || it->senderId == m_myUid) continue;
        bool ok = false;
        const qulonglong idNum = it->id.toULongLong(&ok);
        if (!ok || idNum == 0) continue;
        if (!m_rawMessages.isEmpty()) {
            const QJsonObject raw = m_rawMessages.value(it->id);
            if (!raw.isEmpty()) {
                unseen.append(raw);
                batchIds.append(it->id);
                m_seenInFlight.insert(it->id);
                continue;
            }
        }
        QJsonObject item{
            {"cliMsgId", it->cliMsgId.isEmpty() ? it->id : it->cliMsgId},
            {"msgId", it->id},
            {"uidFrom", it->senderId.isEmpty() ? convId : it->senderId},
            {"idTo", isGroup ? convId : QStringLiteral("0")},
            {"msgType", it->messageType.isEmpty() ? QStringLiteral("webchat") : it->messageType},
            {"st", 0},
            {"at", 0},
            {"cmd", 510},
            {"ts", it->ts}
        };
        unseen.append(item);
        batchIds.append(it->id);
        m_seenInFlight.insert(it->id);
    }
    if (unseen.isEmpty()) return;
    const QPointer<ZaloClient> self(this);
    const QString owner = m_myUid;
    const quint64 gen = m_logoutGen;
    m_apiClient->session()->sendSeen(convId, isGroup, unseen,
        [self, owner, gen, batchIds](bool ok, const QJsonValue&, const QString&, int) {
            if (!self || owner != self->m_myUid || gen != self->m_logoutGen) return;
            for (const QString& id : batchIds) {
                self->m_seenInFlight.remove(id);
                if (ok) self->m_seenSent.insert(id);
            }
        });
}

void ZaloClient::refreshPresence() {
    if (!m_isLoggedIn || !m_windowVisible) return;
    m_apiClient->session()->fetchFriendOnlines([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok || !m_windowVisible) return;
        QSet<QString> online;
        for (const QJsonValue& v : data.toObject().value("onlines").toArray()) {
            online.insert(idOf(v.toObject().value("userId")));
        }
        if (m_onlineIds != online) {
            m_onlineIds = online;
            m_conversationModel->setOnlineIds(online);
            m_contactModel->setOnlineIds(online);
            emit conversationStatusChanged();
        }

        if (!m_currentConvId.isEmpty() && !currentConversationIsGroup() && !m_onlineIds.contains(m_currentConvId)) {
            m_apiClient->session()->fetchLastOnline(m_currentConvId, [this, convId = m_currentConvId](bool ok2, const QJsonValue& data2, const QString&, int) {
                if (!ok2 || convId != m_currentConvId) return;
                const QJsonObject obj = data2.toObject();
                if (!obj.value("settings").toObject().value("show_online_status").toBool(true)) return;
                qint64 ts = obj.value("lastOnline").toVariant().toLongLong();
                ts = epochMs(ts);
                const qint64 nextLast = ts > 0 && ts < kMinPlausibleEpochMs ? -1 : ts;
                if (m_currentLastOnline != nextLast) {
                    m_currentLastOnline = nextLast;
                    emit conversationStatusChanged();
                }
            });
        }
    });
}

void ZaloClient::handlePresencePush(const QString& userId, qint64 lastOnline, int online) {
    if (!m_isLoggedIn || userId.isEmpty()) return;
    if (online == 0 || online == 1) {
        const bool isOnline = online == 1;
        if (isOnline != m_onlineIds.contains(userId)) {
            if (isOnline) m_onlineIds.insert(userId);
            else m_onlineIds.remove(userId);
            m_conversationModel->setOnline(userId, isOnline);
            m_contactModel->setOnline(userId, isOnline);
            emit conversationStatusChanged();
        }
    }
    if (userId == m_currentConvId && !currentConversationIsGroup() && lastOnline > 0) {
        const qint64 ts = epochMs(lastOnline);
        const qint64 nextLast = ts < kMinPlausibleEpochMs ? -1 : ts;
        if (m_currentLastOnline != nextLast) {
            m_currentLastOnline = nextLast;
            emit conversationStatusChanged();
        }
    }
}

void ZaloClient::loadLabels() {
    m_labelManager->reload();
}

void ZaloClient::dropHiddenConversationsLocally(const QSet<QString>& ids) {
    for (const QString& id : ids) {
        if (id == m_currentConvId) openWelcomeScreen();
        m_conversationModel->removeConversation(id);
        deleteLocalHistoryAsync(id, QString(), true, [](bool) {});
    }
}

void ZaloClient::setHiddenPin(const QString& pin, const QString& thenHideId) {
    m_hiddenChats->setPin(pin, [this, thenHideId]() {
        if (!thenHideId.isEmpty()) hideConversation(thenHideId, true);
    });
}

bool ZaloClient::canHideConversation(const QString& id) const {
    return !id.isEmpty() && !m_officialIds.contains(id) && !m_hiddenChats->contains(id);
}

bool ZaloClient::needsHiddenPin(const QString& id) const {
    return m_hiddenChats->contains(id) && id != m_currentConvId && id != m_hiddenChats->unlockedId();
}

void ZaloClient::openHiddenConversation(const QString& id, const QString& msgId) {
    if (id.isEmpty()) return;
    m_hiddenChats->unlock(id);
    if (!msgId.isEmpty()) {
        openMessageFromSearch(id, msgId);
        return;
    }
    const Models::ConversationItem conv = m_conversationModel->conversation(id);
    QString name = conv.name;
    if (name.isEmpty()) name = isGroupThread(id) ? m_groups.value(id).name : displayNameOf(id);
    selectConversation(id, name, conv.avatarUrl);
}

void ZaloClient::requestHiddenFlow(const QString& flow, const QString& id, bool bypass) {
    QString name;
    if (!id.isEmpty()) {
        name = m_conversationModel->conversation(id).name;
        if (name.isEmpty()) name = isGroupThread(id) ? m_groups.value(id).name : displayNameOf(id);
    }
    emit hiddenFlowRequested(flow, id, name, bypass);
}

void ZaloClient::loadArchivedChats() {
    if (!m_isLoggedIn) return;
    m_apiClient->session()->fetchArchivedChats([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) return;
        m_archivedThreads.clear();
        for (const QJsonValue& v : data.toObject().value("items").toArray()) {
            const QJsonObject o = v.toObject();
            QString id = idOf(o.value("id"));
            if (id.isEmpty()) id = idOf(o.value("conversationId"));
            if (id.isEmpty()) id = idOf(o.value("threadId"));
            if (id.isEmpty() && v.isString()) id = v.toString();
            if (!id.isEmpty()) m_archivedThreads.insert(id);
        }
        m_conversationModel->setArchivedThreads(m_archivedThreads);
        emit conversationFlagsChanged();
    });
}

void ZaloClient::loadAutoDeleteSettings() {
    if (!m_isLoggedIn) return;
    m_apiClient->session()->fetchAutoDeleteChats([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) return;
        m_autoDeleteTtl.clear();
        for (const QJsonValue& v : data.toObject().value("convers").toArray()) {
            const QJsonObject o = v.toObject();
            const QString id = idOf(o.value("destId"));
            const qint64 ttl = o.value("ttl").toVariant().toLongLong();
            if (!id.isEmpty() && ttl > 0) m_autoDeleteTtl.insert(id, ttl);
        }
        emit conversationFlagsChanged();
    });
}

void ZaloClient::hideConversation(const QString& id, bool hide) {
    m_hiddenChats->setHidden(id, isGroupThread(id), hide, m_currentConvId,
                             m_isLoggedIn && !(hide && m_officialIds.contains(id)));
}

void ZaloClient::archiveConversation(const QString& id, bool archive) {
    if (id.isEmpty()) return;
    archiveConversationWithResult(id, archive, [this](bool ok, const QString& error, int code) {
        failNoticeIf(ok, "Không thể lưu trữ hội thoại: ", "Couldn't archive the conversation: ", error, code);
    });
}

void ZaloClient::archiveConversationWithResult(const QString& id, bool archive, BulkStepDone done) {
    const bool wasArchived = m_archivedThreads.contains(id);
    if (wasArchived == archive) {
        done(true, QString(), 0);
        return;
    }
    const quint64 opGen = ++m_archiveOpGen[id];
    if (archive) m_archivedThreads.insert(id);
    else m_archivedThreads.remove(id);
    m_conversationModel->setArchivedThreads(m_archivedThreads);
    emit conversationFlagsChanged();
    QPointer<ZaloClient> self(this);
    m_apiClient->session()->setArchivedChat(id, isGroupThread(id), archive,
                                            [self, id, wasArchived, opGen, done](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!self) return;
        if (ok || self->m_archiveOpGen.value(id) != opGen) {
            done(true, QString(), 0);
            return;
        }
        if (wasArchived) self->m_archivedThreads.insert(id);
        else self->m_archivedThreads.remove(id);
        self->m_conversationModel->setArchivedThreads(self->m_archivedThreads);
        emit self->conversationFlagsChanged();
        done(false, error, code);
    });
}

void ZaloClient::setConversationAutoDelete(const QString& id, qint64 ttl) {
    if (id.isEmpty()) return;
    m_apiClient->session()->setAutoDeleteChat(id, isGroupThread(id), ttl,
                                             [this, id, ttl](bool ok, const QJsonValue&, const QString& error, int code) {
        if (failNoticeIf(ok, "Không thể đặt tin tự xóa: ", "Couldn't set disappearing messages: ", error, code)) return;
        if (ttl > 0) m_autoDeleteTtl.insert(id, ttl);
        else m_autoDeleteTtl.remove(id);
        emit conversationFlagsChanged();
    });
}

void ZaloClient::refreshFriendRequests() {
    if (!m_isLoggedIn) return;
    const quint64 gen = m_logoutGen;
    m_apiClient->session()->fetchFriendRecommendations([this, gen](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok || gen != m_logoutGen || !m_isLoggedIn) return;
        m_friendRequests.clear();
        QSet<QString> currentIds;
        for (const QJsonValue& v : data.toObject().value("recommItems").toArray()) {
            const QJsonObject info = v.toObject().value("dataInfo").toObject();
            if (info.value("recommType").toInt() != 2) continue;
            Models::ContactItem c;
            c.id = idOf(info.value("userId"));
            c.name = pickName(info);
            c.avatarUrl = info.value("avatar").toString();
            c.category = "invites";
            c.subtitle = info.value("recommInfo").toObject().value("message").toString();
            m_friendRequests.append(c);
            m_users[c.id] = {c.name, c.avatarUrl, 0};
            if (!c.id.isEmpty()) currentIds.insert(c.id);
        }
        if (!m_friendRequestsSeeded) {
            for (const auto& c : std::as_const(m_friendRequests)) {
                if (c.id.isEmpty()) continue;
                if (m_pendingFriendRequestNotifyUids.remove(c.id)) {
                    notifyIncomingFriendRequest(c.id, c.name, c.avatarUrl, c.subtitle);
                } else {
                    m_knownFriendRequestIds.insert(c.id);
                }
            }
            m_friendRequestsSeeded = true;
        } else {
            for (auto it = m_knownFriendRequestIds.begin(); it != m_knownFriendRequestIds.end();) {
                if (!currentIds.contains(*it)) it = m_knownFriendRequestIds.erase(it);
                else ++it;
            }
            for (const auto& c : std::as_const(m_friendRequests)) {
                if (c.id.isEmpty()) continue;
                m_pendingFriendRequestNotifyUids.remove(c.id);
                if (!m_knownFriendRequestIds.contains(c.id)) {
                    notifyIncomingFriendRequest(c.id, c.name, c.avatarUrl, c.subtitle);
                }
            }
        }
        m_pendingFriendRequestNotifyUids.clear();
        loadSeenFriendRequests();
        bool pruned = false;
        for (auto it = m_seenFriendRequestIds.begin(); it != m_seenFriendRequestIds.end();) {
            if (!currentIds.contains(*it)) {
                it = m_seenFriendRequestIds.erase(it);
                pruned = true;
            } else {
                ++it;
            }
        }
        if (pruned) saveSeenFriendRequests();
        recomputeUnreadFriendRequests();
        emit notificationSourcesChanged();
        rebuildContacts();
    });
}

void ZaloClient::loadSeenFriendRequests() {
    if (m_seenFriendRequestsLoaded) return;
    const QString uid = !m_cachedUid.isEmpty() ? m_cachedUid
        : (m_apiClient && m_apiClient->session() ? m_apiClient->session()->uid() : QString());
    if (uid.isEmpty()) return;
    m_seenFriendRequestsLoaded = true;
    const QStringList list = Platform::AppSettings::value(QStringLiteral("friendRequests/seen/") + uid).toStringList();
    m_seenFriendRequestIds = QSet<QString>(list.cbegin(), list.cend());
}

void ZaloClient::saveSeenFriendRequests() const {
    const QString uid = !m_cachedUid.isEmpty() ? m_cachedUid
        : (m_apiClient && m_apiClient->session() ? m_apiClient->session()->uid() : QString());
    if (uid.isEmpty()) return;
    QStringList list(m_seenFriendRequestIds.cbegin(), m_seenFriendRequestIds.cend());
    list.sort();
    Platform::AppSettings::setValue(QStringLiteral("friendRequests/seen/") + uid, list);
}

void ZaloClient::recomputeUnreadFriendRequests() {
    loadSeenFriendRequests();
    const bool viewingInvites = m_currentNavigationTab == QLatin1String("contacts")
        && m_contactModel && m_contactModel->activeCategory() == QLatin1String("invites");
    if (viewingInvites) {
        bool added = false;
        for (const auto& c : std::as_const(m_friendRequests)) {
            if (!c.id.isEmpty() && !m_seenFriendRequestIds.contains(c.id)) {
                m_seenFriendRequestIds.insert(c.id);
                added = true;
            }
        }
        if (added) saveSeenFriendRequests();
    }
    int unseen = 0;
    for (const auto& c : std::as_const(m_friendRequests)) {
        if (!c.id.isEmpty() && !m_seenFriendRequestIds.contains(c.id)) ++unseen;
    }
    if (unseen != m_unreadFriendRequestCount) {
        m_unreadFriendRequestCount = unseen;
        emit unreadFriendRequestCountChanged();
    }
}

void ZaloClient::markFriendRequestsSeen() {
    loadSeenFriendRequests();
    bool added = false;
    for (const auto& c : std::as_const(m_friendRequests)) {
        if (!c.id.isEmpty() && !m_seenFriendRequestIds.contains(c.id)) {
            m_seenFriendRequestIds.insert(c.id);
            added = true;
        }
    }
    if (added) saveSeenFriendRequests();
    if (m_unreadFriendRequestCount != 0) {
        m_unreadFriendRequestCount = 0;
        emit unreadFriendRequestCountChanged();
    }
}

void ZaloClient::notifyIncomingFriendRequest(const QString& uid, const QString& name, const QString& avatar, const QString& message) {
    if (!m_isLoggedIn || uid.isEmpty()) return;
    if (m_knownFriendRequestIds.contains(uid)) return;
    m_knownFriendRequestIds.insert(uid);
    if (!m_notifyFriendRequests) return;

    const auto* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance());
    const bool focused = app && app->focusWindow();
    const bool callRinging = m_calls
        && (m_calls->phase() == QLatin1String("incoming") || m_calls->phase() == QLatin1String("outgoing"));
    if (m_notifySound && !focused && !callRinging && m_sound) {
        m_sound->play("notification", m_selectedNotiSound);
    }

    const bool hide = m_antiPeeking || (m_appLock && m_appLock->locked());
    const QString sender = name.trimmed().isEmpty() ? displayNameOf(uid) : name.trimmed();
    const QString displaySender = hide ? L("Có lời mời kết bạn mới", "New friend request")
                                       : (sender.isEmpty() ? uid : sender);
    const QString trimmedMsg = message.simplified();
    const QString displayMsg = hide ? QString()
                                    : (trimmedMsg.isEmpty() ? L("Đã gửi lời mời kết bạn", "Sent you a friend request")
                                                            : trimmedMsg);

    if (m_notifications) {
        Platform::DesktopNotifications::Request request;
        request.title = hide ? QStringLiteral("Zalos") : displaySender;
        request.body = hide ? L("Có lời mời kết bạn mới", "New friend request") : displayMsg;
        request.category = QStringLiteral("im.received");
        request.actions = {{QStringLiteral("default"), L("Xem lời mời", "View request")}};
        if (!hide) {
            request.actions.append({QStringLiteral("accept"), L("Chấp nhận", "Accept")});
        }
        m_notifications->show(QStringLiteral("friend_request:") + uid, request);
    }

    emit friendRequestArrived(uid, displaySender, hide ? QString() : avatar, displayMsg);
}

void ZaloClient::openFriendRequests() {
    setCurrentNavigationTab(QStringLiteral("contacts"));
    if (m_contactModel) m_contactModel->setCategoryFilter(QStringLiteral("invites"));
    markFriendRequestsSeen();
    refreshFriendRequests();
    emit friendRequestsOpened();
}

void ZaloClient::acceptFriendRequest(const QString& uid) {
    m_apiClient->session()->acceptFriendRequest(uid, [this, uid](bool ok, const QJsonValue&, const QString& error, int code) {
        if (failNoticeIf(ok, "Không đồng ý kết bạn được: ", "Couldn't accept the request: ", error, code)) return;
        emit notice(L("Đã trở thành bạn bè.", "You are now friends."));
        if (m_activeProfile.userId == uid) {
            m_activeProfile.isFriend = true;
            m_activeProfile.friendRequestState = 0;
            emit currentProfileChanged();
        }
        if (m_notifications) m_notifications->close(QStringLiteral("friend_request:") + uid);
        m_knownFriendRequestIds.remove(uid);
        if (m_seenFriendRequestIds.remove(uid)) saveSeenFriendRequests();
        m_friendIds.insert(uid);
        m_friendRequests.erase(std::remove_if(m_friendRequests.begin(), m_friendRequests.end(),
                                              [&](const Models::ContactItem& c) { return c.id == uid; }),
                               m_friendRequests.end());
        recomputeUnreadFriendRequests();
        rebuildContacts();
    });
}

void ZaloClient::rejectFriendRequest(const QString& uid) {
    m_apiClient->session()->rejectFriendRequest(uid, [this, uid](bool ok, const QJsonValue&, const QString& error, int code) {
        if (failNoticeIf(ok, "Không từ chối được lời mời: ", "Couldn't decline the request: ", error, code)) return;
        setProfileFriendRequestState(uid, 0);
        if (m_notifications) m_notifications->close(QStringLiteral("friend_request:") + uid);
        m_knownFriendRequestIds.remove(uid);
        if (m_seenFriendRequestIds.remove(uid)) saveSeenFriendRequests();
        m_friendRequests.erase(std::remove_if(m_friendRequests.begin(), m_friendRequests.end(),
                                              [&](const Models::ContactItem& c) { return c.id == uid; }),
                               m_friendRequests.end());
        recomputeUnreadFriendRequests();
        rebuildContacts();
    });
}

bool ZaloClient::isOfficialOrSystemAccount(const QString& id, const QString& name) const {
    if (id.isEmpty() || id.startsWith('g')) return false;
    if (m_officialIds.contains(id)) return true;
    const QString key = Models::foldForSearch(name.isEmpty() ? displayNameOf(id) : name).simplified();
    if (key.isEmpty()) return false;
    if (!m_friendIds.contains(id) && (key == QLatin1String("zalo") || key.startsWith(QLatin1String("zalo "))))
        return true;
    return key == QLatin1String("zbusiness") || key == QLatin1String("zcloud") || key == QLatin1String("zalopay")
        || key == QLatin1String("thoi tiet") || key.contains(QLatin1String("medlatec"));
}

bool ZaloClient::currentConversationIsCloud() const {
    if (m_currentConvId.isEmpty()) return false;
    if (m_currentConvId == myCloudId() || m_currentConvId == m_myUid) return true;
    const QString name = m_currentConvName.trimmed();
    if (name.compare(QLatin1String("My Documents"), Qt::CaseInsensitive) == 0 ||
        name.compare(QLatin1String("Cloud của tôi"), Qt::CaseInsensitive) == 0 ||
        name.compare(QLatin1String("Truyền File"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    return false;
}

bool ZaloClient::currentConversationIsOfficial() const {
    const QString name = m_currentConvName.isEmpty() && !m_currentConvId.isEmpty()
                             ? m_conversationModel->conversation(m_currentConvId).name
                             : m_currentConvName;
    return isOfficialOrSystemAccount(m_currentConvId, name);
}

bool ZaloClient::currentConversationIsDeleted() const {
    if (m_currentConvId.isEmpty() || isGroupThread(m_currentConvId) || m_friendIds.contains(m_currentConvId)) return false;
    const Models::ConversationItem conv = m_conversationModel->conversation(m_currentConvId);
    if (conv.id.isEmpty()) return false;
    return m_currentConvName.trimmed().isEmpty() && conv.name.trimmed().isEmpty();
}

bool ZaloClient::currentConversationCanCall() const {
    if (m_currentConvId.isEmpty()) return false;
    if (currentConversationIsCloud() || currentConversationIsOfficial()) return false;
    if (currentConversationBlocked() || m_inactiveIds.contains(m_currentConvId)) return false;
    return true;
}

bool ZaloClient::currentConversationCanCreateGroup() const {
    if (m_currentConvId.isEmpty()) return false;
    if (currentConversationIsCloud() || currentConversationIsOfficial()) return false;
    return true;
}

bool ZaloClient::currentConversationCanShareContact() const {
    if (m_currentConvId.isEmpty() || currentConversationIsGroup()) return false;
    if (currentConversationIsCloud()) return false;
    return true;
}

bool ZaloClient::currentConversationIsOnline() const {
    if (m_currentConvId.isEmpty() || currentConversationIsGroup() || currentConversationIsCloud() || currentConversationIsOfficial()) return false;
    return m_onlineIds.contains(m_currentConvId);
}

bool ZaloClient::currentConversationIsTyping() const {
    if (m_currentConvId.isEmpty() || currentConversationIsCloud()) return false;
    return m_typingUntil.contains(m_currentConvId);
}

QString ZaloClient::currentConversationStatus() const {
    if (m_currentConvId.isEmpty() || currentConversationIsCloud()) return {};
    if (m_typingUntil.contains(m_currentConvId)) {
        if (currentConversationIsGroup() && m_typingUser.contains(m_currentConvId)) {
            const QString name = displayNameOf(m_typingUser.value(m_currentConvId));
            if (!name.isEmpty()) return L("%1 đang soạn tin...", "%1 is typing...").arg(name);
        }
        return L("Đang soạn tin...", "Typing...");
    }
    if (currentConversationIsGroup()) {
        const int members = currentConversationMemberCount();
        return members > 0 ? QString::number(members) + L(" thành viên", " members") : QString();
    }
    if (currentConversationIsOfficial()) return L("Tài khoản chính thức", "Official account");
    if (m_inactiveIds.contains(m_currentConvId)) return L("Tài khoản đã ngừng hoạt động", "Account no longer active");
    if (m_onlineIds.contains(m_currentConvId)) return L("Đang hoạt động", "Active now");
    if (m_currentLastOnline < 0) return {};
    if (m_currentLastOnline > 0) {
        qint64 lastMs = m_currentLastOnline;
        lastMs = epochMs(lastMs);
        if (lastMs < kMinPlausibleEpochMs) return {};
        const qint64 diffMs = QDateTime::currentMSecsSinceEpoch() - lastMs;
        const qint64 minutes = diffMs / 60000;
        if (minutes < 1) return L("Vừa mới truy cập", "Just now");
        if (minutes < 60) return L("Truy cập %1 phút trước", "Last seen %1m ago").arg(qMax<qint64>(1, minutes));
        if (minutes < 24 * 60) return L("Truy cập %1 giờ trước", "Last seen %1h ago").arg(minutes / 60);
        const qint64 days = minutes / (24 * 60);
        if (days == 1) return L("Truy cập hôm qua", "Last seen yesterday");
        if (days < 7) return L("Truy cập %1 ngày trước", "Last seen %1d ago").arg(days);
        const QDateTime dt = QDateTime::fromMSecsSinceEpoch(lastMs);
        return L("Truy cập %1", "Last seen %1").arg(dt.toString("dd/MM/yyyy"));
    }
    return L("Truy cập gần đây", "Recently active");
}

bool ZaloClient::currentConversationHasPresence() const {
    if (m_currentConvId.isEmpty() || currentConversationIsGroup() || currentConversationIsCloud()) return false;
    if (currentConversationIsOfficial() || m_inactiveIds.contains(m_currentConvId)) return false;
    return m_currentLastOnline >= 0;
}

void ZaloClient::noticeCallUnavailable(const QString& reason) {
    const QString why = reason == QLatin1String("engine_missing")
        ? L("thiếu thành phần gọi đi kèm Zalos (hãy cài lại Zalos)",
            "a bundled component needed for calls is missing (reinstall Zalos)")
        : L("không tạo được khóa truyền tin nội bộ cho cuộc gọi", "the local call transport key could not be created");
    emit notice(L("Chưa gọi được: ", "Calls unavailable: ") + why);
}

void ZaloClient::startVoiceCall() {
    if (m_currentConvId.isEmpty() || currentConversationIsGroup() || !currentConversationCanCall()) return;
    m_calls->refreshAvailability();
    if (!m_calls->isAvailable()) {
        noticeCallUnavailable(m_calls->unavailableReason());
        return;
    }
    m_calls->startVoiceCall(m_currentConvId, m_currentConvName, m_currentConvAvatar);
}

void ZaloClient::startVideoCall() {
    if (m_currentConvId.isEmpty() || currentConversationIsGroup() || !currentConversationCanCall()) return;
    m_calls->refreshAvailability();
    if (!m_calls->isAvailable()) {
        noticeCallUnavailable(m_calls->unavailableReason());
        return;
    }
    m_calls->startVideoCall(m_currentConvId, m_currentConvName, m_currentConvAvatar);
}

void ZaloClient::startCallWithUser(const QString& userId, const QString& name, const QString& avatar, bool isVideo) {
    if (userId.isEmpty() || userId == myCloudId() || isGroupThread(userId)) return;
    m_calls->refreshAvailability();
    if (!m_calls->isAvailable()) {
        noticeCallUnavailable(m_calls->unavailableReason());
        return;
    }
    const QString peerName = name.isEmpty() ? m_users.value(userId).name : name;
    if (isVideo) {
        m_calls->startVideoCall(userId, peerName, avatar);
    } else {
        m_calls->startVoiceCall(userId, peerName, avatar);
    }
}

void ZaloClient::startGroupCall(bool isVideo) {
    if (m_currentConvId.isEmpty() || !currentConversationIsGroup()) return;
    m_calls->refreshAvailability();
    if (!m_calls->isAvailable()) {
        noticeCallUnavailable(m_calls->unavailableReason());
        return;
    }
    const QVariantList members = groupMembers(m_currentConvId);
    const auto conv = m_conversationModel->conversation(m_currentConvId);
    const QString groupAvatar = m_currentConvAvatar.isEmpty() ? conv.avatarUrl : m_currentConvAvatar;
    m_calls->startGroupCall(m_currentConvId, m_currentConvName, groupAvatar, members, isVideo,
                            m_conversationModel->memberAvatars(m_currentConvId), conv.memberCount);
}

void ZaloClient::startGroupCallWith(const QString& groupId, const QStringList& memberIds) {
    if (groupId.isEmpty() || groupId != m_currentConvId || !currentConversationIsGroup() || memberIds.isEmpty()) return;
    m_calls->refreshAvailability();
    if (!m_calls->isAvailable()) {
        noticeCallUnavailable(m_calls->unavailableReason());
        return;
    }
    const QSet<QString> wanted(memberIds.cbegin(), memberIds.cend());
    QVariantList chosen;
    for (const QVariant& item : groupMembers(groupId)) {
        const QVariantMap m = item.toMap();
        if (wanted.contains(m.value("id").toString())) chosen.append(item);
    }
    if (chosen.isEmpty()) return;
    const auto conv = m_conversationModel->conversation(m_currentConvId);
    const QString groupAvatar = m_currentConvAvatar.isEmpty() ? conv.avatarUrl : m_currentConvAvatar;
    m_calls->startGroupCall(m_currentConvId, m_currentConvName, groupAvatar, chosen, true,
                            m_conversationModel->memberAvatars(m_currentConvId), conv.memberCount);
}

void ZaloClient::setAppLanguage(const QString& lang) {
    if (m_appLanguage != lang && (lang == "vi" || lang == "en")) {
        m_appLanguage = lang;
        m_messageModel->setEnglish(lang == QLatin1String("en"));
        m_conversationModel->setEnglish(lang == QLatin1String("en"));
        m_apiClient->setLanguage(lang);
        Offline::DataTransfer::setLanguage(lang);
        if (m_historySync) m_historySync->setLanguage(lang);
        if (m_business) m_business->retranslate();
        saveSession();
        emit appLanguageChanged();
        emit m_updates->updateCheckChanged();
        emit composerStateChanged();
        emit conversationStatusChanged();
    }
}

void ZaloClient::refreshGroupInvites() {
    if (!m_isLoggedIn || !m_apiClient->session()) return;
    m_groupInvitesLoading = true;
    emit groupInvitesChanged();
    QPointer<ZaloClient> self(this);
    m_apiClient->session()->fetchGroupInviteBoxList(0, 20, [self](bool ok, const QJsonValue& data, const QString&, int) {
        if (!self) return;
        self->m_groupInvitesLoading = false;
        if (!ok) {
            emit self->groupInvitesChanged();
            return;
        }
        const QJsonArray arr = data.toObject().value("invitations").toArray();
        QVariantList out;
        for (const QJsonValue& v : arr) {
            const QJsonObject inv = v.toObject();
            const QJsonObject g = inv.value("groupInfo").toObject();
            const QJsonObject inviter = inv.value("inviterInfo").toObject();
            const QString gid = g.value("groupId").toString(inv.value("grid").toString());
            if (gid.isEmpty()) continue;
            out.append(QVariantMap{
                {"groupId", gid},
                {"name", g.value("name").toString(gid)},
                {"avatar", g.value("avt").toString()},
                {"memberCount", g.value("totalMember").toInt()},
                {"inviterName", pickName(inviter)},
                {"expiredTs", inv.value("expiredTs").toString()},
            });
        }
        self->m_groupInvites = out;
        emit self->groupInvitesChanged();
    });
}

void ZaloClient::joinGroupInvite(const QString& groupId) {
    if (!m_isLoggedIn || !m_apiClient->session() || groupId.isEmpty()) return;
    m_apiClient->session()->joinGroupInviteBox(groupId, [this, groupId](bool ok, const QJsonValue&, const QString& err, int code) {
        if (failNoticeIf(ok, "Không thể tham gia nhóm: ", "Could not join group: ", err, code)) return;
        for (int i = m_groupInvites.size() - 1; i >= 0; --i) {
            if (m_groupInvites.at(i).toMap().value("groupId").toString() == groupId) {
                m_groupInvites.removeAt(i);
            }
        }
        emit groupInvitesChanged();
        loadAccountData();
        emit notice(L("Đã tham gia nhóm", "Joined group"));
    });
}

void ZaloClient::deleteGroupInvite(const QString& groupId, bool blockFuture) {
    if (!m_isLoggedIn || !m_apiClient->session() || groupId.isEmpty()) return;
    m_apiClient->session()->deleteGroupInviteBox({groupId}, blockFuture, [this, groupId](bool ok, const QJsonValue&, const QString& err, int code) {
        if (failNoticeIf(ok, "Không thể xóa lời mời nhóm: ", "Could not delete group invite: ", err, code)) return;
        for (int i = m_groupInvites.size() - 1; i >= 0; --i) {
            if (m_groupInvites.at(i).toMap().value("groupId").toString() == groupId) {
                m_groupInvites.removeAt(i);
            }
        }
        emit groupInvitesChanged();
        emit notice(L("Đã xóa lời mời nhóm", "Group invite removed"));
    });
}

void ZaloClient::refreshFriendRecommendations() {
    if (!m_isLoggedIn || !m_apiClient->session()) return;
    m_recommendationsLoading = true;
    emit friendRecommendationsChanged();
    QPointer<ZaloClient> self(this);
    m_apiClient->session()->fetchFriendRecommendations([self](bool ok, const QJsonValue& data, const QString&, int) {
        if (!self) return;
        self->m_recommendationsLoading = false;
        if (!ok) {
            emit self->friendRecommendationsChanged();
            return;
        }
        const QJsonArray arr = data.toObject().value("recommItems").toArray();
        QVariantList out;
        for (const QJsonValue& v : arr) {
            const QJsonObject item = v.toObject();
            const QJsonObject info = item.value("dataInfo").toObject();
            const QString uid = info.value("userId").toString();
            if (uid.isEmpty() || uid == self->m_myUid || self->m_friendIds.contains(uid)) continue;
            out.append(QVariantMap{
                {"id", uid},
                {"name", pickName(info)},
                {"avatar", info.value("avatar").toString()},
                {"message", item.value("recommInfo").toObject().value("message").toString()},
                {"isSent", info.value("isSeenFriendReq").toBool()},
            });
        }
        self->m_friendRecommendations = out;
        emit self->friendRecommendationsChanged();
    });
}

void ZaloClient::setLinkedDevicesForTesting(const QVariantList& devices) {
    m_linkedDevices = devices;
    m_linkedDevicesFetchedMs = QDateTime::currentMSecsSinceEpoch();
    m_linkedDevicesLoading = false;
    emit linkedDevicesChanged();
}

QVariantList ZaloClient::otherLinkedDeviceRows() const {
    QVariantList rows;
    for (const QVariant& value : m_linkedDevices) {
        const QVariantMap dev = value.toMap();
        if (dev.value(QStringLiteral("isCurrent")).toBool()) continue;
        const QString platform = dev.value(QStringLiteral("platformKind")).toString();
        const QString status = dev.value(QStringLiteral("statusKind")).toString();
        rows.append(QVariantMap{
            {QStringLiteral("isCompanion"), dev.value(QStringLiteral("isCompanion")).toBool()},
            {QStringLiteral("platformKind"), platform.isEmpty() ? QStringLiteral("unknown") : platform},
            {QStringLiteral("statusKind"), status.isEmpty() ? QStringLiteral("active") : status},
            {QStringLiteral("deviceName"), dev.value(QStringLiteral("deviceName")).toString()},
            {QStringLiteral("timeText"), dev.value(QStringLiteral("timeText")).toString()},
            {QStringLiteral("expireText"), dev.value(QStringLiteral("expireText")).toString()}
        });
    }
    return rows;
}

QString ZaloClient::currentLinkedDeviceTimeText() const {
    QString text;
    for (const QVariant& value : m_linkedDevices) {
        const QVariantMap dev = value.toMap();
        if (dev.value(QStringLiteral("isCurrent")).toBool()) text = dev.value(QStringLiteral("timeText")).toString();
    }
    return text;
}

void ZaloClient::refreshLinkedDevices(bool force) {
    constexpr qint64 kLinkedDevicesTtlMs = 2 * 60 * 1000;
    if (!m_isLoggedIn || !m_apiClient->session() || m_linkedDevicesLoading) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!force && m_linkedDevicesFetchedMs > 0 && now - m_linkedDevicesFetchedMs < kLinkedDevicesTtlMs) return;
    m_linkedDevicesLoading = true;
    emit linkedDevicesChanged();
    const quint64 gen = m_logoutGen;
    const QString currentImei = m_apiClient->session()->imei();
    m_apiClient->session()->fetchLinkedDevices([this, gen, currentImei](bool ok, const QJsonValue& data, const QString& err, int code) {
        if (gen != m_logoutGen) return;
        m_linkedDevicesLoading = false;
        if (!ok) {
            emit linkedDevicesChanged();
            failNotice("Không lấy được danh sách thiết bị: ", "Could not load linked devices: ", err, code);
            return;
        }
        m_linkedDevicesFetchedMs = QDateTime::currentMSecsSinceEpoch();
        const QJsonValue devsVal = data.toObject().value("devices");
        QVariantList out;
        auto normalizePlatform = [](const QJsonValue& v, bool isCompanion) -> QString {
            if (!isCompanion) return QStringLiteral("mobile");
            if (v.isDouble()) {
                const int codeNum = v.toInt(-1);
                if (codeNum == 0) return QStringLiteral("mobile");
                if (codeNum == 1) return QStringLiteral("web");
                if (codeNum == 2) return QStringLiteral("pc");
            }
            const QString s = v.toVariant().toString().trimmed().toLower();
            if (s == QLatin1String("0") || s == QLatin1String("mobile") || s == QLatin1String("ios") || s == QLatin1String("android"))
                return QStringLiteral("mobile");
            if (s == QLatin1String("1") || s == QLatin1String("web"))
                return QStringLiteral("web");
            if (s == QLatin1String("2") || s == QLatin1String("pc") || s == QLatin1String("windows")
                || s == QLatin1String("darwin") || s == QLatin1String("macos") || s == QLatin1String("linux"))
                return QStringLiteral("pc");
            return QStringLiteral("unknown");
        };
        auto normalizeStatus = [](const QJsonValue& v) -> QString {
            if (v.isUndefined() || v.isNull()) return QStringLiteral("active");
            if (v.isDouble()) {
                const int s = v.toInt(1);
                if (s == 0) return QStringLiteral("stale");
                if (s == 2) return QStringLiteral("deactivated");
                return QStringLiteral("active");
            }
            const QString s = v.toVariant().toString().trimmed().toLower();
            if (s == QLatin1String("0") || s == QLatin1String("stale")) return QStringLiteral("stale");
            if (s == QLatin1String("2") || s == QLatin1String("deactivated")) return QStringLiteral("deactivated");
            return QStringLiteral("active");
        };
        auto appendDevice = [&out, &currentImei, &normalizePlatform, &normalizeStatus](const QJsonObject& d, bool isCompanion) {
            const qint64 ts = d.value("lastUpdateTs").toVariant().toLongLong();
            const qint64 expireTs = d.value("expireTs").toVariant().toLongLong();
            QString id = d.value("masterId").toVariant().toString().trimmed();
            if (id.isEmpty()) id = d.value("deviceId").toVariant().toString().trimmed();
            if (id.isEmpty()) id = d.value("id").toVariant().toString().trimmed();
            if (id.isEmpty() && d.isEmpty()) return;
            const QString platformKind = normalizePlatform(d.value("platform"), isCompanion);
            const QString statusKind = normalizeStatus(d.value("status"));
            QString deviceName = d.value("deviceName").toString().trimmed();
            if (deviceName.isEmpty()) deviceName = d.value("name").toString().trimmed();
            const bool isCurrent = d.value("isCurrent").toBool(false)
                                   || (!currentImei.isEmpty() && !id.isEmpty() && id.compare(currentImei, Qt::CaseInsensitive) == 0);
            out.append(QVariantMap{
                {"id", id.isEmpty() ? QStringLiteral("Zalo") : id},
                {"isCompanion", isCompanion},
                {"platformKind", platformKind},
                {"statusKind", statusKind},
                {"deviceName", deviceName},
                {"isCurrent", isCurrent},
                {"lastUpdateTs", ts},
                {"timeText", ts > 0 ? QDateTime::fromMSecsSinceEpoch(epochMs(ts)).toString("dd/MM/yyyy HH:mm") : QString()},
                {"expireText", expireTs > 0 ? QDateTime::fromMSecsSinceEpoch(epochMs(expireTs)).toString("dd/MM/yyyy") : QString()},
                {"companionsCount", d.value("companions").toArray().size()},
            });
        };
        if (devsVal.isObject()) {
            const QJsonObject master = devsVal.toObject();
            appendDevice(master, false);
            for (const QJsonValue& c : master.value("companions").toArray()) {
                if (c.isObject()) appendDevice(c.toObject(), true);
                else if (!c.toString().isEmpty()) {
                    out.append(QVariantMap{
                        {"id", c.toString()},
                        {"isCompanion", true},
                        {"platformKind", QStringLiteral("unknown")},
                        {"statusKind", QStringLiteral("active")},
                        {"deviceName", QString()},
                        {"isCurrent", false},
                        {"timeText", QString()},
                        {"expireText", QString()},
                    });
                }
            }
        } else if (devsVal.isArray()) {
            for (const QJsonValue& v : devsVal.toArray()) {
                if (v.isObject()) appendDevice(v.toObject(), false);
            }
        }
        m_linkedDevices = out;
        emit linkedDevicesChanged();
    });
}

void ZaloClient::scanAndOpenUrl(const QString& url) {
    const QString trimmed = url.trimmed();
    if (trimmed.isEmpty()) return;
    if (!m_isLoggedIn || !m_apiClient->session()) {
        openExternalUrl(trimmed);
        return;
    }
    auto settled = std::make_shared<bool>(false);
    QPointer<ZaloClient> self(this);
    QTimer::singleShot(kScanUrlWaitMs, this, [this, settled, trimmed]() {
        if (*settled) return;
        *settled = true;
        openExternalUrl(trimmed);
    });
    m_apiClient->session()->scanUrl(trimmed, [self, settled, trimmed](bool ok, const QJsonValue& data, const QString&, int) {
        if (!self || *settled) return;
        *settled = true;
        if (ok && data.isObject() && data.toObject().contains("isSafe") && !data.toObject().value("isSafe").toBool(true)) {
            emit self->notice(self->L("Cảnh báo: Zalo đánh dấu liên kết này có thể không an toàn.",
                                      "Warning: Zalo flagged this link as potentially unsafe."));
            return;
        }
        self->openExternalUrl(trimmed);
    });
}

void ZaloClient::reportAbuse(const QString& threadId, bool isGroup, int reason, const QString& content) {
    if (!m_isLoggedIn || !m_apiClient->session() || threadId.isEmpty()) return;
    m_apiClient->session()->sendReport(threadId, isGroup, reason, content,
        [this](bool ok, const QJsonValue&, const QString& err, int code) {
            if (failNoticeIf(ok, "Gửi báo cáo thất bại: ", "Report failed: ", err, code)) return;
            emit notice(L("Đã gửi báo cáo vi phạm", "Abuse report submitted"));
        });
}

void ZaloClient::upgradeGroupToCommunity(const QString& groupId) {
    if (!m_isLoggedIn || !m_apiClient->session() || groupId.isEmpty()) return;
    QPointer<ZaloClient> self(this);
    m_apiClient->session()->upgradeGroupToCommunity(groupId,
        [self, groupId](bool ok, const QJsonValue&, const QString& err, int code) {
            if (!self) return;
            if (!ok) {
                self->failNotice("Không thể nâng cấp lên Cộng đồng: ", "Could not upgrade to Community: ", err, code);
                return;
            }
            self->loadGroupInfo({groupId});
            emit self->notice(self->L("Đã nâng cấp nhóm lên Cộng đồng", "Group upgraded to Community"));
        });
}

namespace {

QString keepDigits(const QString& raw) {
    QString out;
    out.reserve(raw.size());
    for (const QChar ch : raw) {
        if (ch.isDigit()) out.append(ch);
    }
    return out;
}

}

void ZaloClient::refreshBankAccounts() {
    if (!m_isLoggedIn || !m_apiClient->session()) return;
    QPointer<ZaloClient> guard(this);
    m_apiClient->session()->fetchBankList([guard](bool ok, const QJsonValue& data, const QString&, int) {
        if (!guard || !ok) return;
        guard->m_bankDirectory->setBanks(data.toObject().value(QStringLiteral("banks")).toArray());
    });
    ++m_bankAccountsRequestsInFlight;
    emit bankDataChanged();
    m_apiClient->session()->fetchBankAccounts(0, 50, [guard](bool ok, const QJsonValue& data, const QString&, int) {
        if (!guard) return;
        guard->m_bankAccountsRequestsInFlight = qMax(0, guard->m_bankAccountsRequestsInFlight - 1);
        if (!ok) {
            emit guard->bankDataChanged();
            return;
        }
        const QJsonArray arr = data.toObject().value(QStringLiteral("myBanks")).toArray();
        QVariantList accounts;
        for (const QJsonValue& v : arr) {
            const QJsonObject a = v.toObject();
            const int bin = a.value(QStringLiteral("bin")).toVariant().toInt();
            QString bankName = guard->m_bankDirectory->shortName(bin);
            if (bankName.isEmpty()) bankName = a.value(QStringLiteral("bank_name")).toString();
            accounts.append(QVariantMap{
                {QStringLiteral("accountId"), a.value(QStringLiteral("account_id")).toVariant().toInt()},
                {QStringLiteral("bin"), bin},
                {QStringLiteral("bankName"), bankName},
                {QStringLiteral("numAccBank"), a.value(QStringLiteral("bank_number")).toString()},
                {QStringLiteral("nameAccBank"), a.value(QStringLiteral("holder_name")).toString()},
                {QStringLiteral("isDefault"), a.value(QStringLiteral("is_default")).toBool(a.value(QStringLiteral("default")).toBool())},
            });
        }
        guard->m_bankAccountList->apply(accounts);
        guard->backfillBankCardHolders();
        emit guard->bankDataChanged();
    });
}

bool ZaloClient::hasBankAccount(int binBank, const QString& numAccBank, int excludeAccountId) const {
    const QString digits = keepDigits(numAccBank);
    if (!m_bankAccountList || binBank <= 0 || digits.isEmpty()) return false;
    for (int i = 0; i < m_bankAccountList->count(); ++i) {
        const auto* acc = m_bankAccountList->at(i);
        if (!acc) continue;
        if (excludeAccountId > 0 && acc->accountId() == excludeAccountId) continue;
        if (acc->bin() == binBank && keepDigits(acc->numAccBank()) == digits) return true;
    }
    return false;
}

void ZaloClient::setBankAccountsForTesting(const QVariantList& accounts) {
    if (!m_bankAccountList) return;
    m_bankAccountList->apply(accounts);
    backfillBankCardHolders();
    emit bankDataChanged();
}

void ZaloClient::createBankAccount(int binBank, const QString& numAccBank, const QString& nameAccBank) {
    const QString digits = keepDigits(numAccBank);
    if (!m_isLoggedIn || !m_apiClient->session() || binBank <= 0 || digits.isEmpty()) return;
    if (hasBankAccount(binBank, digits)) {
        emit notice(L(QStringLiteral("Tài khoản ngân hàng này đã tồn tại."),
                      QStringLiteral("This bank account already exists.")));
        return;
    }
    QPointer<ZaloClient> guard(this);
    ++m_bankAccountsRequestsInFlight;
    emit bankDataChanged();
    m_apiClient->session()->createBankAccount(binBank, digits, nameAccBank.trimmed(),
        [guard](bool ok, const QJsonValue&, const QString& err, int code) {
            if (!guard) return;
            if (!ok) {
                guard->m_bankAccountsRequestsInFlight = qMax(0, guard->m_bankAccountsRequestsInFlight - 1);
                emit guard->bankDataChanged();
                guard->failNotice("Không thể thêm tài khoản: ", "Could not add account: ", err, code);
                return;
            }
            guard->refreshBankAccounts();
            guard->m_bankAccountsRequestsInFlight = qMax(0, guard->m_bankAccountsRequestsInFlight - 1);
            emit guard->bankDataChanged();
            emit guard->notice(guard->L(QStringLiteral("Đã thêm tài khoản ngân hàng"), QStringLiteral("Bank account added")));
        });
}

void ZaloClient::updateBankAccount(int accountId, int binBank, const QString& numAccBank, const QString& nameAccBank) {
    const QString digits = keepDigits(numAccBank);
    if (!m_isLoggedIn || !m_apiClient->session() || accountId <= 0 || binBank <= 0 || digits.isEmpty()) return;
    if (hasBankAccount(binBank, digits, accountId)) {
        emit notice(L(QStringLiteral("Tài khoản ngân hàng này đã tồn tại."),
                      QStringLiteral("This bank account already exists.")));
        return;
    }
    QPointer<ZaloClient> guard(this);
    m_apiClient->session()->updateBankAccount(accountId, binBank, digits, nameAccBank.trimmed(),
        [guard](bool ok, const QJsonValue&, const QString& err, int code) {
            if (!guard) return;
            if (!ok) {
                guard->failNotice("Không thể cập nhật tài khoản: ", "Could not update account: ", err, code);
                return;
            }
            guard->refreshBankAccounts();
            emit guard->notice(guard->L(QStringLiteral("Đã cập nhật tài khoản ngân hàng"), QStringLiteral("Bank account updated")));
        });
}

void ZaloClient::deleteBankAccount(int accountId, bool isDefault) {
    if (!m_isLoggedIn || !m_apiClient->session() || accountId <= 0) return;
    QPointer<ZaloClient> guard(this);
    m_apiClient->session()->deleteBankAccount(accountId, isDefault,
        [guard](bool ok, const QJsonValue&, const QString& err, int code) {
            if (!guard) return;
            if (!ok) {
                guard->failNotice("Không thể xóa tài khoản: ", "Could not delete account: ", err, code);
                return;
            }
            guard->refreshBankAccounts();
            emit guard->notice(guard->L(QStringLiteral("Đã xóa tài khoản ngân hàng"), QStringLiteral("Bank account deleted")));
        });
}

Zalos::Core::Views::PinDetailView* ZaloClient::pinDetailView(const QString& topicId) {
    if (!m_pinDetailView) m_pinDetailView = new Views::PinDetailView(this);
    m_pinDetailView->apply(m_pinBoard ? m_pinBoard->detail(topicId) : QVariantMap());
    return m_pinDetailView;
}

int ZaloClient::pinPreviewCount(const QString& topicId) const {
    return m_pinBoard ? static_cast<int>(m_pinBoard->previewUrls(topicId).size()) : 0;
}

QString ZaloClient::pinPreviewUrl(const QString& topicId) const {
    if (!m_pinBoard) return {};
    for (const QString& url : m_pinBoard->previewUrls(topicId)) {
        if (!isMediaBroken(url)) return url;
    }
    return {};
}

Zalos::Core::Views::ReactionDetailView* ZaloClient::reactionDetailView(const QString& msgId) {
    if (!m_reactionDetailView) m_reactionDetailView = new Views::ReactionDetailView(this);
    m_reactionDetailView->apply(msgId.isEmpty() ? QVariantMap() : reactionDetails(msgId));
    return m_reactionDetailView;
}

QString ZaloClient::primaryShortcutKey(const QString& command) const {
    return m_shortcuts ? m_shortcuts->keys(command).value(0) : QString();
}

void ZaloClient::markMediaBrokenLater(const QString& url) {
    QMetaObject::invokeMethod(this, [this, url] { markMediaBroken(url); }, Qt::QueuedConnection);
}

Zalos::Core::Views::ConversationMenuState* ZaloClient::menuStateOf(const QString& convId) {
    m_menuState->apply(m_conversationModel->menuState(convId));
    return m_menuState;
}

int ZaloClient::bankHintCount(const QString& text) const {
    return static_cast<int>(BankCatalog::findHints(text, m_bankDirectory->banks()).size());
}

void ZaloClient::sendBankCard(int binBank, const QString& numAccBank, const QString& nameAccBank) {
    if (!m_isLoggedIn || !m_apiClient->session() || m_currentConvId.isEmpty() || binBank <= 0 || keepDigits(numAccBank).isEmpty()) return;
    const QString convId = m_currentConvId;
    const bool isGroup = currentConversationIsGroup();
    const QString accNum = keepDigits(numAccBank);
    const QString accHolder = nameAccBank.trimmed().toUpper();
    const QString bankName = m_bankDirectory->shortName(binBank);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    Models::MessageItem local = newLocalOutgoingItem(now);
    local.messageType = QStringLiteral("bankcard");
    local.text = !bankName.isEmpty() ? QStringLiteral("%1 · %2").arg(bankName, accNum) : accNum;
    local.extra = {{"binBank", binBank},
                   {"bankName", bankName},
                   {"accountNumber", accNum},
                   {"accountHolder", accHolder},
                   {"desc", accHolder}};
    m_messageModel->mergeMessages(convId, {local});
    m_conversationModel->recordMessage(convId, local.text, QString(), now, false);
    const QString localId = local.id;
    const QString localCliMsgId = local.cliMsgId;
    QPointer<ZaloClient> self(this);
    m_apiClient->session()->sendBankCard(convId, isGroup, binBank, accNum, nameAccBank.trimmed(),
        [self, convId, localId, localCliMsgId, isGroup, binBank, bankName, accNum, accHolder](
            bool ok, const QJsonValue& data, const QString& err, int code) {
            if (!self) return;
            if (!ok) {
                self->m_messageModel->setStatus(convId, localId, QStringLiteral("failed"));
                self->failNotice("Gửi thẻ ngân hàng thất bại: ", "Failed to send bank card: ", err, code);
                return;
            }
            const QString serverId = idOf(data.toObject().value("msgId"));
            self->m_messageModel->setStatus(convId, localId, QStringLiteral("sent"));
            if (!serverId.isEmpty()) self->m_messageModel->confirmMessage(convId, localId, serverId);
            const QString savedId = !serverId.isEmpty() ? serverId : localId;
            if (self->cacheUsable()) {
                const Models::MessageItem confirmed = self->m_messageModel->message(convId, savedId);
                if (!confirmed.id.isEmpty()) {
                    const QJsonObject raw = embedBankCardInRaw(
                        self->rawMessage(savedId), savedId, localCliMsgId, convId, confirmed.ts,
                        binBank, bankName, accNum, accHolder);
                    self->m_rawMessages.insert(savedId, raw);
                    self->m_offlineStore->saveMessage(convId, confirmed, raw, isGroup);
                }
            }
            emit self->notice(self->L("Đã gửi thông tin tài khoản ngân hàng", "Bank card sent"));
        }, local.cliMsgId);
}

QString ZaloClient::lookupSavedBankHolder(int binBank, const QString& accNum) const {
    if (!m_bankAccountList || accNum.isEmpty()) return {};
    const QString targetDigits = keepDigits(accNum);
    if (targetDigits.isEmpty()) return {};
    if (binBank > 0) {
        for (int i = 0; i < m_bankAccountList->count(); ++i) {
            const auto* acc = m_bankAccountList->at(i);
            if (!acc) continue;
            if (acc->bin() == binBank && keepDigits(acc->numAccBank()) == targetDigits) {
                const QString holder = acc->nameAccBank().trimmed();
                if (!holder.isEmpty()) return holder;
            }
        }
        return {};
    }
    QString uniqueHolder;
    int matchCount = 0;
    for (int i = 0; i < m_bankAccountList->count(); ++i) {
        const auto* acc = m_bankAccountList->at(i);
        if (!acc || keepDigits(acc->numAccBank()) != targetDigits) continue;
        const QString holder = acc->nameAccBank().trimmed();
        if (holder.isEmpty()) continue;
        if (matchCount == 0) uniqueHolder = holder;
        ++matchCount;
        if (matchCount > 1) return {};
    }
    return matchCount == 1 ? uniqueHolder : QString();
}

void ZaloClient::backfillBankCardHolders() {
    if (!m_messageModel || !m_bankAccountList || m_bankAccountList->count() == 0) return;
    QStringList threads = m_residentThreads;
    if (!m_currentConvId.isEmpty() && !threads.contains(m_currentConvId)) threads.append(m_currentConvId);
    const bool persist = cacheUsable();
    bool batchStarted = false;
    for (const QString& convId : threads) {
        const QVector<Models::MessageItem> cards = m_messageModel->bankCardMessages(convId);
        for (const Models::MessageItem& item : cards) {
            if (!item.extra.value(QStringLiteral("accountHolder")).toString().isEmpty()) continue;
            const int bin = item.extra.value(QStringLiteral("binBank")).toInt();
            const QString accNum = item.extra.value(QStringLiteral("accountNumber")).toString();
            if (accNum.isEmpty()) continue;
            const QString holder = lookupSavedBankHolder(bin, accNum);
            if (holder.isEmpty()) continue;
            QVariantMap extra = item.extra;
            extra.insert(QStringLiteral("accountHolder"), holder);
            extra.insert(QStringLiteral("desc"), holder);
            m_messageModel->setMessageExtra(convId, item.id, QString(), extra);
            if (persist) {
                if (!batchStarted) {
                    m_offlineStore->beginBatch();
                    batchStarted = true;
                }
                const Models::MessageItem updated = m_messageModel->message(convId, item.id);
                if (!updated.id.isEmpty()) {
                    const QJsonObject patchedRaw = embedBankCardInRaw(
                        rawMessage(item.id), item.id, updated.cliMsgId, convId, updated.ts,
                        bin, updated.extra.value(QStringLiteral("bankName")).toString(), accNum, holder);
                    m_rawMessages.insert(item.id, patchedRaw);
                    m_offlineStore->saveMessage(convId, updated, patchedRaw, isGroupThread(convId));
                }
            }
        }
    }
    if (batchStarted) m_offlineStore->endBatch();
}

QString ZaloClient::bankShortNameForBin(int bin) {
    return BankCatalog::shortNameForBin(bin);
}

void ZaloClient::resolveZInstantBankCard(const QString& convId, const QString& msgId, const QString& dataUrl) {
    if (!m_isLoggedIn || convId.isEmpty() || msgId.isEmpty() || dataUrl.isEmpty()) return;
    const QUrl url = UrlPolicy::upgradeToHttps(QUrl(dataUrl.trimmed()));
    if (!UrlPolicy::isWebUrl(url) || url.scheme() != QLatin1String("https")) return;
    const QString key = convId + QLatin1Char(':') + msgId;
    if (m_bankCardFetching.contains(key)) return;
    m_bankCardFetching.insert(key);
    QPointer<ZaloClient> guard(this);
    fetchBytes(url.toString(), [guard, key, convId, msgId](const QByteArray& bytes, const QString& err) {
        if (!guard) return;
        guard->m_bankCardFetching.remove(key);
        if (!err.isEmpty() || bytes.isEmpty()) return;
        const QJsonDocument doc = QJsonDocument::fromJson(bytes);
        const QString textFallback = QString::fromUtf8(bytes);
        BankCardFields card = extractBankCardFields(
            doc.isNull() ? QJsonValue() : (doc.isObject() ? QJsonValue(doc.object()) : QJsonValue(doc.array())),
            textFallback);
        if (card.binBank <= 0 && card.accountNumber.isEmpty() && card.accountHolder.isEmpty()) return;
        if (card.binBank <= 0) {
            const BankCatalog::BankHint named = BankCatalog::bankInText(textFallback, guard->m_bankDirectory->banks());
            card.binBank = named.bin;
            if (card.bankName.isEmpty()) card.bankName = named.bankName;
        }
        QString bankName = card.bankName;
        if (bankName.isEmpty() && card.binBank > 0) bankName = bankShortNameForBin(card.binBank);
        if (card.accountHolder.isEmpty()) {
            card.accountHolder = guard->lookupSavedBankHolder(card.binBank, card.accountNumber);
        }
        QVariantMap extra;
        if (card.binBank > 0) extra.insert(QStringLiteral("binBank"), card.binBank);
        if (!bankName.isEmpty()) extra.insert(QStringLiteral("bankName"), bankName);
        if (!card.accountNumber.isEmpty()) extra.insert(QStringLiteral("accountNumber"), card.accountNumber);
        if (!card.accountHolder.isEmpty()) {
            extra.insert(QStringLiteral("accountHolder"), card.accountHolder);
            extra.insert(QStringLiteral("desc"), card.accountHolder);
        }
        QString displayText;
        if (!bankName.isEmpty() && !card.accountNumber.isEmpty()) {
            displayText = QStringLiteral("%1 · %2").arg(bankName, card.accountNumber);
        } else if (!card.accountNumber.isEmpty()) {
            displayText = card.accountNumber;
        }
        guard->m_bankCardResolved.insert(key);
        guard->m_messageModel->setMessageExtra(convId, msgId, displayText, extra);
        if (guard->cacheUsable()) {
            const Models::MessageItem updated = guard->m_messageModel->message(convId, msgId);
            if (!updated.id.isEmpty()) {
                const QJsonObject raw = embedBankCardInRaw(
                    guard->rawMessage(msgId), msgId, updated.cliMsgId, convId, updated.ts,
                    card.binBank, bankName, card.accountNumber, card.accountHolder);
                guard->m_rawMessages.insert(msgId, raw);
                guard->m_offlineStore->saveMessage(convId, updated, raw, guard->isGroupThread(convId));
            }
        }
    });
}

void ZaloClient::fetchConversationSharedMedia(const QString& convId) {
    if (!m_isLoggedIn || !m_apiClient->session() || convId.isEmpty()) return;
    const bool isSendToMe = (convId == myCloudId());
    QPointer<ZaloClient> guard(this);
    const quint64 gen = m_logoutGen;
    m_apiClient->session()->fetchMediaStorePreview(convId, isSendToMe, 50,
        [guard, convId, gen](bool ok, const QJsonValue& data, const QString&, int) {
            if (!guard || !ok || gen != guard->m_logoutGen) return;
            QJsonArray arr;
            if (data.isArray()) arr = data.toArray();
            else if (data.isObject()) {
                const QJsonObject obj = data.toObject();
                arr = obj.contains("items") ? obj.value("items").toArray() : obj.value("data").toArray();
            }
            QVariantList mediaList;
            QVariantList fileList;
            QVariantList linkList;
            for (const QJsonValue& v : arr) {
                const QJsonObject item = v.toObject();
                const QString rawType = item.value("type").toString();
                const QString msgId = idOf(item.value("global_msg_id").isUndefined() ? item.value("msgId") : item.value("global_msg_id"));
                const QString ownerId = idOf(item.value("owner_id").isUndefined() ? item.value("fromUid") : item.value("owner_id"));
                qint64 ts = item.value("created_time").toVariant().toLongLong();
                if (ts <= 0) ts = item.value("sendDttm").toVariant().toLongLong();
                ts = epochMs(ts);
                const QString sender = ownerId == guard->m_myUid ? guard->m_userName : guard->displayNameOf(ownerId);
                const QString srcUrl = UrlPolicy::sanitizeRemoteReference(
                    item.value("src_url").toString(item.value("href").toString(item.value("url").toString())));
                const QString thumb = UrlPolicy::sanitizeRemoteReference(
                    item.value("thumb_url").toString(item.value("thumb").toString(item.value("previewThumb").toString())));
                const QString title = item.value("file_name").toString(item.value("title").toString());
                const qint64 fileSize = item.value("file_size").toVariant().toLongLong();
                QVariantMap entry{{"msgId", msgId}, {"senderName", sender}, {"ts", ts}};
                if (rawType == QLatin1String("media") || rawType == QLatin1String("image")) {
                    const int subType = item.value("sub_type").toInt(item.value("subType").toInt(1));
                    const QString mediaUrl = srcUrl.isEmpty() ? thumb : srcUrl;
                    if (mediaUrl.isEmpty() && thumb.isEmpty()) continue;
                    entry["thumb"] = thumb.isEmpty() ? mediaUrl : thumb;
                    entry["url"] = mediaUrl;
                    entry["isVideo"] = (subType == 2);
                    mediaList.append(entry);
                } else if (rawType == QLatin1String("file")) {
                    if (srcUrl.isEmpty() && title.isEmpty()) continue;
                    entry["title"] = title.isEmpty() ? QStringLiteral("Tệp đính kèm") : title;
                    entry["url"] = srcUrl;
                    entry["fileSize"] = fileSize;
                    fileList.append(entry);
                } else if (rawType == QLatin1String("link")) {
                    if (srcUrl.isEmpty()) continue;
                    entry["title"] = title.isEmpty() ? srcUrl : title;
                    entry["url"] = srcUrl;
                    if (!thumb.isEmpty()) entry["thumb"] = thumb;
                    linkList.append(entry);
                }
            }
            QHash<QString, QVariantList> store;
            store.insert(QStringLiteral("media"), mediaList);
            store.insert(QStringLiteral("file"), fileList);
            store.insert(QStringLiteral("link"), linkList);
            guard->m_serverSharedMedia.insert(convId, store);
            emit guard->sharedMediaUpdated(convId);
        });
}

QVariantList ZaloClient::sharedItemsForConversation(const QString& convId, const QString& kind, int limit) {
    QVariantList out = (!convId.isEmpty() && convId == m_currentConvId && m_messageModel)
                           ? m_messageModel->sharedItems(kind, limit)
                           : QVariantList{};
    const QVariantList server = m_serverSharedMedia.value(convId).value(kind);
    if (server.isEmpty()) return out;

    QSet<QString> seenIds;
    QSet<QString> seenUrls;
    for (const QVariant& v : std::as_const(out)) {
        const QVariantMap m = v.toMap();
        const QString mid = m.value("msgId").toString();
        const QString u = m.value("url").toString();
        if (!mid.isEmpty()) seenIds.insert(mid);
        if (!u.isEmpty()) seenUrls.insert(u);
    }
    for (const QVariant& v : server) {
        if (out.size() >= limit) break;
        const QVariantMap m = v.toMap();
        const QString mid = m.value("msgId").toString();
        const QString u = m.value("url").toString();
        if ((!mid.isEmpty() && seenIds.contains(mid)) || (!u.isEmpty() && seenUrls.contains(u))) continue;
        if (!mid.isEmpty()) seenIds.insert(mid);
        if (!u.isEmpty()) seenUrls.insert(u);
        out.append(m);
    }
    std::stable_sort(out.begin(), out.end(), [](const QVariant& a, const QVariant& b) {
        return a.toMap().value("ts").toLongLong() > b.toMap().value("ts").toLongLong();
    });
    if (out.size() > limit) out.resize(limit);
    return out;
}

}
