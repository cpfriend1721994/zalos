#include "sticker_store.h"

#include "ai_stickers.h"
#include "base/json_view.h"
#include "zalo_session.h"
#include "base/text_fold.h"

#include <QDateTime>
#include <QDir>
#include <QJsonObject>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QSaveFile>
#include <QThreadPool>
#include "base/app_settings.h"
#include <QStandardPaths>

#include <algorithm>
#include <memory>

namespace Zalos::Core::Network {

namespace {

constexpr int kMaxStickerInfo = 2000;
constexpr int kMaxStickerInFlight = 4;
constexpr int kPackHiddenFromStore = 5;
constexpr int kPackPrivate = 6;
constexpr int kPackExclusive = 7;

QByteArray packInfo(const QJsonObject& info) {
    return QJsonDocument(info).toJson(QJsonDocument::Compact);
}

bool writeStickerInfo(const QString& path, const QHash<QString, QByteArray>& info) {
    QByteArray json("{");
    for (auto it = info.cbegin(); it != info.cend(); ++it) {
        const QByteArray key = QJsonDocument(QJsonArray{it.key()}).toJson(QJsonDocument::Compact);
        if (json.size() > 1) json += ',';
        json += key.sliced(1, key.size() - 2) + ':' + it.value();
    }
    json += '}';
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(json);
    return f.commit();
}

QJsonObject packOf(const QJsonValue& detail) {
    const QJsonObject root = detail.toObject();
    return root.value("cate").isObject() ? root.value("cate").toObject() : root;
}

}

QVariantMap StickerStore::describe(const QJsonObject& d) {
    const QString id = jsonIdText(d.value("id").isUndefined() ? d.value("sticker_id") : d.value("id"));
    if (id.isEmpty() || id == "0") return {};
    const QString still = d.value("stickerUrl").toString();
    const QString sprite = d.value("stickerSpriteUrl").toString();
    const QString webp = d.value("stickerWebpUrl").toString();
    const int ext = d.value("ext").toInt();
    const int frames = d.value("totalFrames").toInt();
    QString animated;
    if (ext == kExtWebp && !sprite.isEmpty()) animated = sprite;
    else if (!webp.isEmpty()) animated = webp;
    const bool useSprite = animated.isEmpty() && frames > 1 && !sprite.isEmpty();
    return {{"id", id},
            {"cateId", d.value("cateId").isUndefined() ? d.value("cate_id").toVariant() : d.value("cateId").toVariant()},
            {"type", d.value("type").toInt()},
            {"url", still.isEmpty() ? (animated.isEmpty() ? sprite : animated) : still},
            {"animatedUrl", animated},
            {"spriteUrl", useSprite ? sprite : QString()},
            {"frames", useSprite ? frames : 1},
            {"duration", qBound(30, d.value("duration").toInt(100), 2000)},
            {"text", d.value("text").toString()}};
}

QJsonArray StickerStore::stickerArray(const QJsonValue& data) {
    if (data.isArray()) return data.toArray();
    const QJsonObject o = data.toObject();
    for (const char* key : {"stickers", "data", "sticker", "items"}) {
        if (o.value(key).isArray()) return o.value(key).toArray();
    }
    for (auto it = o.begin(); it != o.end(); ++it) {
        if (it.value().isArray()) return it.value().toArray();
    }
    return {};
}

StickerStore::StickerStore(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(2000);
    connect(&m_saveTimer, &QTimer::timeout, this, &StickerStore::saveCache);
    connect(this, &StickerStore::stickersChanged, this, &StickerStore::packChanged);
    connect(this, &StickerStore::categoriesChanged, this, &StickerStore::packChanged);
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    setCacheFile(dir.isEmpty() ? QString() : dir + "/sticker-info.json");
}

StickerStore::~StickerStore() {
    if (!m_saveTimer.isActive()) return;
    m_saveTimer.stop();
    if (!m_cacheFile.isEmpty() && !m_info.isEmpty()) writeStickerInfo(m_cacheFile, m_info);
}

void StickerStore::setCacheFile(const QString& path) {
    if (m_saveTimer.isActive()) saveCache();
    m_cacheFile = path;
    m_info.clear();
    m_infoOrder.clear();
    m_infoUnsaved = false;
    m_cacheLoaded = false;
}

void StickerStore::ensureCacheLoaded() const {
    if (m_cacheLoaded) return;
    m_cacheLoaded = true;
    loadCache();
}

QVariantMap StickerStore::info(const QString& stickerId) const {
    ensureCacheLoaded();
    const auto it = m_info.constFind(stickerId);
    return it == m_info.cend() ? QVariantMap() : QJsonDocument::fromJson(*it).object().toVariantMap();
}

void StickerStore::loadCache() const {
    if (m_cacheFile.isEmpty()) return;
    QFile f(m_cacheFile);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    for (auto it = o.begin(); it != o.end() && m_info.size() < kMaxStickerInfo; ++it) {
        m_info.insert(it.key(), packInfo(it.value().toObject()));
        m_infoOrder.append(it.key());
    }
}

void StickerStore::saveCache() {
    ensureCacheLoaded();
    m_saveTimer.stop();
    if (m_cacheFile.isEmpty()) return;
    m_infoUnsaved = false;
    QThreadPool::globalInstance()->start([path = m_cacheFile, info = m_info]() { writeStickerInfo(path, info); });
}

void StickerStore::releaseInfo() {
    QHash<int, QVariantList>{}.swap(m_byCategory);
    if (m_info.isEmpty() || m_cacheFile.isEmpty()) return;
    if (m_infoUnsaved || !QFile::exists(m_cacheFile)) {
        m_saveTimer.stop();
        if (!writeStickerInfo(m_cacheFile, m_info)) return;
        m_infoUnsaved = false;
    }
    m_info = {};
    m_infoOrder = {};
    m_cacheLoaded = false;
}

void StickerStore::trimMemory() {
    releaseInfo();
    m_recentCache.clear();
    m_recentUid.clear();
    if (m_query.isEmpty() && !m_stickers.isEmpty()) {
        QVariantList{}.swap(m_stickers);
        emit stickersChanged();
    }
}

void StickerStore::remember(const QVariantMap& info) {
    ensureCacheLoaded();
    const QString id = info.value("id").toString();
    if (id.isEmpty()) return;
    const QByteArray packed = packInfo(QJsonObject::fromVariantMap(info));
    if (m_info.value(id) == packed) return;
    if (!m_info.contains(id)) {
        if (m_info.size() >= kMaxStickerInfo && !m_infoOrder.isEmpty()) m_info.remove(m_infoOrder.takeFirst());
        m_infoOrder.append(id);
    }
    m_info.insert(id, packed);
    m_infoUnsaved = true;
    m_saveTimer.start();
}

void StickerStore::busy(int delta) {
    const bool was = loading();
    m_loading = qMax(0, m_loading + delta);
    if (was != loading()) emit loadingChanged();
}

QVariantList StickerStore::recent() const {
    const QString uid = m_hooks.account ? m_hooks.account() : QString();
    if (uid.isEmpty()) return {};
    if (uid != m_recentUid) {
        m_recentUid = uid;
        AppSettings::Scope settings;
        m_recentCache = QJsonDocument::fromJson(settings.value("stickers/recent/" + uid).toByteArray()).array().toVariantList();
    }
    return m_recentCache;
}

QString StickerStore::currentCategoryName() const {
    if (!m_query.isEmpty()) return QString();
    if (m_current == kRecentId) return tr("Gần đây");
    if (m_current == kAiId) return QStringLiteral("Zalo AI Sticker");
    return m_catalog.value(m_current).value(QStringLiteral("name")).toString();
}

QVariantList StickerStore::categories() const {
    QVariantList out;
    QList<int> seen;
    auto entryFor = [this](int id) {
        QVariantMap c = m_catalog.value(id);
        if (c.isEmpty()) c = {{"id", id}, {"name", QString()}, {"iconUrl", QString()}};
        if (c.value("iconUrl").toString().isEmpty() && !m_byCategory.value(id).isEmpty())
            c.insert("iconUrl", m_byCategory.value(id).first().toMap().value("url"));
        return c;
    };
    if (!recent().isEmpty())
        out.append(QVariantMap{{"id", kRecentId}, {"name", tr("Gần đây")}, {"iconUrl", QString()}});
    if (!m_ai.isEmpty())
        out.append(QVariantMap{{"id", kAiId}, {"name", QStringLiteral("Zalo AI Sticker")}, {"iconUrl", m_ai.first().toMap().value("url")}});
    for (int id : m_personal) {
        if (seen.contains(id)) continue;
        seen.append(id);
        out.append(entryFor(id));
    }
    for (int id : m_catalogOrder) {
        if (seen.contains(id) || m_excludedCates.contains(id)) continue;
        seen.append(id);
        out.append(entryFor(id));
    }
    return out;
}

void StickerStore::setStickers(int cateId, const QVariantList& list, const QString& query) {
    m_current = cateId;
    m_stickers = list;
    m_query = query;
    emit stickersChanged();
}

void StickerStore::refreshPersonal() {
    ZaloSession* s = session();
    if (!s || m_personalSaves > 0) return;
    const quint64 edit = m_personalEdit;
    busy(1);
    s->fetchPersonalStickerList(whileCurrent([this, edit](bool ok, const QJsonValue& data, const QString&, int) {
        busy(-1);
        const QJsonObject list = data.toObject();
        const bool complete = list.value(QStringLiteral("sticker_cates")).isArray() || list.contains(QStringLiteral("version"));
        if (ok && complete && edit == m_personalEdit) applyPersonal(list);
    }));
}

void StickerStore::refreshAi() {
    const bool fresh = m_aiExpiresAt > QDateTime::currentMSecsSinceEpoch();
    if (fresh) return;
    if (!m_ai.isEmpty()) {
        m_ai.clear();
        if (m_current == kAiId) setStickers(kRecentId, recent());
        emit categoriesChanged();
    }
    ZaloSession* s = session();
    if (!s || m_aiLoading) return;
    m_aiLoading = true;
    s->fetchAiStickers(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        m_aiLoading = false;
        if (!ok) return;
        const QJsonObject o = data.toObject();
        m_ai = AiStickers::fromList(o.value("stickers").toArray());
        m_aiExpiresAt = AiStickers::expiryOf(o.value("expired_time"), QDateTime::currentMSecsSinceEpoch());
        if (!m_ai.isEmpty()) emit categoriesChanged();
    }));
}

void StickerStore::load() {
    refreshAi();
    if (m_loaded) {
        if (m_query.isEmpty()) selectCategory(m_current);
        return;
    }
    ZaloSession* s = session();
    if (!s) {
        setStickers(kRecentId, recent());
        return;
    }
    m_loaded = true;
    setStickers(kRecentId, recent());
    refreshPersonal();
    busy(1);
    s->fetchStickerCategories(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) {
            busy(-1);
            return;
        }
        const QJsonObject o = data.toObject();
        m_excludedCates.clear();
        for (const QString& key : {QStringLiteral("exIds"), QStringLiteral("exCateIds")}) {
            for (const QJsonValue& v : o.value(key).toArray()) {
                const int id = v.toVariant().toInt();
                if (id > 0 && !m_excludedCates.contains(id)) m_excludedCates.append(id);
            }
        }
        const QJsonArray fallback = o.value("data").toArray();
        QString url = o.value("dataUrl").toString();
        if (url.startsWith(QStringLiteral("http://")))
            url.replace(0, 7, QStringLiteral("https://"));
        if (url.isEmpty() || !m_hooks.fetchBytes) {
            applyCatalog(fallback);
            busy(-1);
            return;
        }
        m_hooks.fetchBytes(url, whileCurrent([this, fallback](const QByteArray& bytes, const QString& error) {
            const QJsonArray cates = error.isEmpty() ? QJsonDocument::fromJson(bytes).array() : QJsonArray();
            applyCatalog(cates.isEmpty() ? fallback : cates);
            busy(-1);
        }));
    }));
}

void StickerStore::applyPersonal(const QJsonObject& data) {
    m_personalKnown = true;
    m_personal.clear();
    if (data.contains(QStringLiteral("version")))
        m_personalVersion = data.value(QStringLiteral("version")).toVariant().toInt();
    for (const QJsonValue& v : data.value("sticker_cates").toArray()) {
        const int id = v.toVariant().toInt();
        if (id > 0 && !m_personal.contains(id)) m_personal.append(id);
    }
    emit categoriesChanged();
    backfillCategories();
    if (m_current == kRecentId && m_stickers.isEmpty() && !m_personal.isEmpty()) selectCategory(m_personal.first());
    if (m_query.isEmpty() && isPersonalCategory(m_current) && m_packProblems.value(m_current).closed) {
        m_packProblems.remove(m_current);
        selectCategory(m_current);
    }
}

void StickerStore::applyCatalog(const QJsonArray& cates) {
    for (const QJsonValue& v : cates) {
        const QJsonObject c = v.toObject();
        const int id = c.value("id").toVariant().toInt();
        if (id <= 0 || m_excludedCates.contains(id)) continue;
        QString iconUrl = c.value("iconUrl").toString();
        if (iconUrl.isEmpty()) iconUrl = c.value("thumbImg").toString();
        if (iconUrl.startsWith(QStringLiteral("http://")))
            iconUrl.replace(0, 7, QStringLiteral("https://"));
        if (iconUrl.isEmpty()) iconUrl = m_catalog.value(id).value(QStringLiteral("iconUrl")).toString();
        m_catalog.insert(id, {{"id", id}, {"name", c.value("name").toString()}, {"iconUrl", iconUrl}});
        if (!m_catalogOrder.contains(id)) m_catalogOrder.append(id);
    }
    emit categoriesChanged();
    backfillCategories();
    if (m_current == kRecentId && m_stickers.isEmpty() && recent().isEmpty()) {
        const QVariantList cats = categories();
        if (!cats.isEmpty()) selectCategory(cats.first().toMap().value("id").toInt());
    } else if (m_current != kRecentId && !m_catalog.value(m_current).isEmpty()) {
        emit stickersChanged();
    }
}

void StickerStore::backfillCategories() {
    ZaloSession* s = session();
    if (!s) return;
    for (int cid : m_personal) {
        if (cid <= 0 || m_catalog.contains(cid) || m_cateDetailInFlight.contains(cid)) continue;
        m_cateDetailInFlight.insert(cid);
        s->fetchStickerCategoryDetail(cid, whileCurrent([this, cid](bool ok, const QJsonValue& data, const QString&, int) {
            m_cateDetailInFlight.remove(cid);
            if (!ok) return;
            rememberPack(cid, packOf(data));
        }));
    }
}

bool StickerStore::rememberPack(int cateId, const QJsonObject& pack) {
    const QString name = pack.value("name").toString();
    QString iconUrl = pack.value("iconUrl").toString();
    if (iconUrl.isEmpty()) iconUrl = pack.value("thumbImg").toString();
    if (iconUrl.startsWith(QStringLiteral("http://")))
        iconUrl.replace(0, 7, QStringLiteral("https://"));
    if (iconUrl.isEmpty()) iconUrl = m_catalog.value(cateId).value(QStringLiteral("iconUrl")).toString();
    if (name.isEmpty() && iconUrl.isEmpty()) return false;
    m_catalog.insert(cateId, {{"id", cateId}, {"name", name}, {"iconUrl", iconUrl}});
    emit categoriesChanged();
    if (m_current == cateId) emit stickersChanged();
    return true;
}

void StickerStore::openPack(int cateId) {
    if (cateId <= 0) return;
    ++m_searchSeq;
    m_query.clear();
    if (m_loaded) refreshPersonal();
    else load();
    m_packProblems.remove(cateId);
    if (!isPersonalCategory(cateId) && !m_byCategory.contains(cateId)) checkPack(cateId);
    selectCategory(cateId);
    emit packRequested();
}

bool StickerStore::openPackOf(const QVariant& source) {
    const QVariantMap sticker = source.toMap();
    const int cateId = sticker.value(QStringLiteral("cateId")).toInt();
    if (cateId <= 0 || sticker.contains(QStringLiteral("aiId")) || (m_hooks.canSend && !m_hooks.canSend())) return false;
    openPack(cateId);
    return true;
}

void StickerStore::checkPack(int cateId) {
    ZaloSession* s = session();
    if (!s || m_packChecks.contains(cateId)) return;
    m_packChecks.insert(cateId);
    busy(1);
    s->fetchStickerCategoryDetail(cateId, whileCurrent([this, cateId](bool ok, const QJsonValue& data, const QString& error, int code) {
        m_packChecks.remove(cateId);
        applyPackDetail(cateId, ok, data, error, code);
        busy(-1);
    }));
}

void StickerStore::applyPackDetail(int cateId, bool ok, const QJsonValue& data, const QString& error, int code) {
    if (!ok) {
        m_packProblems.insert(cateId, {t("Không tải được bộ sticker: ", "Couldn't load the sticker pack: ") + err(error, code), false});
    } else {
        const QJsonObject pack = packOf(data);
        const bool found = rememberPack(cateId, pack);
        const int hidden = jsonInt32(pack.value(pack.contains("is_hidden") ? "is_hidden" : "isHidden"));
        const bool restricted = hidden == kPackPrivate || hidden == kPackExclusive;
        if (found && (hidden == 0 || hidden == kPackHiddenFromStore)) m_retiredPacks.remove(cateId);
        else if (!restricted) m_retiredPacks.insert(cateId);
        if (restricted && !isPersonalCategory(cateId))
            m_packProblems.insert(cateId, {t("Không thể xem bộ sticker này.", "This sticker pack can't be viewed."), true});
    }
    if (m_current != cateId || !m_query.isEmpty()) return;
    if (m_packProblems.contains(cateId)) setStickers(cateId, {});
    else selectCategory(cateId);
}

bool StickerStore::packToggleShown() const {
    if (!m_query.isEmpty() || m_current <= 0 || !m_personalKnown) return false;
    return packSaved() || (!m_packChecks.contains(m_current) && !m_packProblems.contains(m_current) && !m_retiredPacks.contains(m_current));
}

QString StickerStore::packProblem() const {
    return m_query.isEmpty() ? m_packProblems.value(m_current).text : QString();
}

bool StickerStore::isPersonalCategory(int cateId) const {
    return cateId > 0 && m_personal.contains(cateId);
}

void StickerStore::togglePersonalCategory(int cateId) {
    ZaloSession* s = session();
    if (cateId <= 0 || !s || !m_personalKnown) return;
    const QList<int> prev = m_personal;
    const quint64 edit = ++m_personalEdit;
    if (m_personal.contains(cateId)) m_personal.removeAll(cateId);
    else m_personal.append(cateId);
    emit categoriesChanged();
    ++m_personalSaves;
    s->updatePersonalStickers(m_personalVersion, m_personal,
                              whileCurrent([this, edit, prev](bool ok, const QJsonValue& data, const QString& error, int code) {
        --m_personalSaves;
        if (!ok) {
            if (edit == m_personalEdit) {
                m_personal = prev;
                emit categoriesChanged();
                refreshPersonal();
            }
            failNotice("Không cập nhật được bộ sticker: ", "Couldn't update your sticker packs: ", error, code);
            return;
        }
        const QJsonObject o = data.toObject();
        const int nextVer = o.value(QStringLiteral("version")).toVariant().toInt();
        if (nextVer > 0) m_personalVersion = nextVer;
        if (edit == m_personalEdit && o.value(QStringLiteral("sticker_cates")).isArray()) applyPersonal(o);
    }));
}

void StickerStore::selectCategory(int cateId) {
    if (cateId == kRecentId) {
        setStickers(kRecentId, recent());
        return;
    }
    if (cateId == kAiId) {
        setStickers(kAiId, m_ai);
        return;
    }
    if (m_byCategory.contains(cateId)) {
        setStickers(cateId, m_byCategory.value(cateId));
        return;
    }
    const bool closed = m_packProblems.value(cateId).closed;
    if (!closed) m_packProblems.remove(cateId);
    setStickers(cateId, {});
    ZaloSession* s = session();
    if (!s || closed || m_packChecks.contains(cateId) || m_packFetches.contains(cateId)) return;
    m_packFetches.insert(cateId);
    busy(1);
    s->fetchCategoryStickers(cateId, whileCurrent([this, cateId](bool ok, const QJsonValue& data, const QString& error, int code) {
        m_packFetches.remove(cateId);
        if (ok) {
            applyCategory(cateId, data);
        } else {
            m_packProblems.insert(cateId, {t("Không tải được bộ sticker: ", "Couldn't load the sticker pack: ")
                                               + err(error, code), false});
            emit packChanged();
        }
        busy(-1);
    }));
}

void StickerStore::applyCategory(int cateId, const QJsonValue& data) {
    QVariantList list;
    for (const QJsonValue& v : stickerArray(data)) {
        QVariantMap info = describe(v.toObject());
        if (info.isEmpty()) continue;
        if (info.value("cateId").toInt() == 0) info.insert("cateId", cateId);
        remember(info);
        list.append(info);
    }
    const QString firstUrl = !list.isEmpty()
        ? list.first().toMap().value(QStringLiteral("url")).toString()
        : QString();
    const bool hadIcon = !m_catalog.value(cateId).value(QStringLiteral("iconUrl")).toString().isEmpty();
    const bool gainedIcon = !hadIcon && !firstUrl.isEmpty();
    if (gainedIcon) {
        if (auto it = m_catalog.find(cateId); it != m_catalog.end()) {
            it->insert(QStringLiteral("iconUrl"), firstUrl);
        } else {
            m_catalog.insert(cateId, QVariantMap{
                {QStringLiteral("id"), cateId},
                {QStringLiteral("name"), QString()},
                {QStringLiteral("iconUrl"), firstUrl},
            });
        }
    }
    if (!list.isEmpty()) {
        m_byCategory.insert(cateId, list);
    } else if (m_retiredPacks.contains(cateId) && !isPersonalCategory(cateId)) {
        m_packProblems.insert(cateId, {t("Bộ sticker này không tồn tại.", "This sticker pack doesn't exist."), true});
    }
    if (m_current == cateId && m_query.isEmpty()) setStickers(cateId, list);
    if (gainedIcon) emit categoriesChanged();
}

QString StickerStore::matchSuggestKeyword(const QString& draft, const QSet<QString>& keywords, int maxWords) {
    if (keywords.isEmpty()) return {};
    const QString line = draft.section(QLatin1Char('\n'), -1).trimmed().toLower();
    if (line.isEmpty()) return {};
    QStringList words = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const qsizetype span = std::max(1, maxWords);
    if (words.size() > span) words = words.mid(words.size() - span);
    while (!words.isEmpty()) {
        const QString phrase = words.join(QLatin1Char(' '));
        if (keywords.contains(phrase) || keywords.contains(foldForSearch(phrase))) return phrase;
        words.removeFirst();
    }
    return {};
}

void StickerStore::ensureSuggestKeywords() {
    if (m_suggestKeywordsRequested) return;
    ZaloSession* s = session();
    if (!s) return;
    m_suggestKeywordsRequested = true;
    s->fetchStickerSuggestKeywords(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) {
            m_suggestKeywordsRequested = false;
            return;
        }
        const QJsonObject o = data.toObject();
        QSet<QString> keywords;
        for (const QJsonValue& v : o.value("keywords").toArray()) {
            const QString k = v.toString().trimmed().toLower();
            if (!k.isEmpty()) keywords.insert(k);
        }
        m_suggestKeywords = keywords;
        m_suggestMaxWords = std::clamp(o.value("word_search").toInt(1), 1, 6);
    }));
}

QString StickerStore::suggestKeyword(const QString& draft, const QString& fallback) {
    ensureSuggestKeywords();
    if (m_suggestKeywords.isEmpty()) return fallback;
    return matchSuggestKeyword(draft, m_suggestKeywords, m_suggestMaxWords);
}

void StickerStore::lookup(const QString& keyword, int limit, std::function<void(const QVariantList&)> done) {
    ZaloSession* s = session();
    if (!s) {
        done({});
        return;
    }
    auto finish = [this, done](const QList<qint64>& ids) {
        constexpr int kMaxInFlight = 4;
        auto results = std::make_shared<QHash<qint64, QVariantMap>>();
        auto pending = std::make_shared<QList<qint64>>();
        auto inFlight = std::make_shared<int>(0);
        auto publish = [ids, results, done]() {
            QVariantList list;
            for (qint64 id : ids) {
                if (results->contains(id)) list.append(results->value(id));
            }
            done(list);
        };
        ZaloSession* live = session();
        for (qint64 id : ids) {
            const QVariantMap cached = info(QString::number(id));
            if (!cached.isEmpty() || !live) {
                if (!cached.isEmpty()) results->insert(id, cached);
                continue;
            }
            pending->append(id);
        }
        if (pending->isEmpty()) {
            publish();
            return;
        }
        auto pump = std::make_shared<std::function<void()>>();
        std::weak_ptr<std::function<void()>> weakPump = pump;
        *pump = [this, pending, inFlight, results, publish, weakPump]() {
            ZaloSession* s2 = session();
            while (*inFlight < kMaxInFlight && !pending->isEmpty()) {
                if (!s2) {
                    pending->clear();
                    break;
                }
                const qint64 id = pending->takeFirst();
                ++*inFlight;
                const auto keepAlive = weakPump.lock();
                s2->fetchStickerDetail(id, whileCurrent([this, id, results, pending, inFlight, publish, keepAlive](bool ok, const QJsonValue& d, const QString&, int) {
                    if (ok) {
                        const QVariantMap info = describe(d.toObject());
                        if (!info.isEmpty()) {
                            remember(info);
                            results->insert(id, info);
                        }
                    }
                    --*inFlight;
                    (*keepAlive)();
                }));
            }
            if (pending->isEmpty() && *inFlight == 0) publish();
        };
        (*pump)();
    };
    s->searchStickers(keyword, whileCurrent([this, finish, keyword, limit](bool ok, const QJsonValue& data, const QString&, int) {
        QList<qint64> ids;
        QJsonArray suggested = ok ? data.toObject().value("sugg_sticker").toArray() : QJsonArray();
        if (suggested.isEmpty() && ok)
            suggested = data.toObject().value("suggestions").toObject().value("sugg_sticker").toArray();
        for (const QJsonValue& v : suggested) {
            const qint64 id = v.toObject().value("sticker_id").toVariant().toLongLong();
            if (id > 0 && !ids.contains(id)) ids.append(id);
            if (ids.size() >= limit) break;
        }
        ZaloSession* live = session();
        if (!ids.isEmpty() || !live) {
            finish(ids);
            return;
        }
        live->searchStickerIds(keyword, limit, whileCurrent([finish, limit](bool ok2, const QJsonValue& d2, const QString&, int) {
            QList<qint64> found;
            for (const QJsonValue& v : (ok2 ? stickerArray(d2) : QJsonArray())) {
                const qint64 id = v.toObject().value("sticker_id").toVariant().toLongLong();
                if (id > 0 && !found.contains(id)) found.append(id);
                if (found.size() >= limit) break;
            }
            finish(found);
        }));
    }));
}

void StickerStore::prefetch(const QVariantList& stickers, const std::function<void()>& revised) {
    ZaloSession* s = session();
    if (!s) return;
    for (const QVariant& v : stickers) {
        const QString id = v.toMap().value("id").toString();
        if (id.isEmpty() || !info(id).value("url").toString().isEmpty() || m_prefetching.contains(id)) continue;
        m_prefetching.insert(id);
        resolve(id.toLongLong(), whileCurrent([this, id, revised](const QVariantMap& resolved) {
            m_prefetching.remove(id);
            if (resolved.value("url").toString().isEmpty()) return;
            ++m_revision;
            if (revised) revised();
        }));
    }
}

void StickerStore::resolve(qint64 stickerId, std::function<void(const QVariantMap&)> deliver) {
    if (stickerId <= 0) return;
    const QString key = QString::number(stickerId);
    const bool alreadyRequested = m_waiters.contains(key);
    m_waiters[key].append(std::move(deliver));
    if (alreadyRequested) return;
    m_queue.append(key);
    pumpQueue();
}

void StickerStore::pumpQueue() {
    ZaloSession* s = session();
    if (!s) return;
    while (m_inFlight < kMaxStickerInFlight && !m_queue.isEmpty()) {
        const QString key = m_queue.takeFirst();
        ++m_inFlight;
        s->fetchStickerDetail(key.toLongLong(), whileCurrent([this, key](bool ok, const QJsonValue& d, const QString&, int) {
            if (!m_waiters.contains(key)) return;
            --m_inFlight;
            QTimer::singleShot(0, this, &StickerStore::pumpQueue);
            const QVariantMap resolved = ok ? describe(d.toObject()) : QVariantMap();
            if (resolved.value("url").toString().isEmpty()) {
                const int attempt = ++m_attempts[key];
                if (attempt < 3) {
                    QTimer::singleShot(30000, this, whileCurrent([this, key]() {
                        if (!m_waiters.contains(key) || m_queue.contains(key)) return;
                        m_queue.append(key);
                        pumpQueue();
                    }));
                } else {
                    m_waiters.remove(key);
                    m_prefetching.remove(key);
                }
                return;
            }
            m_attempts.remove(key);
            const auto waiters = m_waiters.take(key);
            remember(resolved);
            for (const auto& deliver : waiters) deliver(resolved);
        }));
    }
}

void StickerStore::search(const QString& keyword) {
    const QString q = keyword.trimmed();
    if (q.isEmpty()) {
        m_query.clear();
        selectCategory(m_current);
        return;
    }
    const quint64 seq = ++m_searchSeq;
    setStickers(m_current, {}, q);
    if (!session()) return;
    busy(1);
    lookup(q, kMaxSearch, whileCurrent([this, seq, q](const QVariantList& list) {
        busy(-1);
        if (seq != m_searchSeq) return;
        setStickers(m_current, list, q);
    }));
}

void StickerStore::loadBirthdayStickers() {
    if (m_birthdayAttempted || !m_birthday.isEmpty() || m_birthdayLoading || !session()) return;
    m_birthdayAttempted = true;
    m_birthdayLoading = true;
    lookup(QStringLiteral("sinh nhật"), kBirthdaySuggestions, whileCurrent([this](const QVariantList& list) {
        if (!list.isEmpty()) {
            m_birthdayLoading = false;
            m_birthday = list;
            emit birthdayStickersChanged();
            return;
        }
        lookup(QStringLiteral("birthday"), kBirthdaySuggestions, whileCurrent([this](const QVariantList& fallback) {
            m_birthdayLoading = false;
            m_birthday = fallback;
            emit birthdayStickersChanged();
        }));
    }));
}

void StickerStore::loadHelloStickers() {
    if (m_helloAttempted || !m_hello.isEmpty() || m_helloLoading) return;
    ZaloSession* s = session();
    if (!s) return;
    m_helloAttempted = true;
    m_helloLoading = true;
    s->fetchStickerSuggestions(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        m_helloLoading = false;
        if (!ok) return;
        QVariantList list;
        for (const QJsonValue& v : stickerArray(data)) {
            const QVariantMap info = describe(v.toObject());
            if (!info.isEmpty()) {
                remember(info);
                list.append(info);
            }
        }
        if (!list.isEmpty()) {
            m_hello = list;
            emit helloStickersChanged();
        }
    }));
}

void StickerStore::send(const QVariantMap& sticker) {
    if (AiStickers::isAiSticker(sticker)) {
        if (m_hooks.sendAi) m_hooks.sendAi(sticker);
        return;
    }
    const qint64 id = sticker.value("id").toLongLong();
    if (id <= 0) return;
    if (m_hooks.send) m_hooks.send(id, sticker.value("cateId").toLongLong(), sticker.value("type").toInt());
    const QString uid = m_hooks.account ? m_hooks.account() : QString();
    if (uid.isEmpty()) return;
    QVariantList list = recent();
    for (int i = list.size() - 1; i >= 0; --i) {
        if (list.at(i).toMap().value("id").toString() == sticker.value("id").toString()) list.removeAt(i);
    }
    list.prepend(sticker);
    while (list.size() > kMaxRecent) list.removeLast();
    AppSettings::Scope settings;
    settings.setValue("stickers/recent/" + uid,
                      QJsonDocument(QJsonArray::fromVariantList(list)).toJson(QJsonDocument::Compact));
    m_recentUid = uid;
    m_recentCache = list;
    emit categoriesChanged();
    if (m_current == kRecentId && m_query.isEmpty()) setStickers(kRecentId, list);
}

void StickerStore::reset() {
    dropPendingReplies();
    m_suggestKeywords.clear();
    m_suggestMaxWords = 1;
    m_suggestKeywordsRequested = false;
    m_recentUid.clear();
    m_recentCache.clear();
    ++m_searchSeq;
    const bool wasLoading = loading();
    m_loading = 0;
    m_personal.clear();
    m_personalVersion = 0;
    m_personalKnown = false;
    ++m_personalEdit;
    m_personalSaves = 0;
    m_cateDetailInFlight.clear();
    m_packChecks.clear();
    m_packFetches.clear();
    m_packProblems.clear();
    m_retiredPacks.clear();
    m_ai.clear();
    m_aiExpiresAt = 0;
    m_aiLoading = false;
    m_catalog.clear();
    m_catalogOrder.clear();
    m_excludedCates.clear();
    m_byCategory.clear();
    m_loaded = false;
    m_query.clear();
    m_birthday.clear();
    m_birthdayLoading = false;
    m_birthdayAttempted = false;
    m_hello.clear();
    m_helloLoading = false;
    m_helloAttempted = false;
    m_waiters.clear();
    m_queue.clear();
    m_attempts.clear();
    m_inFlight = 0;
    m_prefetching.clear();
    setStickers(kRecentId, {});
    if (wasLoading) emit loadingChanged();
    emit categoriesChanged();
    emit birthdayStickersChanged();
    emit helloStickersChanged();
}

}
