#include "pc_backup.h"
#include "core/base/url_policy.h"
#include "core/base/json_view.h"
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <QScopeGuard>
#include <QJsonArray>
#include <QTemporaryFile>
#include <openssl/evp.h>
#include <openssl/crypto.h>
#include <memory>
#include <cstring>
#include <array>
#include <algorithm>
#include <cstdio>
#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

namespace Zalos::Core::Offline::PcBackup {
namespace {
QJsonValue sanitizeReferenceValues(const QJsonValue& value, const QString& key = {}, int depth = 0) {
    if (depth >= 64) return QJsonValue::Null;
    if (value.isObject()) {
        QJsonObject clean;
        const auto object = value.toObject();
        for (auto it = object.begin(); it != object.end(); ++it) {
            if (it.key().endsWith("path", Qt::CaseInsensitive)) continue;
            clean.insert(it.key(), sanitizeReferenceValues(it.value(), it.key().toLower(), depth + 1));
        }
        return clean;
    }
    if (value.isArray()) {
        QJsonArray clean;
        for (const auto& item : value.toArray()) clean.append(sanitizeReferenceValues(item, key, depth + 1));
        return clean;
    }
    if (!value.isString()) return value;
    const auto text = value.toString();
    const auto trimmed = text.trimmed();
    const bool reference = key.contains("url") || key == "href" || key == "thumb" || key == "hd"
        || key == "m4a" || key == "link" || key == "src" || key == "avatar" || key == "image" || key == "icon";
    if (reference || trimmed.startsWith("file:", Qt::CaseInsensitive)
        || trimmed.startsWith("qrc:", Qt::CaseInsensitive) || trimmed.startsWith("image:", Qt::CaseInsensitive)) {
        const auto clean = UrlPolicy::sanitizeRemoteReference(text);
        return UrlPolicy::isWebUrl(clean) ? clean : QString();
    }
    if ((trimmed.startsWith('{') || trimmed.startsWith('[')) && key != "title" && key != "description") {
        const auto doc = QJsonDocument::fromJson(trimmed.toUtf8());
        if (doc.isObject() || doc.isArray()) {
            const auto clean = sanitizeReferenceValues(doc.isObject() ? QJsonValue(doc.object()) : QJsonValue(doc.array()), {}, depth + 1);
            return QString::fromUtf8((clean.isObject() ? QJsonDocument(clean.toObject()) : QJsonDocument(clean.toArray()))
                                        .toJson(QJsonDocument::Compact));
        }
    }
    return value;
}
}

QJsonObject toWire(const QJsonObject& input) {
    auto resolvedType = [](const QJsonObject& obj) -> QString {
        const QString origin = obj.value("originMsgType").toString().trimmed();
        if (!origin.isEmpty()) return origin;
        const QJsonValue mv = obj.value("msgType");
        bool numeric = mv.isDouble();
        qint64 code = numeric ? qint64(mv.toDouble()) : 0;
        if (mv.isString()) code = mv.toString().trimmed().toLongLong(&numeric);
        if (numeric) {
            switch (code) {
            case 2: case 32: return QStringLiteral("chat.photo");
            case 3: case 31: return QStringLiteral("chat.voice");
            case 4: case 36: return QStringLiteral("chat.sticker");
            case 5: case 37: return QStringLiteral("chat.doodle");
            case 6: case 38: return QStringLiteral("chat.contact");
            case 7: return QStringLiteral("chat.gif");
            case 17: return QStringLiteral("chat.location.new");
            case 18: case 44: return QStringLiteral("chat.video.msg");
            case 19: case 46: return QStringLiteral("share.file");
            case 20: return QStringLiteral("chat.undo");
            case 21: return QStringLiteral("chat.list.action");
            case 25: return QStringLiteral("chat.ecard");
            case 26: return QStringLiteral("group.poll");
            case 52: return QStringLiteral("chat.webcontent");
            case 53: return QStringLiteral("chat.webcontent.v2");
            case 2506: return QStringLiteral("chat.todo");
            case -27: return QStringLiteral("chat.delete.everyone");
            case 1:
            default: return QStringLiteral("webchat");
            }
        }
        const QString ms = mv.toString().trimmed();
        return ms.isEmpty() ? QStringLiteral("webchat") : ms;
    };
    const QString type = resolvedType(input);
    auto record = sanitizeReferenceValues(input).toObject();
    if (type == "webchat" && input.value("message").isString())
        record["message"] = input.value("message");
    QJsonObject wire = record;
    wire["_zaloPcRecord"] = record;
    wire["uidFrom"] = record.value("fromUid");
    wire["idTo"] = record.value("toUid");
    wire["content"] = record.value("message");
    wire["msgType"] = type;
    if (record.contains("properties")) wire["propertyExt"] = record.value("properties");
    if (type == "chat.photo" || type == "chat.gif" || type == "chat.doodle" || type == "chat.video.msg") {
        auto body = jsonObjectOf(record.value("message"));
        QString href = body.value("oriUrl").toString();
        if (href.isEmpty()) href = body.value("hdUrl").toString();
        if (href.isEmpty()) href = body.value("normalUrl").toString();
        body["href"] = href;
        QString thumb = body.value("thumbUrl").toString();
        if (thumb.isEmpty() && type != "chat.video.msg") thumb = body.value("normalUrl").toString();
        if (thumb.isEmpty() && type != "chat.video.msg") thumb = href;
        if (thumb.isEmpty()) body.remove("thumb");
        else body["thumb"] = thumb;
        wire["content"] = body;
    }
    qint64 ts = record.value("sendDttm").toVariant().toLongLong();
    if (ts <= 0) ts = record.value("serverTime").toVariant().toLongLong();
    if (ts <= 0) ts = record.value("localDttm").toVariant().toLongLong();
    wire["ts"] = ts;
    if (!wire.contains("quote")) wire["quote"] = QJsonValue::Null;
    return wire;
}
QJsonObject toPc(const QJsonObject& wire, const QString& uid, bool group) {
    QJsonObject pc = wire.value("_zaloPcRecord").toObject();
    const bool original = !pc.isEmpty();
    for (auto i = wire.begin(); i != wire.end(); ++i) {
        if (i.key() != "_zaloPcRecord" && i.key() != "content" && i.key() != "msgType") pc[i.key()] = i.value();
    }
    const QString type = wire.value("msgType").toString("webchat");
    pc["originMsgType"] = type;
    if (!original) pc["message"] = wire.value("content");
    pc["fromUid"] = wire.value("uidFrom").toVariant().toString() == "0" ? QJsonValue(uid) : wire.value("uidFrom");
    const QString from = pc.value("fromUid").toVariant().toString();
    QString conversation = group || from == uid ? wire.value("idTo").toVariant().toString() : from;
    if (group && !conversation.startsWith('g')) conversation.prepend('g');
    pc["toUid"] = conversation;
    if (!original && (type == "chat.photo" || type == "chat.gif" || type == "chat.doodle" || type == "chat.video.msg")) {
        auto body = wire.value("content").toObject();
        const auto params = jsonObjectOf(body.value("params"));
        QString originalUrl = params.value("hd").toString();
        if (originalUrl.isEmpty()) originalUrl = body.value("href").toString();
        body["oriUrl"] = originalUrl;
        if (params.contains("hd")) body["hdUrl"] = params.value("hd");
        if (type != "chat.video.msg") body["normalUrl"] = body.value("href");
        body["thumbUrl"] = body.value("thumb");
        pc["message"] = body;
    }
    pc["sendDttm"] = QString::number(wire.value("ts").toVariant().toLongLong());
    pc["serverTime"] = pc.value("sendDttm");
    pc["localDttm"] = wire.value("ts");
    pc["z_parsedTokens"] = QJsonValue::Null;
    if (wire.contains("propertyExt")) pc["properties"] = wire.value("propertyExt");
    pc["isGroup"] = group;
    for (const auto* field : {"st", "at", "cmd", "subState", "e2eeStatus"}) if (!pc.contains(field)) pc[field] = -1;
    if (!pc.contains("msgType")) {
        static const QHash<QString, int> types{{"webchat", 1}, {"chat.photo", 2}, {"chat.voice", 3},
            {"chat.sticker", 4}, {"chat.doodle", 5}, {"chat.gif", 7}, {"chat.location.new", 17},
            {"chat.video.msg", 18}, {"share.file", 19}, {"chat.recommended", 6}, {"chat.undo", 20},
            {"chat.list.action", 21}, {"chat.ecard", 25}, {"group.poll", 26}, {"chat.todo", 2506},
            {"chat.delete.everyone", -27}, {"chat.webcontent", 52}, {"chat.webcontent.v2", 53}};
        if (!types.contains(type)) return {};
        pc["msgType"] = types.value(type);
    }
    return pc;
}
QString resourcePath(const QJsonObject& record, const QString& url, const QString& kind, const QString& uid) {
    auto segment = [](const QString& value) {
        return !value.isEmpty() && value != "." && value != ".." && !value.contains('/')
            && !value.contains('\\') && !value.contains(':') && !value.contains(QChar(0));
    };
    QString from = record.value("fromUid").toVariant().toString();
    if (from == "0") from = uid;
    const QString conv = record.value("toUid").toVariant().toString();
    const QString cli = record.value("cliMsgId").toVariant().toString();
    if (!segment(uid) || !segment(from) || !segment(conv) || !segment(cli)) return {};
    QString name = cli + '_' + from + '_' + conv;
    QString folder;
    if (kind == "photos") {
        QString extUrl = url.section("?e2esession", 0, 0);
        const QString leaf = extUrl.mid(extUrl.lastIndexOf('/') + 1);
        const int dot = leaf.lastIndexOf('.');
        QString extension = dot > 0 ? leaf.mid(dot) : QString();
        static const QRegularExpression extensionTail(QStringLiteral("[^.a-zA-Z0-9].+$"));
        extension.remove(extensionTail);
        name += '_' + QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Md5).toHex()) + extension;
        if (record.value("originMsgType").toString() == "chat.gif" && !name.endsWith(".gif")) name += ".gif";
        folder = "picture";
    } else if (kind == "videos") folder = "video";
    else if (kind == "voice") folder = "voice";
    else if (kind == "files") folder = "file";
    else return {};
    if (!segment(name)) return {};
    return uid + "/ZaloDownloads/resource/" + conv + '/' + folder + '/' + name;
}
namespace {
constexpr qint64 tarTrailerBytes = 1024;
bool fail(QString* error, const QString& message) {
    if (error) *error = message;
    return false;
}
bool validKey(const QByteArray& key) {
    return key.size() == 32 && std::all_of(key.cbegin(), key.cend(), [](char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
    });
}
bool safe(const QString& path) {
    if (path.isEmpty() || path.size() > 1024 || path.startsWith('/') || path.contains('\\') || path.contains(QChar(0))) return false;
    for (const auto& part : path.split('/'))
        if (part.isEmpty() || part == "." || part == ".." || part.contains(':')) return false;
    return true;
}
bool knownMember(const QString& path, const QString& uid, bool directory) {
    if (!safe(path)) return false;
    const auto parts = path.split('/');
    if (parts.first() != uid) return false;
    if (parts.size() == 1) return directory;
    if (parts[1] != "ZaloDownloads") return false;
    if (parts.size() == 2) return directory;
    const auto& section = parts[2];
    static const QSet<QString> buckets{"picture", "video", "voice", "file", "fileNoise"};
    if (section == "database") {
        if (directory) return parts.size() == 3;
        return parts.size() == 4
            && (parts[3] == uid + "_zmessage.zdb" || parts[3] == uid + "_zconversation.zdb");
    }
    if (section == "resource") {
        if (parts.size() >= 5 && !buckets.contains(parts[4])) return false;
        return directory ? parts.size() <= 5 : parts.size() == 6;
    }
    if (!buckets.contains(section)) return false;
    return directory ? parts.size() <= 4 : parts.size() >= 4 && parts.size() <= 5;
}
template <typename Source, typename Sink>
bool copyBytes(Source& source, Sink& target, qint64 count, const Cancel& cancel,
               const std::function<bool()>& afterChunk = {}) {
    QByteArray buffer(65536, Qt::Uninitialized);
    while (count > 0 && !cancel.load()) {
        const qint64 read = source.read(buffer.data(), qMin<qint64>(count, buffer.size()));
        if (read <= 0 || target.write(buffer.constData(), read) != read) return false;
        count -= read;
        if (afterChunk && !afterChunk()) return false;
    }
    return count == 0 && !cancel.load();
}
class Cipher {
public:
    Cipher(const QByteArray& key, bool encrypt) {
        if (!validKey(key)) return;
        QByteArray digest = QCryptographicHash::hash(key, QCryptographicHash::Sha256);
        std::array<unsigned char, 16> iv{};
        std::memcpy(iv.data(), "zie", 3);
        std::memcpy(iv.data() + 3, key.constData(), 13);
        m_ok = m_ctx && EVP_CipherInit_ex(m_ctx.get(), EVP_aes_256_cbc(), nullptr,
            reinterpret_cast<const unsigned char*>(digest.constData()), iv.data(), encrypt ? 1 : 0) == 1;
        OPENSSL_cleanse(digest.data(), size_t(digest.size()));
        OPENSSL_cleanse(iv.data(), iv.size());
    }
    bool ok() const { return m_ok; }
    bool update(const char* data, qint64 inputSize, QByteArray* output) {
        output->resize(inputSize + EVP_MAX_BLOCK_LENGTH);
        int size = 0;
        m_ok = m_ok && EVP_CipherUpdate(m_ctx.get(), reinterpret_cast<unsigned char*>(output->data()), &size,
            reinterpret_cast<const unsigned char*>(data), int(inputSize)) == 1;
        output->resize(m_ok ? size : 0);
        return m_ok;
    }
    bool finish(QByteArray* output) {
        output->resize(EVP_MAX_BLOCK_LENGTH);
        int size = 0;
        m_ok = m_ok && EVP_CipherFinal_ex(m_ctx.get(), reinterpret_cast<unsigned char*>(output->data()), &size) == 1;
        output->resize(m_ok ? size : 0);
        return m_ok;
    }

private:
    std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> m_ctx{EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free};
    bool m_ok = false;
};
class PlainReader {
public:
    PlainReader(QIODevice& input, const QByteArray& key, const Cancel& cancel)
        : m_input(input), m_cipher(key, false), m_cancel(cancel) {}
    bool ok() const { return m_cipher.ok(); }
    bool failed() const { return m_failed; }
    bool finished() const { return m_done && !m_failed; }
    qint64 remainingBound() const { return m_input.size() - m_input.pos() + available(); }
    qint64 read(char* dst, qint64 count) {
        while (available() < count && fill()) {}
        const qint64 take = qMin(count, available());
        if (take > 0) std::memcpy(dst, m_buffer.constData() + m_offset, size_t(take));
        m_offset += take;
        if (m_offset >= (1 << 20)) {
            m_buffer.remove(0, m_offset);
            m_offset = 0;
        }
        return take;
    }
    QByteArray read(qint64 count) {
        QByteArray out(qMax<qint64>(0, count), Qt::Uninitialized);
        const qint64 got = read(out.data(), count);
        out.resize(got);
        return out;
    }
    bool atEnd() {
        while (available() == 0) if (!fill()) return true;
        return false;
    }

private:
    qint64 available() const { return m_buffer.size() - m_offset; }
    bool fill() {
        if (m_done) return false;
        if (m_cancel.load()) {
            m_done = m_failed = true;
        } else if (!m_input.atEnd()) {
            const qint64 got = m_input.read(m_inBuf.data(), m_inBuf.size());
            if (got <= 0 || !m_cipher.update(m_inBuf.constData(), got, &m_chunkBuf)) m_done = m_failed = true;
        } else {
            m_done = true;
            m_failed = !m_cipher.finish(&m_chunkBuf);
        }
        if (m_failed) return false;
        m_buffer.append(m_chunkBuf);
        return true;
    }
    QIODevice& m_input;
    Cipher m_cipher;
    const Cancel& m_cancel;
    QByteArray m_inBuf{65536, Qt::Uninitialized};
    QByteArray m_chunkBuf;
    QByteArray m_buffer;
    qint64 m_offset = 0;
    bool m_done = false;
    bool m_failed = false;
};
class CipherWriter {
public:
    CipherWriter(QIODevice& output, const QByteArray& key) : m_output(output), m_cipher(key, true) {}
    bool ok() const { return m_cipher.ok() && !m_failed; }
    qint64 written() const { return m_written; }
    qint64 write(const char* data, qint64 size) {
        if (m_failed || !m_cipher.update(data, size, &m_outBuf) || m_output.write(m_outBuf) != m_outBuf.size()) {
            m_failed = true;
            return -1;
        }
        m_written += size;
        return size;
    }
    qint64 write(const QByteArray& data) {
        return write(data.constData(), data.size());
    }
    bool finish() {
        m_failed = m_failed || !m_cipher.finish(&m_outBuf) || m_output.write(m_outBuf) != m_outBuf.size();
        return !m_failed;
    }

private:
    QIODevice& m_output;
    Cipher m_cipher;
    QByteArray m_outBuf;
    qint64 m_written = 0;
    bool m_failed = false;
};
QByteArray field(const QByteArray& header, int start, int size) {
    return header.mid(start, size).split('\0').first();
}
bool number(const QByteArray& data, quint64* value) {
    const QByteArray text = QByteArray(data).replace(QByteArray(1, '\0'), QByteArray()).trimmed();
    if (text.isEmpty()) { *value = 0; return true; }
    for (char c : text) if (c < '0' || c > '7') return false;
    bool ok = false;
    *value = text.toULongLong(&ok, 8);
    return ok;
}
}

Key::Key(QByteArray bytes) : m_bytes(std::move(bytes)) {}
Key::~Key() { OPENSSL_cleanse(m_bytes.data(), size_t(m_bytes.size())); }

KeyPtr takeLoginKey(QByteArray& response, const QString& owner) {
    const auto erase = qScopeGuard([&] { OPENSSL_cleanse(response.data(), size_t(response.size())); });
    if (owner.isEmpty() || response.isEmpty() || response.size() > (1 << 20)) return {};
    constexpr auto field = "\"dkey\"";
    auto offset = response.indexOf(field);
    if (offset < 0 || response.indexOf(field, offset + 6) >= 0) return {};
    offset += 6;
    auto skipSpace = [&] {
        while (offset < response.size() && QByteArrayView(" \t\r\n").contains(response.at(offset))) ++offset;
    };
    skipSpace();
    if (offset == response.size() || response.at(offset++) != ':') return {};
    skipSpace();
    if (response.size() - offset < 34 || response.at(offset++) != '"' || response.at(offset + 32) != '"') return {};
    QByteArray bytes(response.constData() + offset, 32);
    auto key = std::make_shared<Key>(std::move(bytes));
    if (!validKey(key->bytes())) return {};
    std::memset(response.data() + offset, '*', 32);
    const auto root = QJsonDocument::fromJson(response).object();
    const auto info = root.value("data").toObject();
    if (root.value("error_code").toInt(-1) != 0 || info.value("uid").toVariant().toString() != owner
        || info.value("dkey").toString() != QString(32, '*')) return {};
    return key;
}

bool unpack(const QString& source, const QString& directory, const QString& uid,
            KeyPtr key, const Cancel& cancel, QString* error) {
    static const QRegularExpression kDigits(QStringLiteral("^[0-9]+$"));
    if (!kDigits.match(uid).hasMatch())
        return fail(error, QStringLiteral("Invalid account UID."));
    if (!QDir().mkpath(directory)) return fail(error, QStringLiteral("Cannot create staging directory."));
    QFile input(source);
    if (!key || !QFileInfo(source).isFile() || !input.open(QIODevice::ReadOnly) || input.size() > maxBackupBytes
        || input.size() == 0 || input.size() % 16 != 0)
        return fail(error, QStringLiteral("Invalid or unreadable Zalo PC backup."));
    PlainReader tar(input, key->bytes(), cancel);
    key.reset();
    if (!tar.ok()) return fail(error, QStringLiteral("Cannot initialize Zalo PC cipher."));
    QStringList written;
    bool complete = false;
    const auto discard = qScopeGuard([&] {
        if (!complete) for (const auto& path : std::as_const(written)) QFile::remove(path);
    });
    QSet<QString> seen;
    QString paxPath;
    bool ended = false;
    int entries = 0;
    while (!tar.atEnd()) {
        if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
        const QByteArray header = tar.read(512);
        if (header.size() != 512) return fail(error, QStringLiteral("Truncated tar header."));
        if (header == QByteArray(512, '\0')) {
            if (tar.read(512) != QByteArray(512, '\0')) return fail(error, QStringLiteral("Missing tar terminator."));
            while (!tar.atEnd()) {
                if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
                const auto tail = tar.read(65536);
                if (tail != QByteArray(tail.size(), '\0')) return fail(error, QStringLiteral("Unexpected tar trailer."));
            }
            ended = true;
            break;
        }
        quint64 size = 0, checksum = 0;
        quint64 actual = 0;
        for (int i = 0; i < 512; ++i) actual += (i >= 148 && i < 156) ? 32 : static_cast<unsigned char>(header[i]);
        if (!number(header.mid(148, 8), &checksum) || actual != checksum
            || !number(header.mid(124, 12), &size) || size > quint64(maxBackupBytes)
            || size > quint64(tar.remainingBound()) || ++entries > maxBackupEntries)
            return fail(error, QStringLiteral("Invalid tar header or archive limit exceeded."));
        QString path = QString::fromUtf8(field(header, 0, 100));
        const QString prefix = QString::fromUtf8(field(header, 345, 155));
        if (!prefix.isEmpty()) path = prefix + '/' + path;
        const char type = header[156];
        if (type == 'x') {
            if (size > 65536 || !paxPath.isEmpty()) return fail(error, QStringLiteral("Invalid PAX header."));
            const QByteArray pax = tar.read(qint64(size));
            if (pax.size() != qint64(size)) return fail(error, QStringLiteral("Truncated PAX header."));
            int offset = 0;
            while (offset < pax.size()) {
                const int space = pax.indexOf(' ', offset);
                bool ok = false;
                const int length = pax.mid(offset, space - offset).toInt(&ok);
                if (space < offset || !ok || length <= space - offset + 1 || length > pax.size() - offset
                    || pax.at(offset + length - 1) != '\n')
                    return fail(error, QStringLiteral("Invalid PAX record."));
                const QByteArray value = pax.mid(space + 1, offset + length - space - 2);
                if (value.startsWith("path=")) {
                    if (!paxPath.isEmpty() || value.size() == 5) return fail(error, QStringLiteral("Invalid PAX path."));
                    paxPath = QString::fromUtf8(value.mid(5));
                }
                else if (value.startsWith("linkpath=") || value.startsWith("size="))
                    return fail(error, QStringLiteral("Unsupported PAX record."));
                offset += length;
            }
        } else {
            if (!paxPath.isEmpty()) { path = paxPath; paxPath.clear(); }
            if (path.endsWith('/')) path.chop(1);
            const bool isDirectory = type == '5' && size == 0;
            if (!isDirectory && type != '0' && type != '\0')
                return fail(error, QStringLiteral("Tar links and special entries are unsupported."));
            if (!knownMember(path, uid, isDirectory))
                return fail(error, QStringLiteral("Backup belongs to another account or contains an unsupported entry."));
            if (seen.contains(path)) return fail(error, QStringLiteral("Duplicate tar entry."));
            seen.insert(path);
            if (!isDirectory) {
                const QString target = extractedPath(directory, path);
                QFile out(target);
                if (!out.open(QIODevice::WriteOnly | QIODevice::NewOnly))
                    return fail(error, QStringLiteral("Cannot extract Zalo PC backup."));
                written.append(target);
                if (!out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
                    || !copyBytes(tar, out, qint64(size), cancel) || !out.flush())
                    return fail(error, cancel.load() ? QStringLiteral("Cancelled.") : QStringLiteral("Cannot extract Zalo PC backup."));
            }
        }
        const qint64 padding = (512 - qint64(size % 512)) % 512;
        if (tar.read(padding).size() != padding) return fail(error, QStringLiteral("Truncated tar entry."));
    }
    if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
    if (!tar.finished()) return fail(error, QStringLiteral("Wrong Zalo PC key or damaged backup."));
    if (!ended || !paxPath.isEmpty()) return fail(error, QStringLiteral("Incomplete tar archive."));
    if (!seen.contains(databasePath({}, uid, "zmessage")) || !seen.contains(databasePath({}, uid, "zconversation")))
        return fail(error, QStringLiteral("Missing Zalo PC database."));
    complete = true;
    return true;
}

bool pack(const QString& directory, const QString& destination, KeyPtr key,
          const Cancel& cancel, QString* error, const Progress& progress) {
    const QFileInfo destinationInfo(destination);
    if (!key || !destinationInfo.isAbsolute() || destinationInfo.isSymLink()
        || (destinationInfo.exists() && !destinationInfo.isFile()))
        return fail(error, QStringLiteral("Invalid backup destination."));
    QTemporaryFile out(QDir(destinationInfo.absolutePath()).filePath(QStringLiteral(".zalos-pc-backup-XXXXXX")));
    if (!out.open() || !out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner))
        return fail(error, QStringLiteral("Cannot open export destination."));
    CipherWriter tar(out, key->bytes());
    key.reset();
    if (!tar.ok()) return fail(error, QStringLiteral("Cannot initialize Zalo PC cipher."));
    qint64 totalBytes = 0;
    for (QDirIterator sizes(directory, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories); sizes.hasNext();) {
        sizes.next();
        totalBytes += sizes.fileInfo().size() + 512;
    }
    constexpr qint64 syncEvery = qint64(256) * 1024 * 1024;
    qint64 nextSync = syncEvery;
    qint64 nextReport = 0;
    const auto settle = [&]() {
        if (tar.written() >= nextSync) {
            if (!out.flush()) return false;
#ifdef Q_OS_UNIX
            if (::fsync(out.handle()) != 0) return false;
#endif
            nextSync = tar.written() + syncEvery;
        }
        if (progress && totalBytes > 0 && tar.written() >= nextReport) {
            progress(qBound(0.0, qreal(tar.written()) / qreal(totalBytes), 0.99));
            nextReport = tar.written() + qMax<qint64>(totalBytes / 200, 1 << 20);
        }
        return true;
    };
    QDirIterator it(directory, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    int entries = 0;
    while (it.hasNext()) {
        if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
        const QString source = it.next();
        if (++entries > maxBackupEntries) return fail(error, QStringLiteral("Tar entry limit exceeded."));
        const QByteArray path = QDir(directory).relativeFilePath(source).toUtf8();
        QByteArray name = path, prefix;
        if (name.size() > 100) {
            const int split = path.lastIndexOf('/', 155);
            if (split < 0 || path.size() - split - 1 > 100) return fail(error, QStringLiteral("Tar path is too long."));
            prefix = path.left(split);
            name = path.mid(split + 1);
        }
        QFile in(source);
        if (!in.open(QIODevice::ReadOnly) || in.size() >= (qint64(1) << 33))
            return fail(error, QStringLiteral("Cannot read export entry."));
        const auto padding = (512 - in.size() % 512) % 512;
        if (tar.written() + 512 + in.size() + padding + tarTrailerBytes + 16 > maxBackupBytes)
            return fail(error, QStringLiteral("Tar export limit exceeded."));
        QByteArray header(512, '\0');
        auto put = [&](int offset, const QByteArray& data) { std::memcpy(header.data() + offset, data.constData(), size_t(data.size())); };
        put(0, name); put(100, "0000600"); put(108, "0000000"); put(116, "0000000");
        put(124, QByteArray::number(in.size(), 8).rightJustified(11, '0'));
        put(136, "00000000000"); put(148, QByteArray(8, ' '));
        header[156] = '0'; put(257, "ustar"); put(263, "00"); put(345, prefix);
        quint64 checksum = 0;
        for (unsigned char c : header) checksum += c;
        put(148, QByteArray::number(checksum, 8).rightJustified(6, '0') + QByteArray("\0 ", 2));
        if (tar.write(header) != 512 || !copyBytes(in, tar, in.size(), cancel, settle))
            return fail(error, QStringLiteral("Cannot write tar entry."));
        const QByteArray pad(padding, '\0');
        if (tar.write(pad) != pad.size() || !settle()) return fail(error, QStringLiteral("Cannot write tar padding."));
    }
    if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
    if (tar.write(QByteArray(tarTrailerBytes, '\0')) != tarTrailerBytes || !tar.finish())
        return fail(error, QStringLiteral("Cannot finish Zalo PC backup."));
    if (!out.flush()) return fail(error, QStringLiteral("Cannot flush Zalo PC backup."));
#ifdef Q_OS_UNIX
    if (::fsync(out.handle()) != 0) return fail(error, QStringLiteral("Cannot sync Zalo PC backup."));
#endif
    out.close();
    if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
    if (progress) progress(1.0);
    const auto temporaryName = QFile::encodeName(out.fileName());
    const auto selectedName = QFile::encodeName(destination);
    return std::rename(temporaryName.constData(), selectedName.constData()) == 0
        || fail(error, QStringLiteral("Cannot commit Zalo PC backup."));
}

QString databasePath(const QString& directory, const QString& uid, const QString& table) {
    const auto member = uid + "/ZaloDownloads/database/" + uid + '_' + table + ".zdb";
    return directory.isEmpty() ? member : QDir(directory).filePath(member);
}

QString extractedPath(const QString& directory, const QString& member) {
    if (!safe(member)) return {};
    const auto name = QCryptographicHash::hash(member.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QDir(directory).filePath(QStringLiteral("member-") + QString::fromLatin1(name));
}
}
