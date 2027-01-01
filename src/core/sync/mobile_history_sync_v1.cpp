#include "mobile_history_sync.h"
#include "mobile_history_sync_internal.h"

#include "crypto/db_cross.h"
#include "network/error_catalog.h"
#include "network/zalo_session.h"

#include <memory>

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QPointer>
#include <QThread>
#include <QTimer>

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>

namespace Zalos::Core::Sync {

using namespace Detail;

MobileHistorySync::KeyPair MobileHistorySync::generateKeyPair() {
    KeyPair out;
    EVP_PKEY* pkey = EVP_RSA_gen(2048);
    if (!pkey) return out;
    unsigned char* der = nullptr;
    const int derLen = i2d_PUBKEY(pkey, &der);
    if (derLen > 0) {
        out.publicKeyBase64 = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(der), derLen).toBase64());
        OPENSSL_free(der);
    }
    BIO* bio = BIO_new(BIO_s_mem());
    if (bio && PEM_write_bio_PrivateKey(bio, pkey, nullptr, nullptr, 0, nullptr, nullptr) == 1) {
        char* data = nullptr;
        const long len = BIO_get_mem_data(bio, &data);
        out.privateKeyPem = QByteArray(data, static_cast<int>(len));
    }
    BIO_free(bio);
    EVP_PKEY_free(pkey);
    return out;
}

QByteArray MobileHistorySync::rsaDecrypt(const QByteArray& privateKeyPem, const QString& cipherBase64, bool* ok) {
    if (ok) *ok = false;
    const QByteArray cipher = QByteArray::fromBase64(cipherBase64.toLatin1());
    if (privateKeyPem.isEmpty() || cipher.isEmpty()) return {};
    BIO* bio = BIO_new_mem_buf(privateKeyPem.constData(), privateKeyPem.size());
    EVP_PKEY* pkey = bio ? PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr) : nullptr;
    BIO_free(bio);
    if (!pkey) return {};
    QByteArray plain;
    EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new(pkey, nullptr);
    size_t outLen = 0;
    const auto* in = reinterpret_cast<const unsigned char*>(cipher.constData());
    if (ctx && EVP_PKEY_decrypt_init(ctx) == 1 && EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_PADDING) == 1
        && EVP_PKEY_decrypt(ctx, nullptr, &outLen, in, static_cast<size_t>(cipher.size())) == 1) {
        plain.resize(static_cast<int>(outLen));
        if (EVP_PKEY_decrypt(ctx, reinterpret_cast<unsigned char*>(plain.data()), &outLen, in,
                             static_cast<size_t>(cipher.size())) == 1) {
            plain.resize(static_cast<int>(outLen));
            if (ok) *ok = true;
        } else {
            plain.clear();
        }
    }
    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(pkey);
    return plain;
}

QString MobileHistorySync::backupKeyText(const QByteArray& plainKey, int format) {
    return format ? QString::fromLatin1(plainKey.toHex()) : QString::fromLatin1(plainKey.toBase64());
}

MobileHistorySync::TransferErrorKind MobileHistorySync::classifyTransferError(const QJsonObject& data) {
    const int status = data.value("status").toInt(-1);
    if (status == 2) return TransferErrorKind::PhoneIdle;
    if (status == 1) return TransferErrorKind::PhoneActive;
    return data.value("error_code").toInt() != 0 ? TransferErrorKind::Failed : TransferErrorKind::Ignore;
}

void MobileHistorySync::onBackupReady(const QJsonObject& data) {
    m_timeout.stop();
    const QJsonObject info = QJsonDocument::fromJson(data.value("db_info").toString().toUtf8()).object();
    const QJsonObject counts = info.contains("origin_db") ? info.value("origin_db").toObject()
                                                          : info.value("backup_db").toObject();
    bool totalKnown = false;
    m_expectedMessages = counts.value("msg_total").toVariant().toInt(&totalKnown);
    m_format = info.value("db_format").toVariant().toInt();
    m_myPlainUid = data.value("uid").toVariant().toString();
    m_url = data.value("url").toString();
    m_fileName = data.value("file_name").toString();
    m_encryptedKey = data.value("encrypted_key").toString();
    m_checksum = data.value("checksum_code").toString(data.value("checksum").toString());
    m_expectedSize = data.value("file_size").toVariant().toLongLong();

    log(QStringLiteral("backup info: format=%1 msgs=%2 file=%3 host=%4 keys=%5 db_info=%6")
            .arg(m_format).arg(m_expectedMessages).arg(!m_fileName.isEmpty()).arg(QUrl(m_url).host()).arg(shapeOf(data)).arg(shapeOf(info)));
    if (info.isEmpty()) {
        fail(L("Thông tin bản sao lưu không hợp lệ.", "The backup description is invalid."));
        return;
    }
    if (totalKnown && m_expectedMessages == 0) {
        setState(Done, L("Điện thoại không có tin nhắn nào để chuyển.", "The phone had no messages to transfer."), 100);
        return;
    }
    if (m_format != 1) {
        fail(L("Bản sao lưu dùng định dạng cũ (0) mà Zalos chưa hỗ trợ.",
               "The backup uses the old format (0), which Zalos doesn't support yet."));
        return;
    }
    if (m_url.isEmpty() || m_encryptedKey.isEmpty()) {
        fail(L("Bản sao lưu thiếu đường dẫn tải hoặc khóa.", "The backup has no download link or key."));
        return;
    }
    m_downloadAttempt = 0;
    download();
}

void MobileHistorySync::download() {
    if (!m_session) return;
    ++m_downloadAttempt;
    const QUrl url(m_url);
    log(QStringLiteral("download starting attempt=%1 scheme=%2 host=%3 query=%4")
            .arg(m_downloadAttempt).arg(url.scheme(), url.host()).arg(int(url.hasQuery())));
    auto file = std::make_shared<QFile>(QDir(workDir()).filePath(QStringLiteral("backup.zdb")));
    if (!file->open(QIODevice::WriteOnly)) {
        fail(L("Không ghi được bản sao lưu vào máy.", "Couldn't save the backup on this computer."));
        return;
    }
    setState(Importing, L("Đang tải bản sao lưu từ máy chủ Zalo...", "Downloading the backup from Zalo..."), 20);
    const quint64 gen = m_generation;
    m_writeFailed = false;
    auto md5Hasher = std::make_shared<QCryptographicHash>(QCryptographicHash::Md5);
    armTimeout(Wait::Download);
    QPointer<QNetworkReply> reply = m_session->getWithCookies(url);
    m_download = reply;
    if (!reply) {
        fail(L("URL bản sao lưu không hợp lệ.", "Invalid backup URL."));
        return;
    }
    connect(reply, &QNetworkReply::readyRead, this, [this, reply, file, md5Hasher, gen]() {
        if (!reply || gen != m_generation) return;
        armTimeout(Wait::Download);
        const QByteArray chunk = reply->readAll();
        if (!m_writeFailed && !chunk.isEmpty()) {
            if (file->write(chunk) != chunk.size()) {
                m_writeFailed = true;
                reply->abort();
            } else {
                md5Hasher->addData(chunk);
            }
        }
    });
    connect(reply, &QNetworkReply::downloadProgress, this, [this, reply, gen](qint64 got, qint64 total) {
        if (!reply || gen != m_generation) return;
        if (got > kMaxBackupDownloadBytes || total > kMaxBackupDownloadBytes) {
            reply->abort();
            return;
        }
        if (total <= 0) return;
        armTimeout(Wait::Download);
        setState(Importing, L("Đang tải bản sao lưu từ máy chủ Zalo...", "Downloading the backup from Zalo..."),
                 20 + int(30.0 * double(got) / double(total)));
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, md5Hasher, gen]() {
        m_timeout.stop();
        if (!reply) return;
        reply->deleteLater();
        if (m_download == reply) m_download.clear();
        if (gen != m_generation) return;
        const QByteArray tail = reply->readAll();
        if (!m_writeFailed && !tail.isEmpty()) {
            if (file->write(tail) != tail.size()) {
                m_writeFailed = true;
            } else {
                md5Hasher->addData(tail);
            }
        }
        if (!m_writeFailed && !file->flush()) m_writeFailed = true;
        file->close();
        const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        log(QStringLiteral("download attempt=%1 http=%2 err=%3 bytes=%4")
                .arg(m_downloadAttempt).arg(http).arg(int(reply->error())).arg(file->size()));
        if (m_writeFailed) {
            fail(L("Không ghi được bản sao lưu vào máy (ổ đĩa đầy hoặc không có quyền ghi).",
                   "Couldn't write the backup to disk (disk full or not writable)."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            const int delayMs = downloadRetryDelayMs(http, int(reply->error()), m_downloadAttempt,
                                                     reply->rawHeader("Retry-After"), QDateTime::currentDateTimeUtc());
            if (delayMs >= 0) {
                log(QStringLiteral("download retrying attempt=%1 in %2 ms").arg(m_downloadAttempt + 1).arg(delayMs));
                setState(Importing, L("Đang chờ máy chủ Zalo chuẩn bị bản sao lưu...",
                                      "Waiting for Zalo's server to prepare the backup..."), 20);
                QTimer::singleShot(delayMs, this, [this, gen]() {
                    if (gen == m_generation) download();
                });
                return;
            }
            const bool en = m_lang == QLatin1String("en");
            const QString detail = http > 0
                ? Network::ErrorCatalog::render(http, QStringLiteral("HTTP %1").arg(http), en)
                : Network::ErrorCatalog::render(0, reply->errorString(), en);
            fail(L("Tải bản sao lưu thất bại: ", "Downloading the backup failed: ") + detail);
            return;
        }
        const QByteArray encoding = reply->rawHeader("Content-Encoding").trimmed().toLower();
        const qint64 contentLength = (encoding.isEmpty() || encoding == "identity")
                                         ? reply->header(QNetworkRequest::ContentLengthHeader).toLongLong()
                                         : 0;
        if (file->size() <= 0 || (contentLength > 0 && file->size() != contentLength)) {
            fail(L("Bản sao lưu tải về không đầy đủ (%1/%2 byte). Hãy thử đồng bộ lại.",
                   "The backup download is incomplete (%1/%2 bytes). Please try again.")
                     .arg(file->size()).arg(contentLength));
            return;
        }
        const QString md5 = QString::fromLatin1(md5Hasher->result().toHex());
        log(QStringLiteral("download integrity: content_length=%1 file_size=%2 expected_size=%3 md5=%4 checksum=%5")
                .arg(contentLength).arg(file->size()).arg(m_expectedSize).arg(md5, m_checksum));
        decryptAndRead();
    });
}

int MobileHistorySync::downloadRetryDelayMs(int httpStatus, int networkError, int attempt, const QByteArray& retryAfter,
                                            const QDateTime& now) {
    if (attempt < 1 || attempt >= kMaxDownloadAttempts) return -1;
    bool retryable = false;
    if (httpStatus > 0) {
        retryable = httpStatus == 400 || httpStatus == 404 || httpStatus == 408 || httpStatus == 429 || httpStatus >= 500;
    } else {
        switch (networkError) {
        case QNetworkReply::ConnectionRefusedError:
        case QNetworkReply::RemoteHostClosedError:
        case QNetworkReply::HostNotFoundError:
        case QNetworkReply::TimeoutError:
        case QNetworkReply::TemporaryNetworkFailureError:
        case QNetworkReply::NetworkSessionFailedError:
        case QNetworkReply::ProxyConnectionClosedError:
        case QNetworkReply::ProxyTimeoutError:
        case QNetworkReply::UnknownNetworkError:
            retryable = true;
            break;
        default:
            break;
        }
    }
    if (!retryable) return -1;
    const int backoff = qMin(kDownloadRetryMaxMs, kDownloadRetryBaseMs << (attempt - 1));
    const QByteArray hint = retryAfter.trimmed();
    if ((httpStatus != 429 && httpStatus != 503) || hint.isEmpty()) return backoff;
    bool isSeconds = false;
    const qint64 seconds = hint.toLongLong(&isSeconds);
    qint64 waitMs = -1;
    if (isSeconds) {
        waitMs = qBound(qint64(0), seconds, qint64(kRetryAfterMaxMs / 1000)) * 1000;
    } else {
        QString text = QString::fromLatin1(hint);
        if (text.endsWith(QLatin1String(" GMT"))) text = text.chopped(4) + QStringLiteral(" +0000");
        const QDateTime at = QDateTime::fromString(text, Qt::RFC2822Date);
        if (at.isValid()) waitMs = now.msecsTo(at);
    }
    if (waitMs < 0) return backoff;
    return int(qBound(qint64(backoff), waitMs, qint64(kRetryAfterMaxMs)));
}

void MobileHistorySync::decryptAndRead() {
    bool ok = false;
    const QByteArray plainKey = rsaDecrypt(m_keys.privateKeyPem, m_encryptedKey, &ok);
    if (!ok || plainKey.isEmpty()) {
        fail(L("Không giải mã được khóa của bản sao lưu.", "Couldn't decrypt the backup key."));
        return;
    }
    const QString keyText = backupKeyText(plainKey, m_format);
    setState(Importing, L("Đang giải mã bản sao lưu...", "Decrypting the backup..."), 55);

    struct Result {
        PhoneBackup::Scan scan;
        bool keepFiles{false};
    };
    auto result = std::make_shared<Result>();
    const QString workDir = m_workDir;
    m_workDir.clear();
    const QString input = QDir(workDir).filePath(QStringLiteral("backup.zdb"));
    const QString output = QDir(workDir).filePath(QStringLiteral("db"));
    const quint64 gen = m_generation;
    QThread* worker = QThread::create([result, input, output, keyText, ownUid = m_myPlainUid]() {
        std::string err;
        if (!Crypto::DbCross::decompressAndDecryptZdb4(input.toStdString(), output.toStdString(), keyText.toStdString(),
                                                      &err)) {
            result->scan.error = QString::fromStdString(err);
            return;
        }
        QFile::remove(input);
        result->scan = PhoneBackup::scan(output, ownUid);
    });
    connect(worker, &QThread::finished, this, [this, result, gen, workDir]() {
        if (gen != m_generation) return;
        PhoneBackup::Scan& scan = result->scan;
        int rows = 0;
        int sourceRows = 0;
        for (const auto& c : std::as_const(scan.conversations)) {
            rows += c.rowCount;
            sourceRows += c.sourceRows;
        }
        log(QStringLiteral("decrypt/read: conversations=%1 source_rows=%2 rows=%3 error=%4")
                .arg(scan.conversations.size()).arg(sourceRows).arg(rows).arg(scan.error));
        QStringList shapes;
        for (auto it = scan.badNameShapes.cbegin(); it != scan.badNameShapes.cend(); ++it) {
            shapes << QStringLiteral("%1=%2").arg(it.key()).arg(it.value());
        }
        log(QStringLiteral("backup files: total=%1 bad_name=%2 no_rows=%3 bad_shapes=[%4]")
                .arg(scan.files).arg(scan.badName).arg(scan.noRows).arg(shapes.join(QStringLiteral(", "))));
        if (scan.conversations.isEmpty()) {
            if (!scan.error.isEmpty()) Network::ErrorCatalog::trace("phone-sync", "backup read failed raw=" + scan.error);
            fail(L("Không đọc được tin nhắn trong bản sao lưu: ", "Couldn't read messages from the backup: ")
                 + (scan.error.isEmpty() ? L("bản sao lưu trống", "the backup is empty")
                                         : L("dữ liệu bị lỗi hoặc sai định dạng", "the data is damaged or in an unexpected format")));
            return;
        }
        result->keepFiles = true;
        m_workDir = workDir;
        m_conversations = std::move(scan.conversations);
        if (m_session && !m_keys.publicKeyBase64.isEmpty()) {
            m_session->cleanMobileSync(m_keys.publicKeyBase64, [](bool, const QJsonValue&, const QString&, int) {});
        }
        resolveIdsAndImport(scan.users, scan.groups);
    });
    connect(worker, &QThread::finished, worker, [worker, workDir, result]() {
        if (!result->keepFiles) QDir(workDir).removeRecursively();
        worker->deleteLater();
    });
    worker->start();
}

struct MobileHistorySync::NoiseRun {
    QList<QPair<QStringList, QStringList>> batches;
    quint64 generation{0};
    int next{0};
    int unmatched{0};
    bool matchedAny{false};
};

void MobileHistorySync::resolveIdsAndImport(const QSet<QString>& users, const QSet<QString>& groups) {
    setState(Importing, L("Đang đối chiếu danh bạ...", "Matching contacts..."), 65);
    const QStringList userList(users.cbegin(), users.cend());
    const QStringList groupList(groups.cbegin(), groups.cend());
    m_ids.clear();
    auto run = std::make_shared<NoiseRun>();
    run->generation = m_generation;
    for (int i = 0; i < qMax(userList.size(), groupList.size()); i += kNoiseBatch) {
        run->batches.append({userList.mid(i, kNoiseBatch), groupList.mid(i, kNoiseBatch)});
    }
    if (run->batches.isEmpty()) {
        fail(L("Bản sao lưu không có hội thoại hợp lệ.", "The backup has no valid conversations."));
        return;
    }
    resolveNoiseBatch(run, 0);
}

bool MobileHistorySync::keepNoisedIds(const QStringList& asked, const QJsonValue& answer) {
    if (answer.isArray()) {
        const QJsonArray arr = answer.toArray();
        if (arr.size() != asked.size()) return asked.isEmpty();
        for (int i = 0; i < arr.size(); ++i) {
            const QString noised = arr.at(i).toVariant().toString();
            if (!noised.isEmpty() && noised != QLatin1String("0")) m_ids.insert(asked.at(i), noised);
        }
    } else if (answer.isObject()) {
        const QJsonObject map = answer.toObject();
        for (const QString& plain : asked) {
            const QString noised = map.value(plain).toVariant().toString();
            if (!noised.isEmpty()) m_ids.insert(plain, noised);
        }
    } else {
        return asked.isEmpty();
    }
    return true;
}

void MobileHistorySync::resolveNoiseBatch(const std::shared_ptr<NoiseRun>& run, int attempt) {
    if (run->next >= run->batches.size()) {
        if (!run->matchedAny) {
            fail(L("Không đối chiếu được danh bạ với máy chủ Zalo.", "Couldn't match contacts with Zalo's servers."));
            return;
        }
        if (run->unmatched > 0) {
            m_stopNote = L("Chưa đối chiếu được %1 liên hệ nên còn thiếu tin nhắn. Bấm Đồng bộ lại để lấy tiếp.",
                             "%1 contacts couldn't be matched, so some messages are missing. Sync again to get the rest.")
                               .arg(run->unmatched);
        }
        startBackupImport();
        return;
    }
    const QStringList users = run->batches.at(run->next).first;
    const QStringList groups = run->batches.at(run->next).second;
    m_session->fetchNoisedIds(users, groups, [this, run, users, groups, attempt](bool ok, const QJsonValue& data, const QString&, int) {
        if (run->generation != m_generation) return;
        log(QStringLiteral("znoise ok=%1 attempt=%2 asked users=%3 groups=%4 reply=%5")
                .arg(ok).arg(attempt).arg(users.size()).arg(groups.size()).arg(shapeOf(data)));
        const QJsonObject obj = data.toObject();
        const bool usersKept = ok && keepNoisedIds(users, obj.value("fids"));
        const bool groupsKept = ok && keepNoisedIds(groups, obj.value("gids"));
        if ((!usersKept || !groupsKept) && attempt < kNoiseRetries) {
            QTimer::singleShot(kNoiseRetryMs << attempt, this, [this, run, attempt]() {
                if (run->generation == m_generation) resolveNoiseBatch(run, attempt + 1);
            });
            return;
        }
        for (const QString& id : users + groups) {
            if (!m_ids.value(id).isEmpty()) run->matchedAny = true;
        }
        const QStringList lost = (usersKept ? QStringList() : users) + (groupsKept ? QStringList() : groups);
        for (const QString& id : lost) {
            if (m_ids.contains(id)) continue;
            m_ids.insert(id, QString());
            ++run->unmatched;
        }
        ++run->next;
        resolveNoiseBatch(run, 0);
    });
}

}
