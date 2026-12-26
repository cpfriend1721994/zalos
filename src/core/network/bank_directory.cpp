#include "bank_directory.h"

#include "bank_catalog.h"
#include "../media/media_utils.h"
#include "guarded_network_access_manager.h"
#include "base/url_policy.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>

#include <utility>

namespace Zalos::Core::Network {

namespace {
bool hasBundledLogo(int bin) {
    return QFile::exists(QStringLiteral(":/Zalos/assets/banks/%1.png").arg(bin));
}

constexpr qint64 kMaxLogoBytes = 512 * 1024;

QVariantMap bankFromJson(const QJsonObject& obj) {
    const QString shortName = obj.value(QStringLiteral("short_name")).toString();
    const QString name = obj.value(QStringLiteral("name")).toString();
    return QVariantMap{
        {QStringLiteral("bin"), obj.value(QStringLiteral("bin")).toInt()},
        {QStringLiteral("shortName"), shortName.isEmpty() ? name : shortName},
        {QStringLiteral("name"), name},
        {QStringLiteral("nameEng"), obj.value(QStringLiteral("name_eng")).toString()},
        {QStringLiteral("keywords"), obj.value(QStringLiteral("search_key_word")).toString()},
        {QStringLiteral("logo"), obj.value(QStringLiteral("logo")).toString()},
    };
}

}

BankDirectory::BankDirectory(QObject* parent)
    : QObject(parent), m_banks(BankCatalog::bundledBanks()), m_network(nullptr) {
    if (m_banks.isEmpty()) m_banks = BankCatalog::knownBanks();
    adoptCachedLogos();
}

void BankDirectory::setBanks(const QJsonArray& banks) {
    QVariantList parsed;
    for (const QJsonValue& value : banks) {
        const QVariantMap bank = bankFromJson(value.toObject());
        if (bank.value(QStringLiteral("bin")).toInt() > 0) parsed.append(bank);
    }
    if (parsed.isEmpty()) return;
    m_banks = parsed;
    adoptCachedLogos();
    requestLogos();
    emit changed();
}

QVariantList BankDirectory::search(const QString& query, int limit) const {
    QStringList words;
    for (const QString& word : BankCatalog::normalizeKey(query).split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        bool numeric = true;
        for (const QChar ch : word) {
            if (!ch.isDigit()) {
                numeric = false;
                break;
            }
        }
        if (!numeric) words.append(word);
    }
    const QString needle = words.join(QLatin1Char(' '));
    QVariantList out;
    for (const QVariant& value : m_banks) {
        if (out.size() >= qMax(1, limit)) break;
        const QVariantMap bank = value.toMap();
        if (!needle.isEmpty()) {
            const QString haystack = BankCatalog::normalizeKey(
                bank.value(QStringLiteral("shortName")).toString() + QLatin1Char(' ')
                + bank.value(QStringLiteral("name")).toString() + QLatin1Char(' ')
                + bank.value(QStringLiteral("nameEng")).toString() + QLatin1Char(' ')
                + bank.value(QStringLiteral("keywords")).toString());
            if (!haystack.contains(needle)) continue;
        }
        out.append(QVariantMap{
            {QStringLiteral("bin"), bank.value(QStringLiteral("bin")).toInt()},
            {QStringLiteral("shortName"), bank.value(QStringLiteral("shortName")).toString()},
            {QStringLiteral("name"), bank.value(QStringLiteral("name")).toString()},
        });
    }
    return out;
}

QString BankDirectory::shortName(int bin) const {
    for (const QVariant& value : m_banks) {
        const QVariantMap bank = value.toMap();
        if (bank.value(QStringLiteral("bin")).toInt() == bin) return bank.value(QStringLiteral("shortName")).toString();
    }
    return BankCatalog::shortNameForBin(bin);
}

QString BankDirectory::fullName(int bin) const {
    for (const QVariant& value : m_banks) {
        const QVariantMap bank = value.toMap();
        if (bank.value(QStringLiteral("bin")).toInt() != bin) continue;
        const QString name = bank.value(QStringLiteral("name")).toString();
        return name.isEmpty() ? bank.value(QStringLiteral("shortName")).toString() : name;
    }
    return BankCatalog::shortNameForBin(bin);
}

QString BankDirectory::logoSource(int bin) const {
    if (hasBundledLogo(bin)) return QStringLiteral("qrc:/Zalos/assets/banks/%1.png").arg(bin);
    return m_logoFiles.value(bin);
}

QString BankDirectory::cacheDirectory() const {
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/banks");
}

void BankDirectory::adoptCachedLogos() {
    const QDir dir(cacheDirectory());
    if (!dir.exists()) return;
    QHash<int, QString> cached;
    const QStringList files = dir.entryList(QDir::Files);
    for (const QString& file : files) {
        const int bin = file.section(QLatin1Char('.'), 0, 0).toInt();
        if (bin > 0 && !cached.contains(bin)) cached.insert(bin, file);
    }
    for (const QVariant& value : std::as_const(m_banks)) {
        const int bin = value.toMap().value(QStringLiteral("bin")).toInt();
        if (m_logoFiles.contains(bin) || hasBundledLogo(bin)) continue;
        const auto file = cached.constFind(bin);
        if (file == cached.constEnd()) continue;
        m_logoFiles.insert(bin, QUrl::fromLocalFile(dir.filePath(*file)).toString());
        ++m_logoRevision;
    }
}

void BankDirectory::requestLogos() {
    for (const QVariant& value : std::as_const(m_banks)) {
        const QVariantMap bank = value.toMap();
        const int bin = bank.value(QStringLiteral("bin")).toInt();
        if (m_logoFiles.contains(bin) || m_logoPending.contains(bin) || hasBundledLogo(bin)) continue;
        const QUrl url = UrlPolicy::upgradeToHttps(QUrl(bank.value(QStringLiteral("logo")).toString().trimmed()));
        if (!UrlPolicy::isWebUrl(url) || url.scheme() != QLatin1String("https")) continue;
        m_logoPending.insert(bin);
        fetchLogo(bin, url);
    }
}

void BankDirectory::fetchLogo(int bin, const QUrl& url) {
    QPointer<BankDirectory> guard(this);
    if (!m_network) m_network = new SafeNetworkAccessManager(this);
    startGuardedGet(
        [guard](const QUrl& target) -> QNetworkReply* {
            if (!guard || !guard->m_network) return nullptr;
            QNetworkRequest request(target);
            request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
            return guard->m_network->get(request);
        },
        url, 0,
        [guard, bin](QNetworkReply* reply) {
            if (!guard) {
                reply->abort();
                reply->deleteLater();
                return;
            }
            QObject::connect(reply, &QNetworkReply::readyRead, reply, [reply]() {
                if (reply->bytesAvailable() > kMaxLogoBytes) reply->abort();
            });
            QObject::connect(reply, &QNetworkReply::finished, reply, [guard, bin, reply]() {
                reply->deleteLater();
                if (!guard) return;
                guard->m_logoPending.remove(bin);
                if (reply->error() != QNetworkReply::NoError) return;
                const QByteArray bytes = reply->readAll();
                if (bytes.isEmpty() || bytes.size() > kMaxLogoBytes) return;
                QBuffer buffer;
                buffer.setData(bytes);
                buffer.open(QIODevice::ReadOnly);
                QImageReader probe(&buffer);
                const QByteArray format = probe.format();
                if (format.isEmpty() || !probe.canRead() || !Media::MediaUtils::isAllowedImageFormat(format)) return;
                const QString cache = guard->cacheDirectory();
                if (!QDir().mkpath(cache)) return;
                const QDir dir(cache);
                const QString path = dir.filePath(QString::number(bin) + QLatin1Char('.') + QString::fromLatin1(format).toLower());
                QSaveFile file(path);
                if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) return;
                guard->m_logoFiles.insert(bin, QUrl::fromLocalFile(path).toString());
                ++guard->m_logoRevision;
                emit guard->changed();
            });
        },
        [guard, bin](const QString&, QNetworkReply::NetworkError) {
            if (guard) guard->m_logoPending.remove(bin);
        });
}

}
