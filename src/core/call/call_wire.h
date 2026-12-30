#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

#include <optional>

class QTemporaryFile;

namespace Zalos::Core::Call::CallWire {

struct FrameChunks {
    struct Pending {
        QList<QByteArray> parts;
        QList<bool> have;
        int received{0};
    };
    QHash<QByteArray, Pending> pending;
    QList<QByteArray> order;
    void clear() {
        pending.clear();
        order.clear();
    }
};

QString recordingFolder();
QString findEngine();
QString audioEngineFor(const QString& callEnginePath);
bool writeKeyFile(QTemporaryFile* file, const QByteArray& key);
bool tokenMatches(const QByteArray& got, const QByteArray& expected);
QStringList engineArguments(quint16 recvPort, quint16 sendPort, quint16 uiPort, const QString& keyFile);
QProcessEnvironment engineEnvironment(QProcessEnvironment base, const QString& token, const QString& uiToken);
struct SignalRequest {
    QString path;
    QJsonObject params;
};
std::optional<SignalRequest> signalRequest(int command, const QJsonObject& d, const QString& imei);
bool placedByOwnAccount(const QString& act, const QJsonObject& data, const QString& ownUid);
QJsonObject groupEndParams(const QJsonObject& d);
QByteArray encodeFrame(const QJsonObject& frame, const QByteArray& key);
QList<QJsonObject> decodeFrames(QByteArray& buffer, const QByteArray& key, FrameChunks* chunks);

}
