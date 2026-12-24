#include "call_wire.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QTemporaryFile>

#include <atomic>
#include <utility>

#include "network/zalo_crypto.h"

namespace Zalos::Core::Call::CallWire {

namespace {

constexpr int kMaxHexPerFrame = 4000;

}

bool tokenMatches(const QByteArray& got, const QByteArray& expected) {
    if (expected.isEmpty() || got.size() != expected.size()) return false;
    unsigned char diff = 0;
    for (qsizetype i = 0; i < expected.size(); ++i)
        diff |= static_cast<unsigned char>(got.at(i) ^ expected.at(i));
    return diff == 0;
}

QStringList engineArguments(quint16 recvPort, quint16 sendPort, quint16 uiPort, const QString& keyFile) {
    QStringList args{QStringLiteral("--recv"), QString::number(recvPort),
                     QStringLiteral("--send"), QString::number(sendPort),
                     QStringLiteral("--media"), QStringLiteral("zrtc"), QStringLiteral("--send-udp"), QStringLiteral("--group"),
                     QStringLiteral("--key-file"), keyFile,
                     QStringLiteral("--ui-port"), QString::number(uiPort)};
    const QString logDir = qEnvironmentVariable("ZALOS_CALL_LOG_DIR");
    if (!logDir.isEmpty()) args << QStringLiteral("--log-dir") << logDir;
    return args;
}

QString recordingFolder() {
    return QStandardPaths::writableLocation(QStandardPaths::MusicLocation) + QStringLiteral("/Zalos/CallRecordings");
}

QProcessEnvironment engineEnvironment(QProcessEnvironment base, const QString& token, const QString& uiToken) {
    base.insert(QStringLiteral("ZCALL_TOKEN"), token);
    base.insert(QStringLiteral("ZCALL_UI_TOKEN"), uiToken);
    base.insert(QStringLiteral("ZCALL_RECORD_DIR"), recordingFolder());
    return base;
}

QString findEngine() {
    const QString app = QCoreApplication::applicationDirPath();
    QStringList candidates{app + QStringLiteral("/../libexec/zalos/zalos-call")};
#ifdef ZALOS_CALL_BUILD_PATH
    candidates << QStringLiteral(ZALOS_CALL_BUILD_PATH);
#endif
    for (const QString& candidate : candidates) {
        if (QFileInfo(candidate).isExecutable()) return QDir::cleanPath(candidate);
    }
    return {};
}

QString audioEngineFor(const QString& callEnginePath) {
    if (callEnginePath.isEmpty()) return {};
    const QString candidate = QFileInfo(callEnginePath).absolutePath() + QStringLiteral("/zalos-call-audio");
    return QFileInfo(candidate).isExecutable() ? candidate : QString();
}

bool writeKeyFile(QTemporaryFile* file, const QByteArray& key) {
    if (!file || key.size() != 16) return false;
    if (!file->isOpen() && !file->open()) return false;
    file->setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    file->resize(0);
    file->seek(0);
    const QByteArray line = key.toBase64() + "\n";
    return file->write(line) == line.size() && file->flush();
}

QByteArray encodeFrame(const QJsonObject& frame, const QByteArray& key) {
    const QByteArray hex = Network::ZaloCrypto::aesCbcEncrypt(key, QJsonDocument(frame).toJson(QJsonDocument::Compact)).toHex();
    if (hex.size() <= kMaxHexPerFrame) return hex + '$';
    const int total = int((hex.size() + kMaxHexPerFrame - 1) / kMaxHexPerFrame);
    static std::atomic<quint64> nextChunkId{0};
    const QByteArray id = QByteArray::number(++nextChunkId);
    const QByteArray totalText = QByteArray::number(total);
    QByteArray out;
    out.reserve(hex.size() + qint64(total) * (id.size() + totalText.size() + 16));
    for (int i = 0; i < total; ++i) {
        out.append(hex.mid(qint64(i) * kMaxHexPerFrame, kMaxHexPerFrame));
        out.append('#').append(id).append('#').append(totalText).append('#').append(QByteArray::number(i)).append("#$");
    }
    return out;
}

QList<QJsonObject> decodeFrames(QByteArray& buffer, const QByteArray& key, FrameChunks* chunks) {
    QList<QJsonObject> frames;
    qsizetype pos = 0;
    qsizetype end;
    while ((end = buffer.indexOf('$', pos)) >= 0) {
        const QByteArray token = buffer.mid(pos, end - pos);
        pos = end + 1;
        if (token.isEmpty()) continue;

        QByteArray hex;
        if (token.contains('#')) {
            const QList<QByteArray> f = token.split('#');
            if (f.size() < 4 || !chunks) continue;
            const QByteArray& id = f.at(1);
            const int total = f.at(2).toInt();
            const int index = f.at(3).toInt();
            if (total <= 0 || total > 4096 || index < 0 || index >= total) continue;
            auto it = chunks->pending.find(id);
            if (it == chunks->pending.end()) {
                while (chunks->pending.size() >= 64 && !chunks->order.isEmpty())
                    chunks->pending.remove(chunks->order.takeFirst());
                chunks->order.append(id);
                it = chunks->pending.insert(id, FrameChunks::Pending{});
            }
            FrameChunks::Pending& p = it.value();
            if (p.parts.size() < total) {
                p.parts.resize(total);
                p.have.resize(total, false);
            }
            if (!p.have.at(index)) {
                p.have[index] = true;
                ++p.received;
            }
            p.parts[index] = f.at(0);
            if (p.received < p.parts.size()) continue;
            qsizetype size = 0;
            for (const QByteArray& part : std::as_const(p.parts)) size += part.size();
            hex.reserve(size);
            for (const QByteArray& part : std::as_const(p.parts)) hex += part;
            chunks->pending.erase(it);
            chunks->order.removeOne(id);
        } else {
            hex = token;
        }
        bool ok = false;
        const QByteArray plain = Network::ZaloCrypto::aesCbcDecrypt(key, QByteArray::fromHex(hex), &ok);
        const QJsonObject obj = QJsonDocument::fromJson(plain).object();
        if (ok && !obj.isEmpty()) frames.append(obj);
    }
    if (pos > 0) buffer.remove(0, pos);
    return frames;
}

bool peerSignalRequest(int command, const QJsonObject& d, const QString& imei, QString& path, QJsonObject& params) {
    switch (command) {
        case 411:
        case 413:
            path = command == 411 ? QStringLiteral("/api/voicecall/holdreq") : QStringLiteral("/api/voicecall/unholdreq");
            params = {{"toId", d.value("toId")}, {"callId", d.value("callId")}};
            return true;
        case 412:
        case 414:
            path = command == 412 ? QStringLiteral("/api/voicecall/holdresp") : QStringLiteral("/api/voicecall/unholdresp");
            params = {{"toId", d.value("toId")}, {"callId", d.value("callId")}, {"status", d.value("status").toInt(0)}};
            return true;
        case 12043:
            path = QStringLiteral("/api/voicecall/group/join");
            params = QJsonObject();
            for (const char* key : {"userId", "callId", "hostCall", "status", "srcJoinCall", "audioState", "videoState", "data"}) {
                params.insert(QLatin1String(key), d.value(QLatin1String(key)));
            }
            return true;
        case 12056:
            path = QStringLiteral("/api/voicecall/requestaudio2video");
            break;
        case 12065:
            path = QStringLiteral("/api/voicecall/sharescreen");
            break;
        default:
            return false;
    }
    params = {{"callId", d.value("callId")}, {"calleeId", d.value("calleeId")}, {"toId", d.value("toId")},
              {"uidTo", d.value("uidTo")}, {"status", d.value("status")}, {"imei", imei}};
    return true;
}

}
