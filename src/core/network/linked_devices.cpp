#include "linked_devices.h"

#include "base/epoch_time.h"
#include "platform/language.h"
#include "zalo_session.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QVariantMap>

namespace Zalos::Core::Network {

namespace {
constexpr qint64 kFreshMs = 2 * 60 * 1000;

QString deviceTitle(bool companion, const QString& platform, const QString& name) {
    QString base = Platform::L("Thiết bị đi kèm", "Linked device");
    if (!companion) base = Platform::L("Điện thoại chính", "Primary phone");
    else if (platform == QLatin1String("pc")) base = QStringLiteral("Zalo PC");
    else if (platform == QLatin1String("web")) base = QStringLiteral("Zalo Web");
    else if (platform == QLatin1String("mobile")) base = Platform::L("Zalo di động", "Zalo Mobile");
    return name.isEmpty() ? base : base + QStringLiteral(" · ") + name;
}

QString deviceMeta(const QString& status, const QString& time, const QString& expiry) {
    QString text = Platform::L("Đang liên kết", "Linked");
    if (status == QLatin1String("stale")) text = Platform::L("Chưa đồng bộ", "Inactive");
    else if (status == QLatin1String("deactivated")) text = Platform::L("Đã vô hiệu", "Deactivated");
    if (!time.isEmpty()) return text + QStringLiteral(" · ") + Platform::L("Cập nhật %1", "Updated %1").arg(time);
    if (!expiry.isEmpty()) return text + QStringLiteral(" · ") + Platform::L("Hết hạn %1", "Expires %1").arg(expiry);
    return text;
}

QString deviceIcon(bool companion, const QString& platform) {
    if (!companion || platform == QLatin1String("mobile")) return QStringLiteral("smartphone");
    if (platform == QLatin1String("web")) return QStringLiteral("globe");
    return platform == QLatin1String("pc") ? QStringLiteral("zalos") : QStringLiteral("laptop");
}
}

LinkedDevices::LinkedDevices(const ServiceHooks& hooks, QObject* parent) : SessionService(hooks, parent) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &LinkedDevices::changed);
}

void LinkedDevices::reset() {
    dropPendingReplies();
    m_items.clear();
    m_fetchedMs = 0;
    m_loading = false;
    emit changed();
}

void LinkedDevices::setItemsForTesting(const QVariantList& items) {
    store(items);
}

void LinkedDevices::store(const QVariantList& items) {
    m_items = items;
    m_fetchedMs = QDateTime::currentMSecsSinceEpoch();
    m_loading = false;
    emit changed();
}

QVariantList LinkedDevices::otherRows() const {
    QVariantList rows;
    for (const QVariant& value : m_items) {
        const QVariantMap dev = value.toMap();
        if (dev.value(QStringLiteral("isCurrent")).toBool()) continue;
        const QString platform = dev.value(QStringLiteral("platformKind")).toString();
        const QString status = dev.value(QStringLiteral("statusKind")).toString();
        const bool companion = dev.value(QStringLiteral("isCompanion")).toBool();
        const QString time = dev.value(QStringLiteral("timeText")).toString();
        const QString expiry = dev.value(QStringLiteral("expireText")).toString();
        rows.append(QVariantMap{
            {QStringLiteral("title"), deviceTitle(companion, platform, dev.value(QStringLiteral("deviceName")).toString())},
            {QStringLiteral("meta"), deviceMeta(status, time, expiry)},
            {QStringLiteral("glyph"), deviceIcon(companion, platform)},
            {QStringLiteral("isCompanion"), companion},
            {QStringLiteral("platformKind"), platform.isEmpty() ? QStringLiteral("unknown") : platform},
            {QStringLiteral("statusKind"), status.isEmpty() ? QStringLiteral("active") : status},
            {QStringLiteral("deviceName"), dev.value(QStringLiteral("deviceName")).toString()},
            {QStringLiteral("timeText"), time},
            {QStringLiteral("expireText"), expiry}
        });
    }
    return rows;
}

QString LinkedDevices::currentTimeText() const {
    QString text;
    for (const QVariant& value : m_items) {
        const QVariantMap dev = value.toMap();
        if (dev.value(QStringLiteral("isCurrent")).toBool()) text = dev.value(QStringLiteral("timeText")).toString();
    }
    return text;
}

void LinkedDevices::refresh(bool force) {
    ZaloSession* s = session();
    if (!s || m_loading) return;
    if (!force && m_fetchedMs > 0 && QDateTime::currentMSecsSinceEpoch() - m_fetchedMs < kFreshMs) return;
    m_loading = true;
    emit changed();
    s->fetchLinkedDevices(whileCurrent([this, imei = s->imei()](bool ok, const QJsonValue& data, const QString& error, int code) {
        if (!ok) {
            m_loading = false;
            emit changed();
            failNotice("Không lấy được danh sách thiết bị: ", "Could not load linked devices: ", error, code);
            return;
        }
        store(parse(data.toObject().value("devices"), imei));
    }));
}

QVariantList LinkedDevices::parse(const QJsonValue& devices, const QString& currentImei) {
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
    if (devices.isObject()) {
        const QJsonObject master = devices.toObject();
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
    } else if (devices.isArray()) {
        for (const QJsonValue& v : devices.toArray()) {
            if (v.isObject()) appendDevice(v.toObject(), false);
        }
    }
    return out;
}

}
