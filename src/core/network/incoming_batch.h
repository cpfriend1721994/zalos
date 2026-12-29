#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QPair>
#include <QString>
#include <QVector>

#include "models/message_model.h"
#include "offline/offline_store.h"

namespace Zalos::Core::Network {

struct Recall {
    QString thread;
    QString placeholder;
    QString kind;
    QString actor;
    qint64 ts{0};
};

struct RecallTexts {
    QString deleted;
    QString recalled;
};

struct IncomingRecalls {
    QHash<QString, Recall> byTarget;
    QVector<bool> carriers;
};

struct PendingNotice {
    QString title;
    QString body;
    QString msgId;
};

struct NoticeRules {
    bool whileOpen{false};
    bool sound{false};
    bool popup{false};
};

struct NoticeScene {
    bool chatOpen{false};
    bool focused{false};
    bool callRinging{false};
};

struct NoticePlan {
    bool sound{false};
    bool popup{false};
};

struct IncomingBatch {
    const bool isGroup;
    const bool isOld;
    const bool replayed{false};
    QHash<QString, Recall> recalls;
    QHash<QString, QVector<Models::MessageItem>> resident;
    QHash<QString, QJsonObject> raws;
    QHash<QString, QVector<QPair<Models::MessageItem, QJsonObject>>> cold;
    QHash<QString, QHash<QString, Offline::ZaloOfflineStore::Tombstone>> tombstones;
    QHash<QString, PendingNotice> notices;
    QHash<QString, qulonglong> ownNewest;
    QJsonArray receipts;
    bool playSound{false};
    bool noticeSourcesDirty{false};
};

QString actorOf(const QString& uid, const QString& myUid);
qulonglong numericMessageId(const QString& msgId);
IncomingRecalls recallsIn(const QJsonArray& messages, bool isGroup, const QString& myUid, const RecallTexts& texts);
bool mentionsUser(const Models::MessageItem& item, const QString& myUid);
NoticePlan noticePlan(const NoticeRules& rules, const NoticeScene& scene);
PendingNotice noticeFor(const Models::MessageItem& item, const QString& groupName, bool isGroup, const QString& sender,
                        const QString& preview);

}
