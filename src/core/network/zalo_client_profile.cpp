#include "zalo_client_internal.h"
#include "blocked_users.h"
#include "file_transfers.h"
#include "media_saver.h"
#include "reaction_board.h"
#include "user_profile.h"
#include "app_preferences.h"
#include "call/call_bridge.h"
#include "fs/file_utils.h"
#include "media/media_utils.h"
#include "base/text_fold.h"
#include "base/file_name_policy.h"
#include "network/hidden_chats.h"
#include "network/pin_board.h"
#include "base/url_policy.h"
#include "network/zalo_api_client.h"
#include "offline/media_archive.h"
#include "platform/app_lock.h"
#include "platform/desktop_notifications.h"
#include "platform/screenshot_service.h"
#include "platform/storage_manager.h"
#include "platform/system_tray.h"
#include "platform/ui_state.h"
#include "sync/mobile_history_sync.h"
#include "views/bank_views.h"
#include <QHostInfo>
#include <QMimeData>
#include "guarded_network_access_manager.h"
#include "base/app_settings.h"
#include "platform/print_portal.h"
#include "platform/qr_image_provider.h"
#include "core/base/memory_tuning.h"

#include <QClipboard>
#include <QCollator>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QImage>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QStandardPaths>
#include <QThreadPool>
#include <algorithm>
#include <cmath>

namespace Zalos::Core::Network {

using namespace Detail;

void ZaloClient::openSettings(const QString& initialTab) {
    loadServerSettings();
    m_ui->showSettings(initialTab);
}

bool ZaloClient::isOfficialAccountForTesting(const QJsonObject& user) { return isOfficialAccount(user); }

bool ZaloClient::currentConversationBlocked() const {
    return !m_currentConvId.isEmpty() && !isGroupThread(m_currentConvId) && m_blockList->contains(m_currentConvId);
}

void ZaloClient::noteAccountFlags(const QString& uid, const QJsonObject& profile) {
    if (uid.isEmpty() || uid.startsWith('g')) return;
    if (isOfficialAccount(profile)) m_officialIds.insert(uid);
    else if (profile.contains("type") || profile.contains("oaInfo") || profile.contains("bizPkg")) m_officialIds.remove(uid);
    bool changed = false;
    if (const QJsonValue status = profile.value("accountStatus"); !status.isUndefined() && !status.isNull()) {
        const bool inactive = status.toVariant().toInt() != 0;
        changed |= inactive ? !m_inactiveIds.contains(uid) : m_inactiveIds.contains(uid);
        if (inactive) m_inactiveIds.insert(uid);
        else m_inactiveIds.remove(uid);
    }
    if (const QJsonValue blocked = profile.value("isBlocked"); !blocked.isUndefined() && !blocked.isNull()) {
        const bool on = blocked.toVariant().toInt() == 1 || blocked.toBool();
        changed |= m_blockList->note(uid, on);
    }
    if (changed && uid == m_currentConvId) {
        emit composerStateChanged();
        emit conversationStatusChanged();
    }
}

QString ZaloClient::listAvatarOf(const QString& threadId) const {
    return isGroupThread(threadId) ? m_groups.value(threadId).avatar : avatarOf(threadId);
}

bool ZaloClient::knowsFullAvatar(const QString& threadId) const {
    const auto it = m_fullAvatars.constFind(threadId);
    return it != m_fullAvatars.cend() && (it->thumb.isEmpty() || it->thumb == listAvatarOf(threadId));
}

QString ZaloClient::fullAvatarOf(const QString& userId) const {
    return knowsFullAvatar(userId) ? m_fullAvatars.value(userId).url : QString();
}

void ZaloClient::rememberFullAvatar(const QString& threadId, const QString& url, const QString& thumb) {
    m_fullAvatars.insert(threadId, {UrlPolicy::sanitizeRemoteReference(url.trimmed()), thumb});
    emit fullAvatarChanged(threadId);
}

void ZaloClient::requestFullAvatar(const QString& userId) {
    if (userId.isEmpty() || userId == myCloudId() || !m_isLoggedIn || !m_apiClient || !m_apiClient->session()) return;
    if (knowsFullAvatar(userId) || m_fullAvatarPending.contains(userId)) return;
    if (isGroupThread(userId)) {
        requestFullGroupAvatar(userId);
        return;
    }
    m_fullAvatarPending.insert(userId);
    const quint64 gen = m_logoutGen;
    const QString thumb = listAvatarOf(userId);
    m_apiClient->session()->fetchFullAvatar(userId, [this, userId, thumb, gen](bool ok, const QJsonValue& data, const QString&, int) {
        if (gen != m_logoutGen) return;
        m_fullAvatarPending.remove(userId);
        if (!ok) return;
        const QJsonObject obj = data.toObject();
        QString url = obj.value(QLatin1String("full_avatar")).toString().trimmed();
        if (url.isEmpty()) url = obj.value(QLatin1String("avatar")).toString().trimmed();
        if (UrlPolicy::sanitizeRemoteReference(url).isEmpty()) return;
        rememberFullAvatar(userId, url, thumb);
        emit currentConversationBackgroundChanged();
        emit callBackgroundAvatarChanged();
    });
}

void ZaloClient::requestFullGroupAvatar(const QString& groupId) {
    if (listAvatarOf(groupId).isEmpty()) return;
    m_fullAvatarPending.insert(groupId);
    const quint64 gen = m_logoutGen;
    m_apiClient->session()->fetchGroupInfo({groupId}, [this, groupId, gen](bool ok, const QJsonValue& data, const QString&, int) {
        if (gen != m_logoutGen) return;
        m_fullAvatarPending.remove(groupId);
        if (ok) applyGroupInfo(data.toObject().value("gridInfoMap").toObject());
    });
}

void ZaloClient::requestUserCover(const QString& userId) {
    if (userId.isEmpty() || userId == myCloudId() || !m_isLoggedIn || !m_apiClient || !m_apiClient->session()) return;
    if (m_userCovers.contains(userId) || m_userCoverPending.contains(userId)) return;
    m_userCoverPending.insert(userId);
    const quint64 gen = m_logoutGen;
    m_apiClient->session()->fetchUserInfo({userId}, [this, userId, gen](bool ok, const QJsonValue& data, const QString&, int) {
        if (gen != m_logoutGen) return;
        m_userCoverPending.remove(userId);
        if (!ok) return;
        const QJsonObject changed = data.toObject().value("changed_profiles").toObject();
        QJsonObject p = changed.value(userId).toObject();
        if (p.isEmpty()) p = changed.value(userId + "_0").toObject();
        const QString cover = UserProfile::backgroundOf(p);
        m_userCovers.insert(userId, cover);
        emit userCoverChanged(userId);
    });
}

void ZaloClient::viewProfile(const QString& userId) {
    if (!userId.isEmpty() && userId == myCloudId()) {
        m_ui->setShowMyDocsProfileModal(true);
        return;
    }
    m_profile->show(userId);
}

Views::QrCodeView* ZaloClient::myQr() {
    if (!m_myQr) {
        m_myQr = new Views::QrCodeView(this);
        m_myQr->setBrandStyle();
    }
    return m_myQr;
}

void ZaloClient::loadMyQr() {
    if (!m_isLoggedIn || m_myUid.isEmpty()) return;
    myQr();
    QPointer<ZaloClient> self(this);
    m_apiClient->session()->fetchUserQr({m_myUid}, [self](bool ok, const QJsonValue& data, const QString&, int) {
        if (!self || !self->m_myQr) return;
        const QString value = ok ? data.toObject().value(self->m_myUid).toString() : QString();
        if (value.startsWith(QLatin1String("http://")) || value.startsWith(QLatin1String("https://"))) {
            self->fetchMyQrImage(value);
        } else {
            self->m_myQr->setText(value);
        }
    });
}

void ZaloClient::fetchMyQrImage(const QString& url) {
    constexpr qint64 kMaxQrBytes = 2LL * 1024 * 1024;
    QPointer<ZaloClient> self(this);
    const auto fail = [self]() {
        if (self) emit self->notice(self->L("Không tải được mã QR", "Couldn't load the QR code"));
    };
    const QUrl target = UrlPolicy::upgradeToHttps(QUrl(url));
    if (!UrlPolicy::isWebUrl(target)) {
        fail();
        return;
    }
    if (!m_linkNet) m_linkNet = new SafeNetworkAccessManager(this);
    startGuardedGet(
        [self](const QUrl& next) -> QNetworkReply* {
            if (!self || !self->m_linkNet) return nullptr;
            QNetworkRequest request(next);
            request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
            request.setTransferTimeout(10000);
            return self->m_linkNet->get(request);
        },
        target, 0,
        [self, fail, kMaxQrBytes](QNetworkReply* reply) {
            connect(reply, &QNetworkReply::readyRead, reply, [reply, kMaxQrBytes]() {
                if (reply->bytesAvailable() > kMaxQrBytes) reply->abort();
            });
            connect(reply, &QNetworkReply::finished, reply, [self, fail, reply, kMaxQrBytes]() {
                reply->deleteLater();
                if (!self || !self->m_myQr) return;
                const QByteArray bytes = reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
                QImage image;
                if (!bytes.isEmpty() && bytes.size() <= kMaxQrBytes && Media::MediaUtils::isAllowedImageBytes(bytes))
                    image.loadFromData(bytes);
                if (image.isNull()) fail();
                else self->m_myQr->setImage(image);
            });
        },
        [fail](const QString&, QNetworkReply::NetworkError) { fail(); });
}

QImage ZaloClient::myQrImage() {
    const QString url = myQr()->imageUrl();
    if (url.isEmpty()) return {};
    Platform::QrImageProvider provider;
    QSize size;
    return provider.requestImage(url.mid(QStringLiteral("image://qr/").size()), &size, QSize(1024, 1024));
}

bool ZaloClient::saveMyQrPng() {
    const QImage image = myQrImage();
    if (image.isNull()) {
        emit notice(L("Chưa có mã QR để tải về", "No QR code to save yet"));
        return false;
    }
    const QString path = Fs::FileUtils::uniqueFilePath(m_files->directory(), QStringLiteral("zalo-qr.png"));
    if (!image.save(path, "PNG")) {
        emit notice(L("Không lưu được mã QR", "Couldn't save the QR code"));
        return false;
    }
    emit notice(L("Đã lưu mã QR vào thư mục tải về", "QR code saved to the downloads folder"));
    return true;
}

bool ZaloClient::shareMyQr() {
    const QImage image = myQrImage();
    if (image.isNull()) {
        emit notice(L("Chưa có mã QR để chia sẻ", "No QR code to share yet"));
        return false;
    }
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/qr");
    if (!QDir().mkpath(dir)) return false;
    const QString path = dir + QStringLiteral("/zalo-qr.png");
    if (!image.save(path, "PNG")) {
        emit notice(L("Không chuẩn bị được mã QR để chia sẻ", "Couldn't prepare the QR code to share"));
        return false;
    }
    m_ui->openForward({QStringLiteral("qrImage"), {}, {}, L("Chia sẻ mã QR", "Share QR code"), {}, path});
    return true;
}

bool ZaloClient::copyMyQrImage() {
    const QImage image = myQrImage();
    if (image.isNull()) {
        emit notice(L("Chưa có mã QR để sao chép", "No QR code to copy yet"));
        return false;
    }
    QGuiApplication::clipboard()->setImage(image);
    emit notice(L("Đã sao chép ảnh mã QR", "QR image copied"));
    return true;
}

void ZaloClient::removeFriend(const QString& userId) {
    if (userId.isEmpty() || userId == m_myUid) return;
    if (!m_isLoggedIn || !m_apiClient->session()) {
        failNotice("Không thể xóa bạn bè: ", "Failed to remove friend: ", QStringLiteral("not_logged_in"));
        return;
    }
    m_apiClient->session()->removeFriend(userId, [this, userId](bool ok, const QJsonValue&, const QString& err, int code) {
        if (!m_isLoggedIn) return;
        if (failNoticeIf(ok, "Không thể xóa bạn bè: ", "Failed to remove friend: ", err, code)) return;
        m_friendIds.remove(userId);
        persistProfile(userId, false);
        rebuildContacts();
        m_profile->setFriend(userId, false);
        emit notice(L("Đã xóa khỏi danh sách bạn bè", "Removed from friends list"));
    });
}

void ZaloClient::openShareCard(const QString& userId, const QString& name) {
    if (userId.isEmpty()) return;
    m_ui->openForward({QStringLiteral("card"), {}, {}, name.isEmpty() ? displayNameOf(userId) : name, userId});
}

void ZaloClient::openSendCardPicker() {
    if (m_currentConvId.isEmpty()) return;
    m_ui->openForward({QStringLiteral("pickContact"), {}, {}, L("Gửi danh thiếp tới ", "Send a contact card to ") + m_currentConvName, {}});
}

QVariantList ZaloClient::friendsForCard(const QString& query, const QString& excludeGroupId) const {
    const QStringList terms = foldTerms(query.trimmed());
    QSet<QString> exclude;
    if (const auto roster = m_groupRosters.constFind(excludeGroupId); !excludeGroupId.isEmpty() && roster != m_groupRosters.cend())
        exclude = QSet<QString>(roster->members.cbegin(), roster->members.cend());
    struct Row {
        QCollatorSortKey key;
        QVariantMap map;
    };
    QCollator collator;
    QVector<Row> rows;
    rows.reserve(m_friendIds.size());
    for (const QString& id : m_friendIds) {
        const QString name = displayNameOf(id);
        if (name.isEmpty()) continue;
        if (exclude.contains(id)) continue;
        if (!terms.isEmpty() && !containsAllTerms(foldForSearch(name), terms)) continue;
        rows.append(Row{collator.sortKey(name), QVariantMap{{"id", id}, {"name", name}, {"avatar", m_users.value(id).avatar}}});
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.key < b.key; });
    QVariantList out;
    out.reserve(rows.size());
    for (const Row& row : rows) out.append(row.map);
    return out;
}

QVariantList ZaloClient::conversationsForForward() const {
    const bool revealHidden = m_conversationModel->hiddenPinReveal();
    QVector<const Models::ConversationItem*> matched;
    const auto& items = m_conversationModel->conversations();
    matched.reserve(items.size());
    for (const auto& c : items) {
        if (!revealHidden && m_hiddenChats->contains(c.id)) continue;
        matched.append(&c);
    }
    std::sort(matched.begin(), matched.end(), [](const Models::ConversationItem* a, const Models::ConversationItem* b) {
        if (a->isPinned != b->isPinned) return a->isPinned;
        return a->lastTs > b->lastTs;
    });
    QVariantList out;
    out.reserve(matched.size());
    for (const auto* c : matched) {
        out.append(QVariantMap{
            {QStringLiteral("id"), c->id},
            {QStringLiteral("name"), c->name},
            {QStringLiteral("avatarUrl"), c->avatarUrl},
            {QStringLiteral("isGroup"), c->isGroup},
            {QStringLiteral("memberCount"), c->memberCount},
            {QStringLiteral("memberAvatars"), m_conversationModel->memberAvatars(c->id)},
            {QStringLiteral("lastMessage"), c->lastMessage},
            {QStringLiteral("foldedName"), c->foldedName.isEmpty() ? foldForSearch(c->name) : c->foldedName},
        });
    }
    return out;
}

void ZaloClient::shareMessage(const QString& targetThreadId, const QString& msgId) {
    QPointer<ZaloClient> guard(this);
    sendForward(targetThreadId, msgId, true, [guard, targetThreadId](bool ok) {
        if (guard) emit guard->forwardResult(targetThreadId, ok);
    }, true);
}

void ZaloClient::openShareModal(const QString& msgId, const QString& previewText) {
    if (!(m_messageModel->getMessageById(msgId).value("actions").toInt() & Models::MessageModel::ActionForward)) {
        emit notice(L("Không thể chia sẻ tin nhắn này", "This message can't be shared"));
        return;
    }
    m_ui->openForward({QStringLiteral("share"), msgId, {}, previewText, {}});
}

void ZaloClient::rememberSharedOrigin(const QString& serverId, const QVariantMap& origin) {
    if (serverId.isEmpty() || origin.isEmpty() || m_myUid.isEmpty()) return;
    constexpr int kMaxSharedOrigins = 500;
    const QString key = QStringLiteral("shares/") + m_myUid;
    AppSettings::Scope settings;
    QVariantList list = settings.value(key).toList();
    QVariantMap entry = origin;
    entry.insert(QStringLiteral("id"), serverId);
    list.append(entry);
    while (list.size() > kMaxSharedOrigins) list.removeFirst();
    settings.setValue(key, list);
}

void ZaloClient::restoreSharedOrigins() {
    if (m_myUid.isEmpty()) return;
    AppSettings::Scope settings;
    const QVariantList list = settings.value(QStringLiteral("shares/") + m_myUid).toList();
    for (const QVariant& value : list) {
        QVariantMap entry = value.toMap();
        const QString id = entry.take(QStringLiteral("id")).toString();
        m_messageModel->setSharedOrigin(id, entry);
    }
}

void ZaloClient::openForwardModal(const QString& msgId, const QString& previewText) {
    if (!(m_messageModel->getMessageById(msgId).value("actions").toInt() & Models::MessageModel::ActionForward)) {
        emit notice(L("Không thể chuyển tiếp tin nhắn này", "This message can't be forwarded"));
        return;
    }
    m_ui->openForward({QStringLiteral("message"), msgId, {}, previewText, {}});
}

QVariantMap ZaloClient::fileInfoForUrl(const QString& fileUrlOrPath) {
    const QUrl url(fileUrlOrPath);
    const QString path = url.isLocalFile() ? url.toLocalFile() : fileUrlOrPath;
    const QFileInfo fi(path);
    const QString ext = fi.suffix().toLower();
    const bool isImg = FileNamePolicy::isImageExt(ext);
    const bool isVid = FileNamePolicy::isVideoExt(ext);
    QVariantMap item;
    item["url"] = url.isLocalFile() ? url.toString() : QUrl::fromLocalFile(path).toString();
    item["path"] = path;
    item["name"] = fi.fileName();
    item["isImage"] = isImg;
    item["isVideo"] = isVid;
    item["size"] = fi.size();
    return item;
}

QVariantList ZaloClient::fileInfosForUrls(const QVariantList& fileUrls) {
    QVariantList list;
    list.reserve(fileUrls.size());
    for (const QVariant& value : fileUrls) {
        const QString text = value.typeId() == QMetaType::QUrl ? value.toUrl().toString() : value.toString();
        if (!text.isEmpty()) list.append(fileInfoForUrl(text));
    }
    return list;
}

QVariantList ZaloClient::takePendingDraftAttachments() {
    return std::exchange(m_pendingDraftAttachments, {});
}

bool ZaloClient::pasteClipboardToDraft() {
    QClipboard* clip = QGuiApplication::clipboard();
    if (!clip) return false;
    const QMimeData* mime = clip->mimeData();
    if (!mime) return false;

    if (mime->hasImage()) {
        const QImage img = qvariant_cast<QImage>(mime->imageData());
        if (!img.isNull()) {
            const QString tempDir = Platform::StorageManager::privateTempDir();
            const QString tempPath = QString("%1/zalos_paste_%2_%3.png")
                                         .arg(tempDir)
                                         .arg(QDateTime::currentMSecsSinceEpoch())
                                         .arg(++m_localSeq);
            QPointer<ZaloClient> self(this);
            const QString convId = m_currentConvId;
            QThreadPool::globalInstance()->start([self, img, tempPath, convId]() {
                const Zalos::Core::ThreadHeapRelease heapRelease;
                if (!img.save(tempPath, "PNG")) return;
                QObject* app = QCoreApplication::instance();
                if (!app) {
                    QFile::remove(tempPath);
                    return;
                }
                QMetaObject::invokeMethod(app, [self, tempPath, convId]() {
                    if (!self || self->m_currentConvId != convId) {
                        QFile::remove(tempPath);
                        if (self) emit self->notice(self->L("Đã hủy dán ảnh vì bạn đã chuyển cuộc trò chuyện",
                                                            "Paste cancelled because you switched conversations"));
                        return;
                    }
                    emit self->clipboardAttachmentsReady({self->fileInfoForUrl(tempPath)});
                }, Qt::QueuedConnection);
            });
            return true;
        }
    }

    if (mime->hasUrls()) {
        QVariantList list;
        for (const QUrl& url : mime->urls()) {
            const QString path = url.toLocalFile();
            if (path.isEmpty() || !QFileInfo::exists(path)) continue;
            list.append(fileInfoForUrl(path));
        }
        if (!list.isEmpty()) {
            emit clipboardAttachmentsReady(list);
            return true;
        }
    }
    return false;
}

void ZaloClient::pinMessage(const QString& msgId) {
    m_pinBoard->pinMessage(msgId);
}

void ZaloClient::unpinMessage() {
    const QString top = m_pinBoard->pins().value(0).toMap().value("id").toString();
    if (!top.isEmpty()) m_pinBoard->unpin(top);
}

void ZaloClient::changeFriendAlias(const QString& friendId, const QString& newAlias) {
    if (friendId.isEmpty()) return;
    if (!m_isLoggedIn) {
        failNotice("Không đổi được biệt danh: ", "Failed to change alias: ", QStringLiteral("not_logged_in"));
        return;
    }
    const QString clean = newAlias.trimmed();
    if (clean.isEmpty()) {
        if (!m_aliases.contains(friendId)) return;
        m_apiClient->session()->removeFriendAlias(friendId, [this, friendId](bool ok, const QJsonValue&,
                                                                             const QString& err, int code) {
            if (failNoticeIf(ok, "Không xóa được biệt danh: ", "Failed to remove alias: ", err, code)) return;
            QHash<QString, QString> next = m_aliases;
            next.remove(friendId);
            m_groupMembersCache.clear();
            applyAliases(next);
            emit notice(L("Đã xóa biệt danh", "Alias removed"));
        });
        return;
    }
    m_apiClient->session()->changeFriendAlias(friendId, clean, [this, friendId, clean](bool ok, const QJsonValue&,
                                                                                       const QString& err, int code) {
        if (failNoticeIf(ok, "Không đổi được biệt danh: ", "Failed to change alias: ", err, code)) return;
        QHash<QString, QString> next = m_aliases;
        next.insert(friendId, clean);
        m_groupMembersCache.clear();
        applyAliases(next);
        emit notice(L("Đã cập nhật biệt danh bạn bè", "Friend alias updated"));
    });
}

void ZaloClient::sendContactCard(const QString& targetThreadId, const QString& contactId, const QString& contactName, const QString& phone) {
    startContactCard(targetThreadId, contactId, contactName, phone, nullptr);
}

void ZaloClient::startContactCard(const QString& targetThreadId, const QString& contactId, const QString& contactName,
                                  const QString& phone, std::function<void(bool ok)> done) {
    if (targetThreadId.isEmpty() || contactId.isEmpty()) {
        if (done) done(false);
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const bool isGroup = isGroupThread(targetThreadId);
    QString name = contactName.isEmpty() ? displayNameOf(contactId) : contactName;
    if (contactId == m_myUid) name = m_userName;
    const QString avatar = contactId == m_myUid ? m_userAvatar : m_users.value(contactId).avatar;

    Models::MessageItem local = newLocalOutgoingItem(targetThreadId, now);
    local.text = name.isEmpty() ? L("Danh thiếp", "Contact card") : name;
    local.messageType = QStringLiteral("card");
    local.mediaUrl = avatar;
    local.extra = {{"uid", contactId}, {"phone", phone}};
    local.senderAvatar = m_userAvatar;
    m_messageModel->mergeMessages(targetThreadId, {local});
    m_conversationModel->recordMessage(targetThreadId, L("[Danh thiếp] ", "[Contact card] ") + local.text,
                                       L("Bạn: ", "You: "), local.ts, false);

    if (!m_isLoggedIn) {
        m_messageModel->setStatus(targetThreadId, local.id, QStringLiteral("failed"));
        emit notice(L("Cần kết nối tới Zalo để gửi danh thiếp", "Connect to Zalo to send a contact card"));
        if (done) done(false);
        return;
    }
    const QString localId = local.id;
    const QString cliMsgId = local.cliMsgId;
    auto fail = [this, targetThreadId, localId, done](const QString& why) {
        m_messageModel->setStatus(targetThreadId, localId, QStringLiteral("failed"));
        emit notice(L("Không gửi được danh thiếp: ", "Contact card not sent: ") + why);
        if (done) done(false);
    };
    QPointer<ZaloSession> session(m_apiClient->session());
    session->fetchUserQr({contactId}, [this, session, targetThreadId, isGroup, contactId, phone, localId, cliMsgId, fail, done](
                                          bool ok, const QJsonValue& data, const QString& error, int code) {
        if (!session) {
            if (done) done(false);
            return;
        }
        const QString qr = ok ? data.toObject().value(contactId).toString() : QString();
        if (qr.isEmpty()) {
            fail(ok ? L("máy chủ không trả về mã QR của người này", "the server returned no QR code for this person")
                    : friendlyError(error, code));
            return;
        }
        session->sendContactCard(targetThreadId, isGroup, contactId, qr, phone, cliMsgId,
            [this, targetThreadId, localId, fail, done](bool sent, const QJsonValue& reply, const QString& err, int errCode) {
                if (!sent) {
                    fail(friendlyError(err, errCode));
                    return;
                }
                m_messageModel->setStatus(targetThreadId, localId, QStringLiteral("sent"));
                const QString serverId = idOf(reply.toObject().value("msgId"));
                if (!serverId.isEmpty()) m_messageModel->confirmMessage(targetThreadId, localId, serverId);
                if (done) done(true);
            });
    });
}

void ZaloClient::forwardMessage(const QString& targetThreadId, const QString& msgId) {
    QPointer<ZaloClient> guard(this);
    sendForward(targetThreadId, msgId, true, [guard, targetThreadId](bool ok) {
        if (guard) emit guard->forwardResult(targetThreadId, ok);
    });
}

void ZaloClient::sendForward(const QString& targetThreadId, const QString& msgId, bool notifySuccess,
                             std::function<void(bool ok)> done, bool share) {
    if (targetThreadId.isEmpty() || msgId.isEmpty()) {
        if (done) done(false);
        return;
    }
    const QVariantMap item = m_messageModel->getMessageById(msgId);
    if (item.isEmpty()) {
        emit notice(L("Không tìm thấy tin nhắn cần chuyển tiếp", "Message to forward not found"));
        if (done) done(false);
        return;
    }
    if (!(item.value("actions").toInt() & Models::MessageModel::ActionForward)) {
        emit notice(L("Không thể chuyển tiếp tin nhắn này", "This message can't be forwarded"));
        if (done) done(false);
        return;
    }
    const QString opKey = QStringLiteral("forward:%1:%2").arg(targetThreadId, msgId);
    if (!m_messageOps.claim(opKey)) {
        if (done) done(false);
        return;
    }
    QPointer<ZaloClient> opGuard(this);
    done = [opGuard, opKey, inner = std::move(done)](bool ok) {
        if (opGuard) opGuard->m_messageOps.release(opKey);
        if (inner) inner(ok);
    };

    const QString text = item.value("text").toString();
    const QString href = item.value("href").toString().trimmed();
    const QString msgType = item.value("messageType").toString();
    const QString mediaUrl = item.value("mediaUrl").toString();
    const bool isMediaForward = (msgType == "image" || msgType == "file" || msgType == "video");
    const bool isBankForward = msgType == QLatin1String("bankcard");
    const bool isCardForward = msgType == QLatin1String("card");
    const bool isStickerForward = msgType == QLatin1String("sticker");
    QString plainForwardText = text;
    if (!href.isEmpty() && !plainForwardText.contains(href)) {
        plainForwardText = plainForwardText.isEmpty() ? href : (plainForwardText + QStringLiteral("\n") + href);
    }
    const QString resolvedText = isMediaForward || isBankForward || isStickerForward ? text : plainForwardText;
    if (isCardForward) {
        m_ui->closeForwardModal();
        startContactCard(targetThreadId, item.value("uid").toString(), text, item.value("phone").toString(),
                         [this, notifySuccess, done](bool ok) {
                             if (ok && notifySuccess) emit notice(L("Đã chuyển tiếp tin nhắn thành công", "Message forwarded successfully"));
                             if (done) done(ok);
                         });
        return;
    }
    QVariantMap shareOrigin;
    if (share) {
        const bool ownerIsMe = item.value("isMine").toBool();
        shareOrigin = QVariantMap{{QStringLiteral("sharedConvId"), m_currentConvId},
                                  {QStringLiteral("sharedConvName"), m_currentConvName},
                                  {QStringLiteral("sharedMsgId"), msgId},
                                  {QStringLiteral("sharedName"), ownerIsMe ? m_userName : item.value("senderName").toString()},
                                  {QStringLiteral("sharedAvatar"), ownerIsMe ? m_userAvatar : item.value("senderAvatar").toString()}};
    }
    const bool isGroup = isGroupThread(targetThreadId);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    Models::MessageItem local = newLocalOutgoingItem(targetThreadId, now);
    const QString cliId = local.cliMsgId;
    local.text = resolvedText;
    local.messageType = isMediaForward || isBankForward || isStickerForward ? msgType : QStringLiteral("text");
    local.mediaUrl = mediaUrl;
    if (isBankForward) {
        const QString holder = item.value("bankHolder").toString();
        local.extra = {{"binBank", item.value("bankBin").toInt()},
                       {"bankName", item.value("bankName").toString()},
                       {"accountNumber", item.value("bankAccount").toString()},
                       {"accountHolder", holder},
                       {"desc", holder}};
    }
    local.isForwarded = true;
    local.senderAvatar = m_userAvatar;

    for (auto it = shareOrigin.cbegin(); it != shareOrigin.cend(); ++it) local.extra.insert(it.key(), it.value());
    m_messageModel->mergeMessages(targetThreadId, {local});
    m_conversationModel->recordMessage(targetThreadId, text.isEmpty() ? L("[Tệp đính kèm]", "[Attachment]") : text, L("Bạn: ", "You: "), local.ts, false);

    m_ui->closeForwardModal();

    if (!m_isLoggedIn || !m_apiClient->session()) {
        m_messageModel->setStatus(targetThreadId, local.id, QStringLiteral("failed"));
        emit notice(L("Không chuyển tiếp được tin nhắn: chưa đăng nhập", "Couldn't forward message: not logged in"));
        if (done) done(false);
        return;
    }

    const QString localId = local.id;
    QPointer<ZaloClient> guard(this);
    auto finish = [guard, targetThreadId, localId, notifySuccess, done, shareOrigin](bool ok, const QJsonValue& res, const QString& err, int code) {
        if (!guard) {
            if (done) done(false);
            return;
        }
        guard->m_messageModel->setStatus(targetThreadId, localId, ok ? QStringLiteral("sent") : QStringLiteral("failed"));
        if (ok) {
            const QString serverId = idOf(res.toObject().value("msgId"));
            if (!serverId.isEmpty()) {
                guard->m_messageModel->confirmMessage(targetThreadId, localId, serverId);
                if (!shareOrigin.isEmpty()) {
                    guard->m_messageModel->setSharedOrigin(serverId, shareOrigin);
                    guard->rememberSharedOrigin(serverId, shareOrigin);
                }
            }
            if (notifySuccess) emit guard->notice(guard->L("Đã chuyển tiếp tin nhắn thành công", "Message forwarded successfully"));
        } else {
            guard->failNotice("Không chuyển tiếp được tin nhắn: ", "Couldn't forward message: ", err, code);
        }
        if (done) done(ok);
    };

    if (msgType == "image" || msgType == "file" || msgType == "video") {
        const QString href = item.value("href").toString();
        const QString cleanCaption = msgType == QLatin1String("file")
            ? QString()
            : sanitizeMediaCaption(text, {mediaUrl, href});
        const QString localPath = item.value("isMine").toBool() ? forwardableLocalPath(mediaUrl) : QString();
        const QString sourceUrl = ((msgType == QLatin1String("file") || msgType == QLatin1String("image") || msgType == QLatin1String("video"))
                                   && href.startsWith(QLatin1String("http")))
            ? href
            : mediaUrl;
        QString archivedPath;
        if (localPath.isEmpty() && m_mediaArchive) {
            archivedPath = m_mediaArchive->localPathForUrl(sourceUrl);
            if (archivedPath.isEmpty() && !mediaUrl.isEmpty() && mediaUrl != sourceUrl) {
                archivedPath = m_mediaArchive->localPathForUrl(mediaUrl);
            }
            if (!archivedPath.isEmpty() && !QFileInfo::exists(archivedPath)) {
                archivedPath.clear();
            }
        }
        if (!localPath.isEmpty()) {
            m_apiClient->session()->sendAttachment(targetThreadId, isGroup, localPath, cleanCaption,
                [finish](bool ok, const QJsonValue& data, const QString& err, int code) { finish(ok, data, err, code); },
                cliId);
        } else if (!archivedPath.isEmpty()
                   && !(msgType == QLatin1String("image") && UrlPolicy::isWebUrl(sourceUrl)
                        && Media::MediaUtils::imageFormatOf(archivedPath) == "jxl")) {
            m_apiClient->session()->sendAttachment(targetThreadId, isGroup, archivedPath, cleanCaption,
                [finish](bool ok, const QJsonValue& data, const QString& err, int code) { finish(ok, data, err, code); },
                cliId);
        } else if (!sourceUrl.isEmpty() && (sourceUrl.startsWith("http://") || sourceUrl.startsWith("https://"))) {
            QString name = msgType == QLatin1String("file") ? QFileInfo(text.trimmed()).fileName() : QString();
            if (name.isEmpty()) {
                name = msgType == QLatin1String("image") ? MediaSaver::photoFileName(sourceUrl) : FileTransfers::mediaFileName(sourceUrl);
            }
            if (QFileInfo(name).suffix().isEmpty()) {
                name += msgType == QLatin1String("image") ? QStringLiteral(".jpg")
                      : msgType == QLatin1String("video") ? QStringLiteral(".mp4")
                                                          : QString();
            }
            const QString tempDir = QDir(Platform::StorageManager::privateTempDir())
                                        .filePath(QStringLiteral("zalos_fwd_%1_%2").arg(now).arg(++m_localSeq));
            QDir().mkpath(tempDir);
            const QString tempPath = QDir(tempDir).filePath(name);
            const auto sendFile = [this, targetThreadId, isGroup, cleanCaption, tempDir, cliId, finish](const QString& err, const QString& readyPath) {
                if (!err.isEmpty()) {
                    QDir(tempDir).removeRecursively();
                    finish(false, {}, err, 0);
                    return;
                }
                if (!m_apiClient || !m_apiClient->session()) {
                    QDir(tempDir).removeRecursively();
                    finish(false, {}, QStringLiteral("not_logged_in"), 0);
                    return;
                }
                m_apiClient->session()->sendAttachment(targetThreadId, isGroup, readyPath, cleanCaption,
                    [finish, tempDir](bool ok, const QJsonValue& res, const QString& sErr, int code) {
                        QDir(tempDir).removeRecursively();
                        finish(ok, res, sErr, code);
                    },
                    cliId);
            };
            if (msgType == QLatin1String("image")) {
                m_mediaSaver->exportPhoto(sourceUrl, tempPath, [this, guard, archivedPath, tempPath, sendFile](const MediaSaver::PhotoExport& result) {
                    if (!guard) return;
                    if (result.error.isEmpty() || archivedPath.isEmpty()) {
                        sendFile(result.error, result.path);
                        return;
                    }
                    m_mediaSaver->exportPhoto(QUrl::fromLocalFile(archivedPath).toString(), tempPath,
                                [guard, sendFile](const MediaSaver::PhotoExport& local) { if (guard) sendFile(local.error, local.path); });
                });
            } else {
                m_files->download(sourceUrl, tempPath, FileTransfers::Origin::Message,
                               [sendFile, tempPath](const QString& err) { sendFile(err, tempPath); });
            }
        } else if (msgType == QLatin1String("file") && !text.trimmed().isEmpty()
                   && !isBareMediaUrl(text.trimmed()) && !isBareLocalMediaPath(text.trimmed())) {
            m_apiClient->session()->sendText(targetThreadId, isGroup, text.trimmed(),
                [finish](bool ok, const QJsonValue& data, const QString& err, int code) { finish(ok, data, err, code); },
                cliId);
        } else {
            finish(false, {}, QStringLiteral("media_unavailable"), 0);
        }
    } else if (isStickerForward) {
        m_apiClient->session()->sendSticker(targetThreadId, isGroup, item.value("stickerId").toLongLong(),
            item.value("stickerCateId").toLongLong(), item.value("stickerType").toInt(),
            [finish](bool ok, const QJsonValue& data, const QString& err, int code) { finish(ok, data, err, code); },
            cliId);
    } else if (isBankForward) {
        m_apiClient->session()->sendBankCard(targetThreadId, isGroup, item.value("bankBin").toInt(),
            item.value("bankAccount").toString(), item.value("bankHolder").toString(),
            [finish](bool ok, const QJsonValue& data, const QString& err, int code) { finish(ok, data, err, code); },
            cliId);
    } else {
        m_apiClient->session()->sendText(targetThreadId, isGroup, plainForwardText,
            [finish](bool ok, const QJsonValue& data, const QString& err, int code) { finish(ok, data, err, code); },
            cliId);
    }
}

void ZaloClient::setMobileSyncState(int state, const QString& status, int progress) {
    m_mobileSyncState = state;
    m_mobileSyncStatus = status;
    m_mobileSyncProgress = progress;
    emit mobileSyncStateChanged();
    emit mobileSyncProgressChanged();
}

bool ZaloClient::shouldOfferMobileSync() const {
    if (!m_isLoggedIn || m_myUid.isEmpty() || m_showSyncPrompt) return false;
    AppSettings::Scope settings;
    if (m_syncPromptDismissedThisSession) return false;
    if (settings.value(QStringLiteral("mobileSync/neverAsk/") + m_myUid).toBool()) return false;
    if (m_mobileSyncState != 0 && m_mobileSyncState != 5) return false;
    if (!m_offlineStore || !m_offlineStore->isDatabaseOpen()) return false;

    const QString cloudId = myCloudId();
    int threads = 0;
    for (const auto& conv : m_conversationModel->conversations()) {
        if (!cloudId.isEmpty() && conv.id == cloudId) continue;
        ++threads;
    }
    if (threads == 0) return false;
    return m_offlineStore->countMessagesUpTo(threads + 1) <= threads;
}

void ZaloClient::maybeOfferMobileSync() {
    if (!shouldOfferMobileSync()) return;
    m_showSyncPrompt = true;
    emit syncPromptChanged();
}

void ZaloClient::acceptSyncPrompt() {
    m_showSyncPrompt = false;
    emit syncPromptChanged();
    openSettings(QStringLiteral("data"));
    requestMobileSync();
}

void ZaloClient::dismissSyncPrompt(bool permanently) {
    m_syncPromptDismissedThisSession = true;
    if (permanently && !m_myUid.isEmpty()) AppSettings::setValue(QStringLiteral("mobileSync/neverAsk/") + m_myUid, true);
    m_showSyncPrompt = false;
    emit syncPromptChanged();
}

void ZaloClient::requestMobileSync() {
    if (!m_isLoggedIn) {
        setMobileSyncState(5, L("Bạn cần đăng nhập trước khi đồng bộ.", "Sign in before syncing."), 0);
        return;
    }
    if (!m_myUid.isEmpty()) AppSettings::removeKey(QStringLiteral("mobileSync/neverAsk/") + m_myUid);
    const QString host = QHostInfo::localHostName();
    m_historySync->setLanguage(m_appLanguage);
    m_historySync->start(m_myUid, host.isEmpty() ? QStringLiteral("zalos") : host);
}

void ZaloClient::cancelMobileSync() {
    m_historySync->cancel();
    setMobileSyncState(0, QString(), 0);
}

void ZaloClient::handleMobileSyncControl(const QJsonObject& content) {
    m_historySync->handleControl(content);
}

void ZaloClient::setCurrentNavigationTab(const QString& tab) {
    if (m_currentNavigationTab != tab) {
        m_currentNavigationTab = tab;
        emit navigationTabChanged();
    }
}

void ZaloClient::trimMessageCaches() {
    const int cap = cacheUsable() ? 256 : 4000;
    const int target = cacheUsable() ? 128 : 3000;
    if (m_rawMessages.size() <= cap) return;
    QStringList removeIds;
    removeIds.reserve(m_rawMessages.size() - target);
    for (auto it = m_rawMessages.constBegin(); it != m_rawMessages.constEnd(); ++it) {
        if (m_messageThread.value(it.key()) != m_currentConvId) {
            removeIds.append(it.key());
            if (m_rawMessages.size() - removeIds.size() <= target) break;
        }
    }
    for (const QString& id : std::as_const(removeIds)) {
        m_rawMessages.remove(id);
        m_messageThread.remove(id);
        m_reactionBoard->forget(id);
    }
}


void ZaloClient::syncOfflineData() {
    m_offlineStore->startSyncRecovery();
    if (m_isLoggedIn) m_apiClient->session()->probeRealtime(Timeouts::kNetworkChangePongMs);
    else if (m_restoringSession && m_restoreRetryTimer->isActive()) m_restoreRetryTimer->start(0);
}

void ZaloClient::notifyIncomingCallDbus(const QString& callerName) {
    Platform::DesktopNotifications::Request request;
    request.title = m_settings->antiPeeking() || m_appLock->locked() ? L("Cuộc gọi đến", "Incoming call")
                                  : L("Cuộc gọi đến từ %1", "Incoming call from %1").arg(callerName);
    request.body = L("Đang đổ chuông...", "Ringing...");
    request.icon = QStringLiteral("call-start");
    request.category = QStringLiteral("call.incoming");
    request.actions = {{QStringLiteral("default"), L("Mở", "Open")},
                       {QStringLiteral("answer"), L("Trả lời", "Answer")},
                       {QStringLiteral("decline"), L("Từ chối", "Decline")}};
    request.urgency = 2;
    request.timeoutMs = 0;
    m_notifications->show(QStringLiteral("call"), request);
}

void ZaloClient::requestScreenshot(bool hideWindow) {
    if (m_screenshot) m_screenshot->captureRegion(hideWindow);
}

void ZaloClient::sendProductToCurrentChat(const QString& name, const QString& price, const QString& description, const QString& imageUrl) {
    if (m_currentConvId.isEmpty()) {
        emit notice(L("Vui lòng mở một cuộc trò chuyện để gửi sản phẩm", "Please open a conversation to send product"));
        return;
    }
    QString text = QStringLiteral("🛍️ %1\n💰 %2").arg(name.trimmed(), price.trimmed());
    if (!description.trimmed().isEmpty()) text += QStringLiteral("\n📝 %1").arg(description.trimmed());
    const QString image = imageUrl.trimmed();
    if (image.startsWith(QLatin1String("https://"), Qt::CaseInsensitive)
        || image.startsWith(QLatin1String("http://"), Qt::CaseInsensitive)) {
        text += QStringLiteral("\n%1").arg(image);
    }
    if (!sendTextTo(m_currentConvId, currentConversationIsGroup(), text.trimmed(), {}, {}, {}, {}, 0)) return;
    m_ui->closeBusinessTools();
    emit notice(L("Đã gửi thông tin sản phẩm vào hội thoại", "Product sent to conversation"));
}

void ZaloClient::printMedia(const QString& url) {
    if (url.isEmpty()) return;
    if (m_printPortal && m_printPortal->busy()) {
        emit notice(L("Đang chuẩn bị in, vui lòng đợi.", "Printing is already being prepared."));
        return;
    }
    m_files->fetchBytes(url, [this](const QByteArray& data, const QString& error) {
        const QImage image = error.isEmpty() ? QImage::fromData(data) : QImage();
        if (image.isNull()) {
            emit notice(L("Không tải được hình ảnh để in.", "Couldn't load picture for printing."));
            return;
        }
        if (!m_printPortal) {
            m_printPortal = new Platform::PrintPortal(this);
            connect(m_printPortal, &Platform::PrintPortal::finished, this, [this](Platform::PrintPortal::Result result) {
                switch (result) {
                case Platform::PrintPortal::Result::Sent:
                    emit notice(L("Đã gửi ảnh tới máy in.", "Picture sent to the printer."));
                    break;
                case Platform::PrintPortal::Result::Cancelled:
                    break;
                case Platform::PrintPortal::Result::NoPrinter:
                    emit notice(L("Chưa có máy in nào trên máy tính này. Hãy thêm máy in trong cài đặt hệ thống rồi thử lại.",
                                  "No printer is set up on this computer. Add one in your system settings and try again."));
                    break;
                case Platform::PrintPortal::Result::Failed:
                    emit notice(L("Không gửi được lệnh in. Hãy kiểm tra máy in rồi thử lại.",
                                  "Couldn't send the picture to the printer. Check the printer and try again."));
                    break;
                }
            });
        }
        if (m_printPortal->busy()) return;
        m_printPortal->print(image, L("Ảnh từ Zalos", "Picture from Zalos"));
    });
}

void ZaloClient::syncCallTrayState() {
    auto* tray = Platform::SystemTrayController::s_instance;
    if (!tray) return;
    if (m_boundTray != tray) {
        m_boundTray = tray;
        connect(tray, &Platform::SystemTrayController::showCallWindowRequested, this, [this]() {
            emit windowActivationRequested(QString());
        });
        connect(tray, &Platform::SystemTrayController::acceptCallRequested, this, [this](bool noCam) {
            if (m_calls) m_calls->accept(noCam);
        });
        connect(tray, &Platform::SystemTrayController::rejectCallRequested, this, [this]() {
            if (m_calls) m_calls->reject();
        });
        connect(tray, &Platform::SystemTrayController::hangupCallRequested, this, [this]() {
            if (m_calls) m_calls->hangup();
        });
        connect(tray, &Platform::SystemTrayController::toggleCallMuteRequested, this, [this]() {
            if (m_calls) m_calls->setMuted(!m_calls->muted());
        });
        connect(tray, &Platform::SystemTrayController::toggleCallSpeakerRequested, this, [this]() {
            if (m_calls) m_calls->setSpeakerOff(!m_calls->speakerOff());
        });
        connect(tray, &Platform::SystemTrayController::toggleCallCameraRequested, this, [this]() {
            if (m_calls) m_calls->capture()->setCamera(!m_calls->capture()->cameraOn());
        });
        connect(tray, &Platform::SystemTrayController::toggleCallScreenShareRequested, this, [this]() {
            if (m_calls) m_calls->capture()->setScreenShare(!m_calls->capture()->screenShareOn());
        });
    }
    if (m_calls) {
        tray->setCallState(m_calls->phase(), m_calls->peerName(), m_calls->isVideo(), m_calls->muted(),
                           m_calls->speakerOff(), m_calls->capture()->cameraOn(), m_calls->capture()->screenShareOn());
    }
}

void ZaloClient::notifyWindowVisibility(bool visible) {
    setWindowVisible(visible);
    if (Platform::SystemTrayController::s_instance) {
        Platform::SystemTrayController::s_instance->setWindowVisible(visible);
    }
    syncCallTrayState();
}

void ZaloClient::hideWindowToTray() {
    syncCallTrayState();
    emit hideWindowRequested();
}

}
