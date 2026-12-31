#include "zalo_session.h"
#include "base/json_view.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace Zalos::Core::Network {

void ZaloSession::fetchFriends(Callback cb) {
    apiGet("profile", "/api/social/friend/getfriends",
           {{"incInvalid", 1}, {"page", 1}, {"count", 20000}, {"avatar_size", 120}, {"actiontime", 0}, {"imei", m_imei}},
           cb);
}

void ZaloSession::fetchUserInfo(const QStringList& userIds, Callback cb) {
    QJsonArray ids;
    for (const QString& id : userIds) ids.append(id.contains('_') ? id : id + "_0");
    apiPost("profile", "/api/social/friend/getprofiles/v2",
            {{"phonebook_version", m_extraVer.value("phonebook").toVariant().toLongLong()},
             {"friend_pversion_map", ids},
             {"avatar_size", 120},
             {"language", m_language},
             {"show_online_status", 1},
             {"imei", m_imei}},
            cb);
}

QString ZaloSession::normalizePhoneForSearch(const QString& phone) {
    const QString trimmed = phone.trimmed();
    const bool hadPlus = trimmed.startsWith(QLatin1Char('+'));
    bool hadInternationalPrefix = false;
    QString digits;
    digits.reserve(trimmed.size());
    for (const QChar ch : trimmed) {
        if (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) digits.append(ch);
    }
    if (!hadPlus && digits.startsWith(QLatin1String("00")) && digits.size() > 11) {
        digits.remove(0, 2);
        hadInternationalPrefix = true;
    }
    if (digits.startsWith(QLatin1String("840")) && digits.size() == 12) {
        return QStringLiteral("84") + digits.mid(3);
    }
    if (!hadPlus && !hadInternationalPrefix && digits.startsWith(QLatin1Char('0')) && digits.size() >= 9 && digits.size() <= 11) {
        return QStringLiteral("84") + digits.mid(1);
    }
    if (!hadPlus && !hadInternationalPrefix && !digits.startsWith(QLatin1Char('0')) && digits.size() == 9) {
        return QStringLiteral("84") + digits;
    }
    return digits;
}

void ZaloSession::findUserByPhone(const QString& phone, Callback cb) {
    const QString normalized = normalizePhoneForSearch(phone);
    apiGet("friend", "/api/friend/profile/get",
           {{"phone", normalized}, {"avatar_size", 120}, {"language", m_language}, {"imei", m_imei}, {"reqSrc", 40}},
           cb);
}

void ZaloSession::sendFriendRequest(const QString& userId, const QString& message, Callback cb) {
    apiPost("friend", "/api/friend/sendreq",
            {{"toid", userId},
             {"msg", message},
             {"reqsrc", 30},
             {"imei", m_imei},
             {"language", m_language},
             {"srcParams", compactJson({{"uidTo", userId}})}},
            cb);
}

void ZaloSession::fetchFriendOnlines(Callback cb) {
    apiGet("profile", "/api/social/friend/onlines", {{"imei", m_imei}}, cb);
}

void ZaloSession::fetchLastOnline(const QString& userId, Callback cb) {
    apiGet("profile", "/api/social/profile/lastOnline", {{"uid", userId}, {"conv_type", 1}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchProfileRank(const QString& userId, Callback cb) {
    apiGet("profile", "/api/social/profile/getrank", {{"profile_id", userId}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchLabels(Callback cb) {
    apiGet("label", "/api/convlabel/get", {{"imei", m_imei}}, cb);
}

void ZaloSession::updateLabels(const QJsonArray& labelData, qint64 version, Callback cb) {
    apiPost("label", "/api/convlabel/update",
            {{"labelData", QString::fromUtf8(QJsonDocument(labelData).toJson(QJsonDocument::Compact))},
             {"version", version},
             {"imei", m_imei}},
            cb);
}

void ZaloSession::fetchFriendRecommendations(Callback cb) {
    apiGet("friend", "/api/friend/recommendsv2/list", {{"imei", m_imei}}, cb);
}

void ZaloSession::removeFriendRecommendation(const QString& userId, int source, int type, Callback cb) {
    apiPost("friend", "/api/friend/recommendsv2/remove", {{"uid", userId}, {"src", source}, {"type", type}}, cb);
}

void ZaloSession::acceptFriendRequest(const QString& userId, Callback cb) {
    apiPost("friend", "/api/friend/accept", {{"fid", userId}, {"language", m_language}}, cb);
}

void ZaloSession::rejectFriendRequest(const QString& userId, Callback cb) {
    apiPost("friend", "/api/friend/reject", {{"fid", userId}}, cb);
}

void ZaloSession::fetchSentFriendRequests(Callback cb) {
    apiGet("friend", "/api/friend/requested/list", {{"imei", m_imei}}, cb, true);
}

void ZaloSession::undoFriendRequest(const QString& userId, Callback cb) {
    apiPost("friend", "/api/friend/undo", {{"fid", userId}}, cb);
}

void ZaloSession::fetchFriendRequestStatus(const QString& userId, Callback cb) {
    apiGet("friend", "/api/friend/reqstatus", {{"fid", userId}, {"imei", m_imei}}, cb);
}

void ZaloSession::findUserByUsername(const QString& username, Callback cb) {
    apiGet("friend", "/api/friend/search/by-user-name", {{"user_name", username}, {"avatar_size", 120}}, cb);
}

void ZaloSession::fetchAvatarList(Callback cb) {
    apiGet("profile", "/api/social/avatar-list",
           {{"page", 1}, {"albumId", "0"}, {"count", 50}, {"imei", m_imei}}, cb);
}

void ZaloSession::reuseAvatar(const QString& photoId, Callback cb) {
    apiGet("profile", "/api/social/reuse-avatar",
           {{"photoId", photoId}, {"isPostSocial", 0}, {"imei", m_imei}}, cb);
}

void ZaloSession::deleteAvatarPhotos(const QStringList& photoIds, Callback cb) {
    QJsonArray delPhotos;
    for (const QString& id : photoIds) delPhotos.append(QJsonObject{{"photoId", id}});
    const QString delJson = QString::fromUtf8(QJsonDocument(delPhotos).toJson(QJsonDocument::Compact));
    apiGet("profile", "/api/social/del-avatars", {{"delPhotos", delJson}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchAliasList(int page, int count, Callback cb) {
    const QJsonObject v1Params{{"page", page}, {"count", count}, {"imei", m_imei}};
    apiGet("alias", "/api/alias/list/v2", {{"page", page}, {"count", count}, {"src", -1}, {"imei", m_imei}},
           [this, v1Params, cb](bool ok, const QJsonValue& data, const QString& error, int errorCode) {
               if (ok && data.toObject().value("items").isArray()) {
                   cb(ok, data, error, errorCode);
                   return;
               }
               apiGet("alias", "/api/alias/list", v1Params, cb);
           });
}

void ZaloSession::changeFriendAlias(const QString& friendId, const QString& alias, Callback cb) {
    const QJsonObject params{
        {"friendId", friendId},
        {"alias", alias},
        {"imei", m_imei}
    };
    apiGet("alias", "/api/alias/update", params, cb);
}

void ZaloSession::removeFriendAlias(const QString& friendId, Callback cb) {
    apiGet("alias", "/api/alias/remove", {{"friendId", friendId}}, cb);
}

void ZaloSession::fetchMiniProfiles(const QStringList& userIds, Callback cb) {
    QJsonArray ids;
    for (const QString& id : userIds) ids.append(id);
    apiPost("profile", "/api/social/friend/getminiprofiles",
            {{"friend_ids", ids}, {"avatar_size", 120}, {"incInvalid", 1}, {"srcReq", -1}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchFullAvatar(const QString& userId, Callback cb) {
    apiGet("profile", "/api/social/profile/avatar", {{"fid", userId}, {"imei", m_imei}}, cb);
}

void ZaloSession::setFeedBlocked(const QString& userId, bool blocked, Callback cb) {
    apiPost("friend", "/api/friend/feed/block", {{"fid", userId}, {"isBlockFeed", blocked ? 1 : 0}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchUserQr(const QStringList& userIds, Callback cb) {
    apiPost("friend", "/api/friend/mget-qr", {{"fids", QJsonArray::fromStringList(userIds)}}, cb);
}

void ZaloSession::updateProfile(const QString& name, int gender, const QString& dob, Callback cb) {
    const QJsonObject profileObj{
        {"name", name},
        {"gender", gender},
        {"dob", dob}
    };
    const QJsonObject params{
        {"profile", QString::fromUtf8(QJsonDocument(profileObj).toJson(QJsonDocument::Compact))},
        {"biz", QStringLiteral("{}")},
        {"language", m_language}
    };
    apiPost("profile", "/api/social/profile/update", params, cb);
}

void ZaloSession::updateProfileBio(const QString& status, Callback cb) {
    const QJsonObject params{
        {"status", status}
    };
    apiPost("profile", "/api/social/profile/status", params, cb);
}

void ZaloSession::blockUser(const QString& userId, Callback cb) {
    const QJsonObject params{
        {"fid", userId},
        {"imei", m_imei}
    };
    apiPost("friend", "/api/friend/block", params, cb);
}

void ZaloSession::unblockUser(const QString& userId, Callback cb) {
    const QJsonObject params{
        {"fid", userId},
        {"imei", m_imei}
    };
    apiPost("friend", "/api/friend/unblock", params, cb);
}

void ZaloSession::fetchBlockedUsers(int page, int count, Callback cb) {
    apiGet("friend", "/api/friend/blocklistv2",
           {{"page", qMax(1, page)}, {"count", qBound(1, count, 100)}, {"avatar", 75}}, cb);
}

void ZaloSession::removeFriend(const QString& userId, Callback cb) {
    const QJsonObject params{
        {"fid", userId},
        {"imei", m_imei}
    };
    apiPost("friend", "/api/friend/remove", params, cb);
}

void ZaloSession::fetchRelatedFriendGroups(const QStringList& friendIds, Callback cb) {
    QJsonArray ids;
    for (const QString& fid : friendIds) ids.append(fid);
    apiPost("friend", "/api/friend/group/related", QJsonObject{
        {"friend_ids", QString::fromUtf8(QJsonDocument(ids).toJson(QJsonDocument::Compact))},
        {"imei", m_imei},
    }, cb);
}

void ZaloSession::sendReport(const QString& threadId, bool isGroup, int reason, const QString& content, Callback cb) {
    if (isGroup) {
        QJsonObject params{
            {"uidTo", threadId},
            {"type", 14},
            {"reason", reason},
            {"content", reason == 0 ? content : QString()},
            {"imei", m_imei},
        };
        apiPost("profile", "/api/social/profile/reportabuse", params, cb);
    } else {
        QJsonObject params{
            {"idTo", threadId},
            {"objId", QStringLiteral("person.profile")},
            {"reason", QString::number(reason)},
            {"imei", m_imei},
        };
        if (reason == 0 && !content.isEmpty()) params["content"] = content;
        apiPost("profile", "/api/report/abuse-v2", params, cb);
    }
}

void ZaloSession::fetchBizAccount(const QString& fid, Callback cb) {
    apiPost("profile", "/api/social/friend/get-bizacc", {{"fid", fid}}, std::move(cb));
}

void ZaloSession::fetchCatalogList(int page, int limit, Callback cb) {
    apiPost("catalog", "/api/prodcatalog/catalog/list",
            {{"version_list_catalog", 0}, {"limit", limit}, {"last_product_id", -1}, {"page", page}},
            std::move(cb));
}

void ZaloSession::createCatalog(const QString& name, Callback cb) {
    apiPost("catalog", "/api/prodcatalog/catalog/create",
            {{"catalog_name", name}, {"catalog_photo", QString()}}, std::move(cb));
}

void ZaloSession::deleteCatalog(const QString& catalogId, Callback cb) {
    apiPost("catalog", "/api/prodcatalog/catalog/delete", {{"catalog_id", catalogId}}, std::move(cb));
}

void ZaloSession::registerCatalog(bool enable, Callback cb) {
    apiPost("catalog", "/api/prodcatalog/catalog/register", {{"enable", enable ? 1 : 0}}, std::move(cb));
}

void ZaloSession::fetchProductCatalogList(const QString& catalogId, int page, int limit, const QString& lastProductId,
                                          Callback cb) {
    const QJsonValue last = lastProductId.isEmpty() ? QJsonValue(-1) : QJsonValue(lastProductId);
    apiPost("catalog", "/api/prodcatalog/product/list",
            {{"catalog_id", catalogId}, {"limit", limit}, {"version_catalog", 0},
             {"last_product_id", last}, {"page", page}},
            std::move(cb));
}

void ZaloSession::createProductCatalog(const QString& catalogId, const QString& name, const QString& price,
                                         const QString& description, const QStringList& photos, Callback cb) {
    apiPost("catalog", "/api/prodcatalog/product/create",
            {{"product_name", name}, {"price", price}, {"description", description},
             {"product_photos", QJsonArray::fromStringList(photos)}, {"catalog_id", catalogId},
             {"currency_unit", QStringLiteral("₫")}, {"create_time", QDateTime::currentMSecsSinceEpoch()}},
            std::move(cb));
}

void ZaloSession::updateProductCatalog(const QString& catalogId, const QString& productId, const QString& name,
                                         const QString& price, const QString& description, const QStringList& photos,
                                         qint64 createTime, Callback cb) {
    apiPost("catalog", "/api/prodcatalog/product/update",
            {{"product_id", productId}, {"product_name", name}, {"price", price}, {"description", description},
             {"product_photos", QJsonArray::fromStringList(photos)}, {"catalog_id", catalogId},
             {"currency_unit", QStringLiteral("₫")},
             {"create_time", createTime > 0 ? createTime : QDateTime::currentMSecsSinceEpoch()}},
            std::move(cb));
}

void ZaloSession::deleteProductCatalog(const QString& catalogId, const QStringList& productIds, Callback cb) {
    apiPost("catalog", "/api/prodcatalog/product/mdelete",
            {{"product_ids", QJsonArray::fromStringList(productIds)}, {"catalog_id", catalogId}},
            std::move(cb));
}

void ZaloSession::searchStickers(const QString& keyword, Callback cb) {
    apiGet("sticker", "/api/message/sticker/suggest/stickers",
           {{"keyword", keyword}, {"gif", 1}, {"guggy", 0}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchStickerSuggestKeywords(Callback cb) {
    apiGet("sticker", "/api/message/sticker/suggest/keywords", {{"imei", m_imei}}, cb);
}

void ZaloSession::fetchStickerDetail(qint64 stickerId, Callback cb) {
    apiGet("sticker", "/api/message/sticker/sticker_detail", {{"sid", stickerId}}, cb);
}

void ZaloSession::fetchAiStickers(Callback cb) {
    apiGet("sticker", "/api/message/sticker/ai/list", {{"imei", m_imei}}, cb);
}

void ZaloSession::fetchStickerCategories(Callback cb) {
    sendApi("sticker", "/api/message/sticker/category/list/v2", false, {}, cb, {{"__raw_params", QString()}}, -1);
}

void ZaloSession::fetchPersonalStickerList(Callback cb) {
    apiGet("sticker", "/api/message/sticker/personalized/list", {{"imei", m_imei}}, cb);
}

void ZaloSession::fetchStickerCategoryDetail(int cateId, Callback cb) {
    apiGet("sticker", "/api/message/sticker/category/detail", {{"cid", cateId}}, cb);
}

void ZaloSession::updatePersonalStickers(int version, const QList<int>& cates, Callback cb) {
    QJsonArray arr;
    for (int id : cates) arr.append(id);
    apiGet("sticker", "/api/message/sticker/personalized/update",
           {{"version", version}, {"sticker_cates", arr}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchStickerSuggestions(Callback cb) {
    apiGet("sticker", "/api/message/sticker/suggestion", {{"imei", m_imei}}, cb);
}

void ZaloSession::fetchCategoryStickers(qint64 cateId, Callback cb) {
    sendApi("sticker", "/api/message/sticker/category/sticker_detail", false, {}, cb,
            {{"__raw_params", QStringLiteral("{\"cid\":\"%1\"}").arg(cateId)}}, -1);
}

void ZaloSession::searchStickerIds(const QString& keyword, int limit, Callback cb) {
    apiGet("sticker", "/api/message/sticker/search",
           {{"keyword", keyword}, {"limit", limit}, {"srcType", 0}, {"imei", m_imei}}, cb);
}

void ZaloSession::fetchBankList(Callback cb) {
    apiGet("zimsg", "/api/transfer/conf", QJsonObject{}, cb);
}

void ZaloSession::fetchBankAccounts(int page, int limit, Callback cb) {
    apiGet("zimsg", "/api/transfer/list", QJsonObject{
        {"page", page},
        {"limit", limit},
    }, cb);
}

void ZaloSession::createBankAccount(int binBank, const QString& numAccBank, const QString& nameAccBank, Callback cb) {
    apiPost("zimsg", "/api/transfer/create", QJsonObject{
        {"bin", binBank},
        {"bank_number", numAccBank},
        {"holder_name", nameAccBank.trimmed().toUpper()},
        {"language", "vi"},
    }, cb);
}

void ZaloSession::updateBankAccount(int accountId, int binBank, const QString& numAccBank, const QString& nameAccBank, Callback cb) {
    apiPost("zimsg", "/api/transfer/update", QJsonObject{
        {"account_id", accountId},
        {"bin", binBank},
        {"bank_number", numAccBank},
        {"holder_name", nameAccBank.trimmed().toUpper()},
        {"language", "vi"},
    }, cb);
}

void ZaloSession::deleteBankAccount(int accountId, bool isDefault, Callback cb) {
    apiPost("zimsg", "/api/transfer/delete", QJsonObject{
        {"account_id", accountId},
        {"is_default", isDefault},
        {"language", "vi"},
    }, cb);
}

void ZaloSession::sendBankCard(const QString& threadId, bool isGroup, int binBank, const QString& numAccBank,
                               const QString& nameAccBank, Callback cb, const QString& cliMsgId) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    apiPost("zimsg", "/api/transfer/card", QJsonObject{
        {"binBank", binBank},
        {"numAccBank", numAccBank},
        {"nameAccBank", nameAccBank.trimmed().isEmpty() ? QStringLiteral("---") : nameAccBank.trimmed().toUpper()},
        {"cliMsgId", cliMsgId.isEmpty() ? QString::number(now) : cliMsgId},
        {"tsMsg", now},
        {"destUid", threadId},
        {"destType", isGroup ? 1 : 0},
    }, cb);
}

}
