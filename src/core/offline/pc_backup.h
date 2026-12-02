#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <atomic>
#include <functional>
#include <memory>

namespace Zalos::Core::Offline::PcBackup {
using Cancel = std::atomic<bool>;
inline constexpr qint64 maxBackupBytes = qint64(32) << 30;
inline constexpr int maxBackupEntries = 200000;
class Key {
public:
    explicit Key(QByteArray bytes);
    ~Key();
    Key(const Key&) = delete;
    Key& operator=(const Key&) = delete;
    const QByteArray& bytes() const { return m_bytes; }

private:
    QByteArray m_bytes;
};
using KeyPtr = std::shared_ptr<const Key>;
KeyPtr takeLoginKey(QByteArray& response, const QString& owner);
bool unpack(const QString& source, const QString& directory, const QString& uid,
            KeyPtr key, const Cancel& cancel, QString* error);
bool pack(const QString& directory, const QString& destination, KeyPtr key,
          const Cancel& cancel, QString* error);
QString databasePath(const QString& directory, const QString& uid, const QString& table);
QString extractedPath(const QString& directory, const QString& member);
QJsonObject toWire(const QJsonObject& record);
QJsonObject toPc(const QJsonObject& wire, const QString& uid, bool group);
QString resourcePath(const QJsonObject& record, const QString& url, const QString& kind, const QString& uid);
bool stageImport(const QString& directory, const QString& uid, const Cancel& cancel, QString* error);
enum class ExportIssue { None, MissingOriginal, UnsupportedMessage };
bool stageExport(const QString& snapshot, const QString& mediaIndex, const QString& mediaRoot,
                 const QString& directory, const QString& uid, const Cancel& cancel, QString* error,
                 int* localNoticesSkipped = nullptr, ExportIssue* issue = nullptr, int* missingMedia = nullptr,
                 int* unsupportedMedia = nullptr);
}
