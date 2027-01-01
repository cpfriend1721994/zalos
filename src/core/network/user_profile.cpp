#include "user_profile.h"

#include "base/url_policy.h"
#include "fs/file_utils.h"
#include "guarded_network_access_manager.h"
#include "media/media_utils.h"
#include "platform/avatar_image_provider.h"
#include "platform/qr_image_provider.h"
#include "platform/theme_manager.h"
#include "safe_network_access_manager.h"
#include "views/bank_views.h"
#include "profile_json.h"
#include "zalo_session.h"

#include <QClipboard>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QStandardPaths>
#include <QTimeZone>
#include <QUrl>
#include <QVariantMap>

#include <memory>
#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {
constexpr char kDefaultCoverUrl[] = "https://cover-talk.zadn.vn/default";

bool statusFlag(const QJsonValue& v) { return v.isBool() ? v.toBool() : v.toInt() == 1; }

QJsonObject profileIn(const QJsonObject& profiles, const QString& userId) {
    if (profiles.contains(userId)) return profiles.value(userId).toObject();
    if (profiles.contains(userId + "_0")) return profiles.value(userId + "_0").toObject();
    if (!profiles.isEmpty()) return profiles.begin().value().toObject();
    return {};
}
}

UserProfile::UserProfile(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

void UserProfile::reset() {
    dropPendingReplies();
    m_shown = {};
    m_mine = {};
    m_fullAvatar.clear();
    m_loading = false;
    m_relatedGroups.clear();
    m_feedBlockedIds.clear();
    m_myAvatarHistory.clear();
    m_myQrAvatarUrl.clear();
    if (m_myQr) {
        m_myQr->setCenterAvatar(QImage());
        m_myQr->setImage(QImage());
    }
    emit changed();
    emit myAvatarHistoryChanged();
}

QString UserProfile::backgroundOf(const QJsonObject& obj) {
    for (const char* key : {"cover", "bgavatar", "fullAvt"}) {
        const QString v = obj.value(key).toString();
        if (!v.isEmpty()) return v;
    }
    return QString::fromLatin1(kDefaultCoverUrl);
}

QString UserProfile::fullAvatarIn(const QJsonValue& reply) {
    const QJsonObject obj = reply.toObject();
    QString url = obj.value(QLatin1String("full_avatar")).toString().trimmed();
    if (url.isEmpty()) url = obj.value(QLatin1String("avatar")).toString().trimmed();
    return UrlPolicy::sanitizeRemoteReference(url);
}

int UserProfile::friendRequestStateOf(const QJsonObject& status) {
    if (statusFlag(status.value("is_requesting"))) return 2;
    if (statusFlag(status.value("is_requested"))) return 1;
    return 0;
}

bool UserProfile::isSelf() const { return m_shown.userId.isEmpty() || m_shown.userId == m_hooks.account().uid; }

bool UserProfile::isOnline() const { return !m_shown.userId.isEmpty() && m_hooks.isOnline(m_shown.userId); }

bool UserProfile::isOfficial() const { return m_hooks.isOfficial(m_shown.userId, m_shown.displayName); }

bool UserProfile::isInactive() const { return m_hooks.isInactive(m_shown.userId); }

QString UserProfile::dob() const {
    if (!m_shown.sdob.isEmpty() && !(m_shown.sdob == QLatin1String("01/01/1970") && m_shown.dob == 0)) {
        return m_shown.sdob;
    }
    if (m_shown.dob > 0) {
        return QDateTime::fromSecsSinceEpoch(m_shown.dob, QTimeZone::utc()).toString(QStringLiteral("dd/MM/yyyy"));
    }
    return {};
}

bool UserProfile::isShowing(const QString& uid) const { return m_hooks.windowOpen() && m_shown.userId == uid; }

void UserProfile::setMine(const QJsonObject& profile) {
    const Account me = m_hooks.account();
    m_mine.userId = me.uid;
    m_mine.displayName = me.name;
    m_mine.zaloName = profile.value("zaloName").toString(profile.value("zalo_name").toString(me.name));
    m_mine.avatar = me.avatar;
    m_mine.cover = backgroundOf(profile);
    m_mine.gender = profile.value("gender").toInt(0);
    m_mine.dob = profile.value("dob").toVariant().toLongLong();
    m_mine.sdob = profile.value("sdob").toString();
    m_mine.status = profile.value("status").toString();
    m_mine.phoneNumber = me.phone;
    m_mine.isFriend = false;
    m_mine.isBlocked = false;
    if (m_myQr) syncMyQrAvatar();
}

void UserProfile::syncMine() {
    const Account me = m_hooks.account();
    m_mine.displayName = me.name;
    m_mine.avatar = me.avatar;
    if (m_myQr) syncMyQrAvatar();
}

void UserProfile::setFriend(const QString& uid, bool on) {
    if (m_shown.userId != uid) return;
    m_shown.isFriend = on;
    if (on) m_shown.friendRequestState = 0;
    emit changed();
}

void UserProfile::setBlocked(const QString& uid, bool on) {
    if (m_shown.userId == uid) m_shown.isBlocked = on;
    emit changed();
}

void UserProfile::setFriendRequestState(const QString& uid, int state) {
    if (uid.isEmpty() || m_shown.userId != uid || m_shown.friendRequestState == state) return;
    m_shown.friendRequestState = state;
    emit changed();
}

void UserProfile::show(const QString& userId) {
    m_relatedGroups.clear();
    const Account me = m_hooks.account();
    if (userId.isEmpty() || userId == me.uid) {
        if (m_mine.userId.isEmpty()) {
            m_mine.userId = me.uid;
            m_mine.displayName = me.name;
            m_mine.avatar = me.avatar;
            m_mine.phoneNumber = me.phone;
        }
        m_shown = m_mine;
        m_fullAvatar.clear();
        m_loading = false;
        emit changed();
        emit opened();
        return;
    }

    m_loading = true;
    m_shown = {};
    m_fullAvatar = m_hooks.knownFullAvatar(userId);
    m_fullAvatarKnown = !m_fullAvatar.isEmpty();
    m_shown.userId = userId;
    std::tie(m_shown.displayName, m_shown.avatar) = m_hooks.person(userId);
    m_shown.isFriend = m_hooks.isFriend(userId);
    if (!m_shown.isFriend) m_shown.friendRequestState = m_hooks.pendingRequest(userId);
    emit changed();
    emit opened();
    if (!m_fullAvatarKnown) loadFullAvatar(userId);
    if (!m_shown.isFriend) loadFriendRequestState(userId);
    loadRelatedGroups(userId);
    loadDetails(userId);
}

void UserProfile::loadFullAvatar(const QString& userId) {
    ZaloSession* s = session();
    if (!s) return;
    const QString thumb = m_shown.avatar;
    s->fetchFullAvatar(userId, whileCurrent([this, userId, thumb](bool ok, const QJsonValue& data, const QString&, int) {
        const QString next = ok ? fullAvatarIn(data) : QString();
        if (!next.isEmpty() && !thumb.isEmpty()) m_hooks.rememberFullAvatar(userId, next, thumb);
        if (m_shown.userId != userId) return;
        if (next == m_fullAvatar) return;
        m_fullAvatar = next;
        emit changed();
    }));
}

void UserProfile::loadFriendRequestState(const QString& userId) {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchFriendRequestStatus(userId, whileCurrent([this, userId](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok || !isShowing(userId)) return;
        const QJsonObject status = data.toObject();
        if (statusFlag(status.value("is_friend"))) {
            m_shown.friendRequestState = 0;
            if (!m_shown.isFriend) {
                m_shown.isFriend = true;
                emit changed();
            }
            return;
        }
        setFriendRequestState(userId, friendRequestStateOf(status));
    }));
}

void UserProfile::loadRelatedGroups(const QString& userId) {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchRelatedFriendGroups({userId}, whileCurrent([this, userId](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok || !isShowing(userId)) return;
        const QJsonArray arr = data.toObject().value("groupRelateds").toObject().value(userId).toArray();
        QVariantList groups;
        for (const QJsonValue& v : arr) {
            const QString gid = v.isObject() ? v.toObject().value("grid").toString() : v.toString();
            if (gid.isEmpty()) continue;
            const Group group = m_hooks.group(gid);
            groups.append(QVariantMap{
                {"id", gid},
                {"name", group.name.isEmpty() ? gid : group.name},
                {"avatar", group.avatar},
                {"memberCount", group.memberCount},
            });
        }
        m_relatedGroups = groups;
        emit changed();
    }));
}

void UserProfile::loadDetails(const QString& userId) {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchUserInfo({userId}, whileCurrent([this, userId](bool ok, const QJsonValue& data, const QString&, int) {
        const QJsonObject p = ok ? profileIn(data.toObject().value("changed_profiles").toObject(), userId) : QJsonObject{};
        ZaloSession* current = session();
        if (!p.isEmpty() || !current) {
            m_loading = false;
            applyDetails(userId, p);
            emit changed();
            return;
        }
        current->fetchGroupMembersInfo({userId}, whileCurrent([this, userId](bool ok2, const QJsonValue& d2, const QString&, int) {
            m_loading = false;
            if (ok2) applyDetails(userId, profileIn(d2.toObject().value("profiles").toObject(), userId));
            emit changed();
        }));
    }));
}

void UserProfile::applyDetails(const QString& userId, const QJsonObject& p) {
    if (p.isEmpty() || !isShowing(userId)) return;
    const QString name = pickName(p);
    if (!name.isEmpty()) m_shown.displayName = name;
    m_shown.zaloName = p.value("zaloName").toString(m_shown.displayName);
    m_shown.avatar = p.value("avatar").toString(m_shown.avatar);
    m_shown.cover = backgroundOf(p);
    m_shown.gender = p.value("gender").toInt(0);
    m_shown.dob = p.value("dob").toVariant().toLongLong();
    m_shown.sdob = p.value("sdob").toString();
    m_shown.status = p.value("status").toString();
    m_shown.phoneNumber = p.value("phoneNumber").toString();
    m_shown.isFriend = p.value("isFr").toInt() == 1 || m_hooks.isFriend(userId);
    m_shown.isBlocked = p.value("isBlocked").toInt() == 1 || m_hooks.isBlocked(userId);
    m_hooks.remember(userId, name, m_shown.avatar, p);
    if (m_fullAvatarKnown && m_hooks.knownFullAvatar(userId).isEmpty()) {
        m_fullAvatarKnown = false;
        loadFullAvatar(userId);
    }
}

void UserProfile::setFeedBlocked(bool blocked) {
    const QString userId = m_shown.userId;
    const Account me = m_hooks.account();
    if (userId.isEmpty() || userId == me.uid || userId == me.cloudId) return;
    ZaloSession* s = session();
    if (!s) {
        notice(t("Chưa đổi được quyền xem nhật ký lúc này", "Diary visibility can't be changed right now"));
        return;
    }
    s->setFeedBlocked(userId, blocked, whileCurrent([this, userId, blocked](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) {
            failNotice("Chưa đổi được quyền xem nhật ký: ", "Could not change diary visibility: ", error, code);
            return;
        }
        if (blocked) m_feedBlockedIds.insert(userId);
        else m_feedBlockedIds.remove(userId);
        emit changed();
        notice(blocked ? t("Người này không còn xem được nhật ký của bạn", "This person can no longer view your diary")
                       : t("Người này đã xem được nhật ký của bạn trở lại", "This person can view your diary again"));
    }));
}

bool UserProfile::hasEdits(const QString& name, int gender, const QString& dob, const QString& bio) const {
    return name != displayName() || gender != this->gender() || (!dob.isEmpty() && dob != this->dob()) || bio != this->bio();
}

void UserProfile::saveEdits(const QString& name, int gender, const QString& dob, const QString& bio) {
    updateMyProfile(name, gender, dob.isEmpty() ? this->dob() : dob, bio);
}

void UserProfile::updateMyProfile(const QString& name, int gender, const QString& dob, const QString& bio) {
    if (name.trimmed().isEmpty()) {
        notice(t("Tên hiển thị không được để trống", "Display name cannot be empty"));
        emit updateFinished(false);
        return;
    }
    ZaloSession* s = session();
    if (!s) {
        failNotice("Không thể cập nhật hồ sơ: ", "Failed to update profile: ", QStringLiteral("not_logged_in"));
        emit updateFinished(false);
        return;
    }
    const QString cleanName = name.trimmed();
    const QString cleanBio = bio.trimmed();
    const QString rawDob = dob.trimmed();
    QString apiDob;
    QString displayDob;
    qint64 dobSecs = m_mine.dob;
    if (!rawDob.isEmpty()) {
        QDate parsed = QDate::fromString(rawDob, QStringLiteral("dd/MM/yyyy"));
        if (!parsed.isValid()) parsed = QDate::fromString(rawDob, QStringLiteral("d/M/yyyy"));
        if (!parsed.isValid()) parsed = QDate::fromString(rawDob, QStringLiteral("dd-MM-yyyy"));
        if (!parsed.isValid()) parsed = QDate::fromString(rawDob, QStringLiteral("yyyy-MM-dd"));
        if (!parsed.isValid() || parsed.year() < 1900 || parsed > QDate::currentDate()) {
            notice(t("Ngày sinh không hợp lệ (dùng định dạng dd/MM/yyyy)", "Invalid birthday (use dd/MM/yyyy format)"));
            emit updateFinished(false);
            return;
        }
        apiDob = parsed.toString(QStringLiteral("yyyy-MM-dd"));
        displayDob = parsed.toString(QStringLiteral("dd/MM/yyyy"));
        dobSecs = parsed.startOfDay(QTimeZone::utc()).toSecsSinceEpoch();
    } else if (m_mine.dob > 0) {
        const QDate existing = QDateTime::fromSecsSinceEpoch(m_mine.dob, QTimeZone::utc()).date();
        if (existing.isValid()) {
            apiDob = existing.toString(QStringLiteral("yyyy-MM-dd"));
            displayDob = existing.toString(QStringLiteral("dd/MM/yyyy"));
        }
    }
    const bool bioChanged = cleanBio != m_mine.status;
    auto left = std::make_shared<int>(bioChanged ? 2 : 1);
    auto failed = std::make_shared<bool>(false);
    const auto settle = [this, left, failed]() {
        if (--*left > 0 || *failed) return;
        notice(t("Đã cập nhật thông tin cá nhân", "Profile updated successfully"));
        emit updateFinished(true);
    };
    const auto fail = [this, failed](const QString& vi, const QString& en, const QString& error, int code) {
        if (!*failed) emit updateFinished(false);
        *failed = true;
        failNotice(vi, en, error, code);
    };

    s->updateProfile(cleanName, gender, apiDob,
        whileCurrent([this, settle, fail, cleanName, gender, displayDob, dobSecs](bool ok, const QJsonValue&, const QString& error, int code) {
            if (ok) {
                m_mine.displayName = cleanName;
                m_mine.gender = gender;
                m_mine.dob = dobSecs;
                m_mine.sdob = displayDob;
                m_shown = m_mine;
                emit myNameChanged(cleanName);
                emit myProfileChanged();
                emit changed();
                emit myProfileSaved();
            } else {
                fail("Không thể cập nhật hồ sơ: ", "Failed to update profile: ", error, code);
            }
            settle();
        }));
    if (!bioChanged) return;
    s->updateProfileBio(cleanBio, whileCurrent([this, settle, fail, cleanBio](bool ok, const QJsonValue&, const QString& error, int code) {
        if (ok) {
            m_mine.status = cleanBio;
            if (isSelf()) m_shown.status = cleanBio;
            emit myProfileChanged();
            emit changed();
            emit myProfileSaved();
        } else {
            fail("Không thể cập nhật trạng thái: ", "Failed to update status: ", error, code);
        }
        settle();
    }));
}

void UserProfile::changeMyAvatar(const QString& fileUrlOrPath) {
    ZaloSession* s = session();
    if (!s) {
        notice(t("Cần kết nối tới Zalo để đổi ảnh đại diện.", "Connect to Zalo to change your avatar."));
        return;
    }
    notice(t("Đang tải ảnh đại diện lên…", "Uploading your avatar…"));
    const QUrl url(fileUrlOrPath);
    const QString path = url.isLocalFile() ? url.toLocalFile() : fileUrlOrPath;
    s->uploadProfileAvatar(path, whileCurrent([this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) {
            failNotice("Không đổi được ảnh đại diện: ", "Couldn't change your avatar: ", error, code);
            return;
        }
        refreshMyAvatar("Đã đổi ảnh đại diện.", "Avatar changed.");
    }));
}

void UserProfile::refreshMyAvatar(const QString& doneVi, const QString& doneEn) {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchAccountInfo(whileCurrent([this, doneVi, doneEn](bool ok, const QJsonValue& data, const QString&, int) {
        const QString avatar = ok ? data.toObject().value("profile").toObject().value("avatar").toString() : QString();
        if (!avatar.isEmpty()) {
            m_mine.avatar = avatar;
            if (m_shown.userId == m_hooks.account().uid) m_shown.avatar = avatar;
            emit myAvatarChanged(avatar);
            emit myProfileChanged();
            emit changed();
        }
        notice(t(doneVi, doneEn));
    }));
}

void UserProfile::loadMyAvatarHistory() {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchAvatarList(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        m_myAvatarHistory.clear();
        if (ok) {
            const QJsonArray photos = data.toObject().value("photos").toArray();
            for (const QJsonValue& v : photos) {
                const QJsonObject p = v.toObject();
                m_myAvatarHistory.append(QVariantMap{
                    {"photoId", p.value("photoId").toString()},
                    {"thumb", p.value("thumbnail").toString()},
                    {"url", p.value("url").toString()},
                });
            }
        }
        emit myAvatarHistoryChanged();
    }));
}

void UserProfile::reuseMyAvatar(const QString& photoId) {
    ZaloSession* s = session();
    if (photoId.isEmpty() || !s) return;
    s->reuseAvatar(photoId, whileCurrent([this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) {
            failNotice("Không thể đặt lại ảnh đại diện: ", "Couldn't set avatar: ", error, code);
            return;
        }
        refreshMyAvatar("Đã cập nhật ảnh đại diện", "Avatar updated");
        loadMyAvatarHistory();
    }));
}

void UserProfile::deleteMyAvatar(const QString& photoId) {
    ZaloSession* s = session();
    if (photoId.isEmpty() || !s) return;
    s->deleteAvatarPhotos({photoId}, whileCurrent([this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) {
            failNotice("Không thể xóa ảnh: ", "Couldn't delete photo: ", error, code);
            return;
        }
        loadMyAvatarHistory();
    }));
}

Views::QrCodeView* UserProfile::myQr() {
    if (!m_myQr) {
        m_myQr = new Views::QrCodeView(this);
        m_myQr->setBrandStyle();
    }
    return m_myQr;
}

void UserProfile::syncMyQrAvatar() {
    if (!m_myQr) return;
    const Account me = m_hooks.account ? m_hooks.account() : Account{};
    const QString uid = !m_mine.userId.isEmpty() ? m_mine.userId : me.uid;
    const QString name = !m_mine.displayName.isEmpty() ? m_mine.displayName : me.name;
    const QString avatarUrl = !m_mine.avatar.isEmpty() ? m_mine.avatar : me.avatar;

    QImage avatar;
    if (!avatarUrl.isEmpty()) {
        if (avatarUrl.startsWith(QLatin1String("file:"))) {
            avatar = QImage(QUrl(avatarUrl).toLocalFile());
        } else if (QFile::exists(avatarUrl)) {
            avatar = QImage(avatarUrl);
        } else if (UrlPolicy::isWebUrl(QUrl(avatarUrl))) {
            const QString local = Platform::AvatarImageProvider::resolveLocalMedia(avatarUrl);
            if (!local.isEmpty()) avatar = QImage(local);
            if (avatar.isNull()) {
                const QString cached = QDir(Platform::AvatarImageProvider::cacheDirectory())
                                           .filePath(Platform::AvatarImageProvider::cacheKey(QUrl(avatarUrl)));
                if (QFile::exists(cached)) avatar = QImage(cached);
            }
        }
    }
    if (!avatar.isNull()) {
        m_myQrAvatarUrl = avatarUrl;
        m_myQr->setCenterAvatar(avatar);
        return;
    }

    const QColor fill = Platform::ThemeManager::s_instance ? Platform::ThemeManager::s_instance->avatarFillColor(uid)
                                                           : QColor(QStringLiteral("#1D4ED8"));
    m_myQr->setCenterAvatar(Platform::QrImageProvider::initialsAvatar(name, fill));
    if (UrlPolicy::isWebUrl(QUrl(avatarUrl)) && m_myQrAvatarUrl != avatarUrl) {
        m_myQrAvatarUrl = avatarUrl;
        fetchMyQrAvatar(avatarUrl);
    }
}

void UserProfile::fetchMyQrAvatar(const QString& url) {
    constexpr qint64 kMaxAvatarBytes = 2LL * 1024 * 1024;
    const QUrl target = UrlPolicy::upgradeToHttps(QUrl(url));
    if (!UrlPolicy::isWebUrl(target)) return;
    if (!m_qrNet) m_qrNet = new SafeNetworkAccessManager(this);
    QPointer<UserProfile> self(this);
    const auto onReply = whileCurrent([this, url, kMaxAvatarBytes](QNetworkReply* reply) {
        reply->deleteLater();
        if (!m_myQr || m_myQrAvatarUrl != url) return;
        const QByteArray bytes = reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
        QImage image;
        if (!bytes.isEmpty() && bytes.size() <= kMaxAvatarBytes && Media::MediaUtils::isAllowedImageBytes(bytes))
            image.loadFromData(bytes);
        if (!image.isNull()) m_myQr->setCenterAvatar(image);
    });
    startGuardedGet(
        [self](const QUrl& next) -> QNetworkReply* {
            if (!self || !self->m_qrNet) return nullptr;
            QNetworkRequest request(next);
            request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
            request.setTransferTimeout(10000);
            return self->m_qrNet->get(request);
        },
        target, 0,
        [onReply, kMaxAvatarBytes](QNetworkReply* reply) {
            connect(reply, &QNetworkReply::readyRead, reply, [reply, kMaxAvatarBytes]() {
                if (reply->bytesAvailable() > kMaxAvatarBytes) reply->abort();
            });
            connect(reply, &QNetworkReply::finished, reply, [onReply, reply]() { onReply(reply); });
        },
        [](const QString&, QNetworkReply::NetworkError) {});
}

void UserProfile::loadMyQr() {
    ZaloSession* s = session();
    const QString uid = m_hooks.account ? m_hooks.account().uid : QString();
    if (!s || uid.isEmpty()) return;
    myQr();
    syncMyQrAvatar();
    s->fetchUserQr({uid}, whileCurrent([this, uid](bool ok, const QJsonValue& data, const QString&, int) {
        if (!m_myQr) return;
        const QString value = ok ? data.toObject().value(uid).toString() : QString();
        if (value.startsWith(QLatin1String("http://")) || value.startsWith(QLatin1String("https://"))) {
            fetchMyQrImage(value);
        } else {
            m_myQr->setText(value);
        }
    }));
}

void UserProfile::fetchMyQrImage(const QString& url) {
    constexpr qint64 kMaxQrBytes = 2LL * 1024 * 1024;
    const auto fail = whileCurrent([this]() {
        notice(t("Không tải được mã QR", "Couldn't load the QR code"));
    });
    const QUrl target = UrlPolicy::upgradeToHttps(QUrl(url));
    if (!UrlPolicy::isWebUrl(target)) {
        fail();
        return;
    }
    if (!m_qrNet) m_qrNet = new SafeNetworkAccessManager(this);
    QPointer<UserProfile> self(this);
    const auto onReply = whileCurrent([this, fail, kMaxQrBytes](QNetworkReply* reply) {
        reply->deleteLater();
        if (!m_myQr) return;
        const QByteArray bytes = reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
        QImage image;
        if (!bytes.isEmpty() && bytes.size() <= kMaxQrBytes && Media::MediaUtils::isAllowedImageBytes(bytes))
            image.loadFromData(bytes);
        if (image.isNull()) fail();
        else m_myQr->setImage(image);
    });
    startGuardedGet(
        [self](const QUrl& next) -> QNetworkReply* {
            if (!self || !self->m_qrNet) return nullptr;
            QNetworkRequest request(next);
            request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
            request.setTransferTimeout(10000);
            return self->m_qrNet->get(request);
        },
        target, 0,
        [onReply, kMaxQrBytes](QNetworkReply* reply) {
            connect(reply, &QNetworkReply::readyRead, reply, [reply, kMaxQrBytes]() {
                if (reply->bytesAvailable() > kMaxQrBytes) reply->abort();
            });
            connect(reply, &QNetworkReply::finished, reply, [onReply, reply]() { onReply(reply); });
        },
        [fail](const QString&, QNetworkReply::NetworkError) { fail(); });
}

QImage UserProfile::myQrImage() {
    const QString url = myQr()->imageUrl();
    if (url.isEmpty()) return {};
    Platform::QrImageProvider provider;
    QSize size;
    return provider.requestImage(url.mid(QStringLiteral("image://qr/").size()), &size, QSize(1024, 1024));
}

bool UserProfile::saveMyQrPng() {
    const QImage image = myQrImage();
    if (image.isNull()) {
        notice(t("Chưa có mã QR để tải về", "No QR code to save yet"));
        return false;
    }
    const QString dir = m_hooks.downloadDir ? m_hooks.downloadDir() : QString();
    if (dir.isEmpty()) {
        notice(t("Không lưu được mã QR", "Couldn't save the QR code"));
        return false;
    }
    const QString path = Fs::FileUtils::uniqueFilePath(dir, QStringLiteral("zalo-qr.png"));
    if (!image.save(path, "PNG")) {
        notice(t("Không lưu được mã QR", "Couldn't save the QR code"));
        return false;
    }
    notice(t("Đã lưu mã QR vào thư mục tải về", "QR code saved to the downloads folder"));
    return true;
}

bool UserProfile::shareMyQr() {
    const QImage image = myQrImage();
    if (image.isNull()) {
        notice(t("Chưa có mã QR để chia sẻ", "No QR code to share yet"));
        return false;
    }
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/qr");
    if (!QDir().mkpath(dir)) return false;
    const QString path = dir + QStringLiteral("/zalo-qr.png");
    if (!image.save(path, "PNG")) {
        notice(t("Không chuẩn bị được mã QR để chia sẻ", "Couldn't prepare the QR code to share"));
        return false;
    }
    if (m_hooks.openQrForward) m_hooks.openQrForward(path);
    return true;
}

bool UserProfile::copyMyQrImage() {
    const QImage image = myQrImage();
    if (image.isNull()) {
        notice(t("Chưa có mã QR để sao chép", "No QR code to copy yet"));
        return false;
    }
    if (QClipboard* clipboard = QGuiApplication::clipboard()) clipboard->setImage(image);
    notice(t("Đã sao chép ảnh mã QR", "QR image copied"));
    return true;
}

}
