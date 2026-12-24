#pragma once

#include <QByteArray>
#include <QMap>
#include <QSet>
#include <QString>
#include <QVector>

#include <memory>
#include <optional>

#include "crypto/db_cross.h"
#include "sync/v2/sync_v2_frames.h"

namespace Zalos::Core::Sync::PhoneBackup {

struct Row {
    QString globalMsgId;
    QString cliMsgId;
    int msgType{0};
    qint64 ts{0};
    QString senderId;
    QString text;
    QByteArray binNet;
    Crypto::BinNetMessage parsedBin;
    bool hasParsedBin{false};
    qint64 ttl{0};
    std::optional<V2::ParsedSyncV2Quote> v2Quote;
    QVector<V2::ParsedSyncV2Mention> v2Mentions;
};

struct Conversation {
    QString plainId;
    bool isGroup{false};
    QVector<Row> rows;
    int sourceRows{0};
    QString sourceFile;
    int rowCount{0};
};

struct Scan {
    QVector<Conversation> conversations;
    QSet<QString> users;
    QSet<QString> groups;
    QString error;
    int files{0};
    int badName{0};
    int noRows{0};
    QMap<QString, int> badNameShapes;
};

class Reader {
public:
    explicit Reader(const QString& path);
    ~Reader();

    bool isOpen() const;
    QString error() const;
    int sourceRows() const;
    QVector<Row> next(int maxRows);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

bool isDigits(const QString& text);
Scan scan(const QString& dir, const QString& ownPlainUid);

}
