#include "base/epoch_time.h"
#include "base/folder_message.h"
#include "base/image_failures.h"
#include "ai_stickers.h"
#include "message_copy_format.h"
#include "call/call_bridge.h"
#include "models/recent_search_model.h"
#include "models/cloud_items_model.h"
#include "models/message_search_model.h"
#include "base/text_fold.h"
#include "network/conversation_actions.h"
#include "network/presence.h"
#include "network/business_tools.h"
#include "network/hidden_chats.h"
#include "network/label_manager.h"
#include "network/pin_board.h"
#include "network/sticker_store.h"
#include "network/update_controller.h"
#include "base/url_policy.h"
#include "network/zalo_api_client.h"
#include "offline/data_transfer.h"
#include "offline/media_archive.h"
#include "platform/app_lock.h"
#include "platform/avatar_image_provider.h"
#include "platform/desktop_notifications.h"
#include "platform/language.h"
#include "platform/shortcut_map.h"
#include "platform/sound_engine.h"
#include "platform/ui_state.h"
#include "sync/mobile_history_sync.h"
#include "views/chat_pin_views.h"
#include "views/label_views.h"
#include "views/social_views.h"
#include <QClipboard>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QGuiApplication>
#include "base/file_name_policy.h"
#include "zalo_client_internal.h"
#include "file_transfers.h"
#include "friend_requests.h"
#include "reaction_board.h"
#include "app_preferences.h"
#include "base/background_job.h"
#include "base/app_settings.h"
#include "read_state.h"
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

bool ZaloClient::canSendFiles(const QStringList& fileUrls) {
    if (!m_isLoggedIn) {
        emit notice(L("Chưa kết nối nên chưa gửi được. Tin và tệp vẫn còn trong ô soạn.",
                      "Not connected, so nothing was sent. Your message and files are still in the message box."));
        return false;
    }
    for (const QString& fileUrl : fileUrls) {
        const QUrl url(fileUrl);
        const QFileInfo info(url.isLocalFile() ? url.toLocalFile() : fileUrl);
        if (info.isReadable() && (info.isFile() || (info.isDir() && info.isExecutable()))) continue;
        emit notice(L("Không đọc được tệp \"%1\" nên chưa gửi. Hãy bỏ tệp này rồi gửi lại.",
                      "Couldn't read \"%1\", so nothing was sent. Remove that file and send again.").arg(info.fileName()));
        return false;
    }
    return true;
}

void ZaloClient::sendPhotoAlbum(const QStringList& fileUrls) {
    QStringList photos;
    for (const QString& u : fileUrls) {
        const QFileInfo info(QUrl(u).isLocalFile() ? QUrl(u).toLocalFile() : u);
        const QString ext = info.isDir() ? QString() : info.suffix().toLower();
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

void ZaloClient::sendFileToWithAlbum(const QString& convId, bool isGroup, const QString& fileUrlOrPath, const QString& caption,
                                     const QJsonObject& album, const QJsonArray& mentions) {
    if (convId.isEmpty() || !m_isLoggedIn) return;
    const QUrl url(fileUrlOrPath);
    const QString path = url.isLocalFile() ? url.toLocalFile() : fileUrlOrPath;
    const QFileInfo info(path);
    if (info.isDir()) {
        sendFolderTo(convId, isGroup, path);
        return;
    }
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
    Models::MessageItem local = newLocalOutgoingItem(convId, now);
    local.setMessageType(Zalos::Core::FileNamePolicy::localAttachmentType(ext));
    const QString localMediaUrl = (isImage || isVideo) ? QUrl::fromLocalFile(path).toString() : QString();
    local.setMediaUrl(localMediaUrl);
    if (isGif) local.insertExtra(QStringLiteral("animatedUrl"), localMediaUrl);
    if (!album.isEmpty()) local.insertExtra(QStringLiteral("groupLayoutId"), album.value("groupLayoutId").toString());
    local.text = isImage ? caption.trimmed() : info.fileName();
    QJsonObject extras = album;
    if (isGroup && isImage && !isGif && !mentions.isEmpty()) {
        QJsonArray wire;
        for (const QJsonValue& v : mentions) {
            QJsonObject mention = v.toObject();
            const QString uid = mention.value("uid").toString();
            local.mutableMentions().append({uid, mention.value("pos").toInt(), mention.value("len").toInt()});
            mention.insert("type", uid == QLatin1String("-1") ? 1 : 0);
            wire.append(mention);
        }
        extras.insert("mentionInfo", QString::fromUtf8(QJsonDocument(wire).toJson(QJsonDocument::Compact)));
    }
    m_messageModel->mergeMessages(convId, {local});
    const Models::ConversationItem before = m_conversationModel->conversation(convId);
    m_conversationModel->recordMessage(convId, isImage ? L("[Hình ảnh]", "[Photo]") : (isVideo ? L("[Video] ", "[Video] ") + info.fileName() : L("[Tệp] ", "[File] ") + info.fileName()),
                                       L("Bạn: ", "You: "), local.ts, false);

    const QString localId = local.id;
    const QString cliMsgId = local.cliMsgId;
    const qint64 ttl = m_conversationActions->conversationAutoDelete(convId);
    if (!isGif) m_files->beginUpload(localId, [this, cliMsgId]() { m_apiClient->session()->cancelUpload(cliMsgId); });
    m_apiClient->session()->sendAttachment(convId, isGroup, path, isImage ? caption.trimmed() : QString(),
        [this, convId, localId, before, ts = local.ts](bool ok, const QJsonValue& data, const QString& error, int code) {
            settleAttachment(convId, localId, before, ts, ok, data, error, code);
        }, cliMsgId, ttl, extras, [this, localId](double ratio) { m_files->setUploadProgress(localId, ratio); });
}

void ZaloClient::settleAttachment(const QString& convId, const QString& localId, const Models::ConversationItem& before, qint64 ts,
                                  bool ok, const QJsonValue& data, const QString& error, int code) {
    const bool folder = m_messageModel->message(convId, localId).extra().contains(FolderMessage::kFilesKey);
    m_files->endUpload(localId);
    if (!ok && error == ZaloSession::kUploadCancelled) {
        m_messageModel->removeMessage(convId, localId);
        if (m_conversationModel->lastTsOf(convId) == ts)
            m_conversationModel->recordMessage(convId, before.lastMessage, before.senderPrefix, ts, false);
        emit notice(folder ? L("Đã hủy gửi thư mục", "Sending cancelled") : L("Đã hủy gửi tệp", "Sending cancelled"));
        return;
    }
    if (!ok) {
        m_messageModel->setStatus(convId, localId, QStringLiteral("failed"));
        QString reason = friendlyError(error, code);
        if (code == -2) reason = L("tệp quá lớn", "the file is too large");
        else if (code == -3) reason = L("định dạng tệp bị Zalo chặn", "Zalo blocks this file type");
        emit notice((folder ? L("Không gửi được thư mục: ", "Couldn't send the folder: ")
                            : L("Không gửi được tệp: ", "Couldn't send the file: ")) + reason);
        return;
    }
    const QString serverId = idOf(data.toObject().value("msgId"));
    const QString cdnUrl = data.toObject().value("cdnUrl").toString();
    if (!cdnUrl.isEmpty()) m_messageModel->setMedia(convId, localId, cdnUrl);
    m_messageModel->setStatus(convId, localId, QStringLiteral("sent"));
    if (!serverId.isEmpty()) m_messageModel->confirmMessage(convId, localId, serverId);
}

void ZaloClient::sendStickerItem(qint64 stickerId, qint64 cateId, int type) {
    QVariantMap sticker = m_stickerStore->info(QString::number(stickerId));
    sticker.insert(QStringLiteral("id"), QString::number(stickerId));
    sticker.insert(QStringLiteral("cateId"), cateId);
    sticker.insert(QStringLiteral("type"), type);
    postSticker(sticker);
}

void ZaloClient::postSticker(const QVariantMap& sticker) {
    if (m_currentConvId.isEmpty() || !m_isLoggedIn) return;
    const QString convId = m_currentConvId;
    const bool isGroup = currentConversationIsGroup();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    Models::MessageItem local = newLocalOutgoingItem(convId, now);
    const QString cliMsgId = local.cliMsgId;
    local.setMessageType(Models::MessageType::Sticker);
    local.text = L("[Sticker]", "[Sticker]");
    local.setMediaUrl(sticker.value(QStringLiteral("url")).toString());
    local.insertExtra(QStringLiteral("sticker"), sticker);
    m_messageModel->mergeMessages(convId, {local});
    m_conversationModel->recordMessage(convId, L("[Sticker]", "[Sticker]"), L("Bạn: ", "You: "), local.ts, false);

    const QString localId = local.id;
    const qint64 ttl = m_conversationActions->conversationAutoDelete(convId);
    const auto done = [this, convId, localId](bool ok, const QJsonValue& data, const QString& error, int code) {
        if (ok) {
            m_messageModel->setStatus(convId, localId, QStringLiteral("sent"));
            const QString serverId = idOf(data.toObject().value("msgId"));
            if (!serverId.isEmpty()) m_messageModel->confirmMessage(convId, localId, serverId);
        } else {
            m_messageModel->setStatus(convId, localId, QStringLiteral("failed"));
            failNotice("Không gửi được sticker: ", "Couldn't send the sticker: ", error, code);
        }
    };
    if (AiStickers::isAiSticker(sticker)) {
        m_apiClient->session()->sendAiSticker(convId, isGroup, sticker, done, cliMsgId, ttl);
        return;
    }
    m_apiClient->session()->sendSticker(convId, isGroup, sticker.value(QStringLiteral("id")).toLongLong(),
                                        sticker.value(QStringLiteral("cateId")).toLongLong(),
                                        sticker.value(QStringLiteral("type")).toInt(), done, cliMsgId, ttl);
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

bool ZaloClient::isMediaTooLarge(const QString& url) const {
    return !url.isEmpty() && ImageFailures::isTooLarge(url);
}

void ZaloClient::noteMediaFailure(const QString& url) {
    if (isMediaTooLarge(url)) emit mediaTooLargeChanged(url);
}

bool ZaloClient::isImageFailureTransient(const QString& url) const {
    return !url.isEmpty() && ImageFailures::isTransient(url);
}

QString ZaloClient::messageSnippet(const QString& convId, const QString& msgId) const {
    const Models::MessageItem item = m_messageModel->message(convId, msgId);
    if (!item.id.isEmpty()) return leftWhole(item.text.simplified(), 80);
    return m_offlineStore ? leftWhole(m_offlineStore->messageText(msgId).simplified(), 80) : QString();
}

void ZaloClient::showReactionNotification(const QString& convId, const QString& msgId, const QString& uid,
                                          const QString& icon) {
    if (!m_settings->notifyReactions() || convId.isEmpty() || m_conversationActions->isThreadMuted(convId) || m_hiddenChats->contains(convId)) return;
    const auto* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance());
    const bool focused = app && app->focusWindow();
    const bool activeHere = focused && convId == m_currentConvId;
    if (activeHere) return;
    const bool callRinging = m_calls
        && (m_calls->phase() == QLatin1String("incoming") || m_calls->phase() == QLatin1String("outgoing"));
    if (m_settings->notifySound() && !callRinging
        && m_reactionSounds.pass(convId + QLatin1Char(':') + msgId + QLatin1Char(':') + uid, QDeadlineTimer::current().deadline())) {
        m_sound->play("notification", m_settings->selectedNotiSound());
    }
    const bool hide = m_settings->antiPeeking() || m_appLock->locked();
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

bool ZaloClient::isServerMessageId(const QString& msgId) {
    return Models::MessageModel::isServerId(msgId);
}

void ZaloClient::applyOwnRecall(const QString& convId, const QString& msgId, const QString& placeholder) {
    m_messageModel->markRecalled(convId, msgId, placeholder);
    forgetRecalledContent(msgId);
    persistMessage(convId, msgId);
    if (m_offlineStore && cacheUsable()) m_offlineStore->recordRecall(convId, msgId, QStringLiteral("undo"), m_myUid, placeholder, 0);
    if (m_mediaArchive) m_mediaArchive->removeForMessage(convId, msgId);
}

void ZaloClient::dropRemovedMessage(const QString& convId, const QString& msgId, bool forEveryone) {
    m_messageModel->removeMessage(convId, msgId);
    if (m_cloudItems) m_cloudItems->dropItems({msgId});
    m_rawMessages.remove(msgId);
    m_messageThread.remove(msgId);
    if (!forEveryone) m_reactionBoard->forget(msgId);
    if (m_offlineStore) m_offlineStore->deleteMessage(msgId);
    if (m_mediaArchive) m_mediaArchive->removeForMessage(convId, msgId);
    revalidateReplyTarget();
    if (!forEveryone) m_reactionBoard->refreshUnread();
}

bool ZaloClient::canModerateCurrent() const {
    if (!currentConversationIsGroup()) return false;
    const QString role = myGroupRole(m_currentConvId);
    return role == QLatin1String("owner") || role == QLatin1String("admin");
}

QString ZaloClient::copyMessages(const QStringList& msgIds) {
    const QSet<QString> wanted(msgIds.cbegin(), msgIds.cend());
    const QString convId = m_currentConvId;
    QStringList lines;
    for (const auto& m : m_messageModel->threadOf(convId)) {
        if (!wanted.contains(m.id) || !(Models::MessageModel::actionsFor(m) & Models::MessageModel::ActionCopy)) continue;
        const QString text = m.text.trimmed();
        if (text.isEmpty()) continue;
        lines << messageCopyLine(m.ts, m.senderName, text);
    }
    const QString joined = lines.join(QLatin1Char('\n'));
    if (!joined.isEmpty()) copyText(joined);
    return joined;
}

void ZaloClient::openForwardModalMulti(const QStringList& msgIds) {
    const QSet<QString> wanted(msgIds.cbegin(), msgIds.cend());
    QStringList ordered;
    int skipped = 0;
    for (const auto& m : m_messageModel->threadOf(m_currentConvId)) {
        if (!wanted.contains(m.id)) continue;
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

void ZaloClient::openForwardAlbum(const QString& msgId, const QString& previewText) {
    const QStringList ids = m_messageModel->albumIds(msgId);
    int forwardable = 0;
    for (const QString& id : ids) {
        if (m_messageModel->getMessageById(id).value("actions").toInt() & Models::MessageModel::ActionForward) ++forwardable;
    }
    if (forwardable < 2) {
        openForwardModal(msgId, previewText);
        return;
    }
    openForwardModalMulti(ids);
}

void ZaloClient::sendForwardRequest(const QString& target, const Platform::ForwardRequest& request) {
    if (request.mode == QLatin1String("card")) sendContactCard(target, request.cardUid, QString());
    else if (!request.filePath.isEmpty()) sendFileToConversation(target, request.filePath);
    else if (request.mode == QLatin1String("messages")) forwardMessageIdsTo(target, request.sourceMsgIds);
    else if (request.mode == QLatin1String("share")) shareMessage(target, request.sourceMsgId);
    else forwardMessage(target, request.sourceMsgId);
}

bool ZaloClient::canSendFiles() {
    if (!m_isLoggedIn) emit notice(L("Đang ngoại tuyến nên chưa gửi được tệp. Hãy gửi lại khi đã kết nối.",
                                     "You're offline, so the file wasn't sent. Try again when you're connected."));
    return m_isLoggedIn;
}

void ZaloClient::sendForwardToMany(const QStringList& targets) {
    if (targets.isEmpty()) return;
    const Platform::ForwardRequest request = m_ui->forwardRequest();
    if (!request.filePath.isEmpty() && !canSendFiles()) return;
    m_ui->closeForwardModal();
    auto queue = std::make_shared<QStringList>(targets);
    auto step = std::make_shared<std::function<void()>>();
    const std::weak_ptr<std::function<void()>> weakStep = step;
    QPointer<ZaloClient> guard(this);
    *step = [guard, queue, weakStep, request]() {
        if (!guard || queue->isEmpty()) return;
        guard->sendForwardRequest(queue->takeFirst(), request);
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
    const std::weak_ptr<std::function<void()>> weakStep = step;
    *step = [guard, ids, targetThreadId, index, succeeded, weakStep]() {
        if (!guard) return;
        if (*index >= ids.size()) {
            emit guard->forwardResult(targetThreadId, *succeeded > 0);
            return;
        }
        const QString id = ids.at((*index)++);
        guard->sendForward(targetThreadId, id, false, [guard, weakStep, succeeded](bool ok) {
            if (ok) ++*succeeded;
            if (!guard) return;
            if (const auto next = weakStep.lock()) QTimer::singleShot(150, guard, [next]() { (*next)(); });
        });
    };
    (*step)();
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
    m_files->download(url, path, FileTransfers::Origin::Internal, [this, send](const QString& error) {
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
                const QStringList terms = foldTerms(query);
                for (const auto& m : loaded) {
                    if (m.isRecalled || m.id.isEmpty() || seen.contains(m.id)) continue;
                    if (!containsAllTerms(foldForSearch(m.text), terms)) continue;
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

void ZaloClient::startSearch(const QString& text) {
    setCurrentNavigationTab(QStringLiteral("messages"));
    emit m_ui->searchRequested(text);
}

void ZaloClient::openRecentSearch(const QString& id) {
    const QList<Models::RecentSearchModel::Row> rows = m_recentSearches->rows();
    const auto hit = std::ranges::find(rows, id, &Models::RecentSearchModel::Row::id);
    if (hit == rows.cend()) return;
    m_recentSearches->touch(id);
    if (hit->convId.isEmpty()) startSearch(hit->convName);
    else openSearchResult(hit->convId, hit->convName, hit->avatar, hit->isGroup);
}

void ZaloClient::openMessageFromSearch(const QString& convId, const QString& msgId) {
    if (convId.isEmpty()) return;
    if (convId != m_currentConvId) {
        const Models::ConversationItem conv = m_conversationModel->conversation(convId);
        selectConversation(convId, conv.name, conv.avatarUrl);
    }
    mergeCachedThreadAsync(convId, [this, convId, msgId]() {
        if (m_currentConvId != convId) return;
        revealMessageAsync(msgId, [this, msgId](RevealResult result) {
            if (result == RevealResult::Shown) emit revealRequested(msgId);
            else if (result == RevealResult::TooFar) emit notice(revealTooFarText());
            else emit notice(L("Không mở được tin nhắn này trong lịch sử đã lưu", "Couldn't open this message in the stored history"));
        });
    });
}

void ZaloClient::markMediaBroken(const QString& url) {
    if (url.isEmpty() || m_brokenMedia.contains(url)) return;
    m_brokenMedia.insert(url);
    ++m_brokenMediaRevision;
    emit brokenMediaChanged();
}

void ZaloClient::retryFailedImages() {
    ++m_imageRetryRevision;
    emit imageRetryRequested();
    emit ImageRetry::instance()->requested();
}

void ZaloClient::retryMedia(const QString& url) {
    if (!m_brokenMedia.remove(url)) return;
    ++m_brokenMediaRevision;
    emit brokenMediaChanged();
}

void ZaloClient::copyText(const QString& text) {
    if (auto* clipboard = QGuiApplication::clipboard()) clipboard->setText(text);
}

void ZaloClient::handleDeliveredReceipt(const QString& threadId, const QString& msgId, bool isGroup) {
    Q_UNUSED(isGroup);
    if (threadId.isEmpty() || msgId.isEmpty()) return;
    m_messageModel->markDeliveredUpTo(threadId, msgId);
}

void ZaloClient::handleSeen(const QString& threadId, const QString& msgId, const QString& userId, bool isGroup) {
    if (userId == m_myUid && (!isGroup || threadId.isEmpty() || msgId.isEmpty())) return;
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
    m_readState->sendSeen(convId, isGroup, m_messageModel->threadOf(convId), m_rawMessages);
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

void ZaloClient::hideConversation(const QString& id, bool hide) {
    m_hiddenChats->setHidden(id, isGroupThread(id), hide, m_currentConvId,
                             m_isLoggedIn && !(hide && m_officialIds.contains(id)));
}

void ZaloClient::showFriendRequestNotification(const QString& uid, const QString& name, const QString& avatar, const QString& message) {
    if (!m_isLoggedIn || !m_settings->notifyFriendRequests()) return;

    const auto* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance());
    const bool focused = app && app->focusWindow();
    const bool callRinging = m_calls
        && (m_calls->phase() == QLatin1String("incoming") || m_calls->phase() == QLatin1String("outgoing"));
    if (m_settings->notifySound() && !focused && !callRinging && m_sound) {
        m_sound->play("notification", m_settings->selectedNotiSound());
    }

    const bool hide = m_settings->antiPeeking() || (m_appLock && m_appLock->locked());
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
    m_friendRequests->markSeen();
    m_friendRequests->refresh();
    emit friendRequestsOpened();
}

bool ZaloClient::isOfficialOrSystemAccount(const QString& id, const QString& name) const {
    if (id.isEmpty() || id.startsWith('g')) return false;
    if (m_officialIds.contains(id)) return true;
    const QString key = foldForSearch(name.isEmpty() ? displayNameOf(id) : name).simplified();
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
    if (m_officialCacheConvId == m_currentConvId && m_officialCacheName == name
        && m_officialCacheKnown == m_officialIds.contains(m_currentConvId)
        && m_officialCacheFriend == m_friendIds.contains(m_currentConvId)) {
        return m_officialCacheResult;
    }
    const bool result = isOfficialOrSystemAccount(m_currentConvId, name);
    m_officialCacheConvId = m_currentConvId;
    m_officialCacheName = name;
    m_officialCacheKnown = m_officialIds.contains(m_currentConvId);
    m_officialCacheFriend = m_friendIds.contains(m_currentConvId);
    m_officialCacheResult = result;
    return result;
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
    return m_presence->isOnline(m_currentConvId);
}

bool ZaloClient::currentConversationIsTyping() const {
    if (m_currentConvId.isEmpty() || currentConversationIsCloud()) return false;
    return m_presence->isTyping(m_currentConvId);
}

QString ZaloClient::currentConversationStatus() const {
    if (m_currentConvId.isEmpty() || currentConversationIsCloud()) return {};
    if (m_presence->isTyping(m_currentConvId)) return m_presence->typingText(m_currentConvId);
    if (currentConversationIsGroup()) {
        const int members = currentConversationMemberCount();
        return members > 0 ? QString::number(members) + L(" thành viên", " members") : QString();
    }
    if (currentConversationIsOfficial()) return L("Tài khoản chính thức", "Official account");
    if (m_inactiveIds.contains(m_currentConvId)) return L("Tài khoản đã ngừng hoạt động", "Account no longer active");
    if (m_presence->isOnline(m_currentConvId)) return L("Đang hoạt động", "Active now");
    return m_presence->lastOnlineText();
}

bool ZaloClient::currentConversationHasPresence() const {
    if (m_currentConvId.isEmpty() || currentConversationIsGroup() || currentConversationIsCloud()) return false;
    if (currentConversationIsOfficial() || m_inactiveIds.contains(m_currentConvId)) return false;
    return !m_presence->lastOnlineHidden();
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
        Platform::Language::instance().setEnglish(lang == QLatin1String("en"));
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

void ZaloClient::reportAbuse(const QString& threadId, bool isGroup, int reason, const QString& content) {
    if (!m_isLoggedIn || !m_apiClient->session() || threadId.isEmpty()) return;
    m_apiClient->session()->sendReport(threadId, isGroup, reason, content,
        [this](bool ok, const QJsonValue&, const QString& err, int code) {
            if (failNoticeIf(ok, "Gửi báo cáo thất bại: ", "Report failed: ", err, code)) return;
            emit notice(L("Đã gửi báo cáo vi phạm", "Abuse report submitted"));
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

QString ZaloClient::primaryShortcutKey(const QString& command) const {
    return m_shortcuts ? m_shortcuts->keys(command).value(0) : QString();
}

void ZaloClient::markMediaBrokenLater(const QString& url) {
    QMetaObject::invokeMethod(this, [this, url] { markMediaBroken(url); }, Qt::QueuedConnection);
}

}
