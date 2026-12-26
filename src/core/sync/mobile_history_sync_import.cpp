#include "mobile_history_sync.h"
#include "mobile_history_sync_internal.h"

#include "base/media_caption.h"

#include <algorithm>
#include <memory>
#include <utility>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QPointer>
#include <QRegularExpression>
#include <QThreadPool>
#include <QTimer>

namespace Zalos::Core::Sync {

using namespace Detail;

namespace {

QString typeName(int t) {
    switch (t) {
    case 2: return QStringLiteral("chat.doodle");
    case 3:
    case 4:
    case 31: return QStringLiteral("chat.photo");
    case 6: return QStringLiteral("chat.voice");
    case 10: return QStringLiteral("chat.sticker");
    case 12: return QStringLiteral("chat.recommended");
    case 15: return QStringLiteral("chat.list.action");
    case 18: return QStringLiteral("chat.location.new");
    case 19: return QStringLiteral("chat.video.msg");
    case 22: return QStringLiteral("share.file");
    case 23: return QStringLiteral("chat.gif");
    case 24: return QStringLiteral("chat.webcontent");
    case 25: return QStringLiteral("chat.video.live.msg");
    case 26: return QStringLiteral("group.poll");
    case 33: return QStringLiteral("chat.delete");
    case 36: return QStringLiteral("chat.undo");
    case 53: return QStringLiteral("chat.webcontent.v2");
    case 0:
    case 20:
    default: return QStringLiteral("webchat");
    }
}

bool isSkippedType(int t) {
    static const QList<int> skipped{21, 25, 29, 32, 33, 34, 35, 45, 51, 52};
    return skipped.contains(t);
}

QString str(const std::string& s) {
    return QString::fromStdString(s);
}

bool isPlaceholderCaption(const QString& s) {
    static const QRegularExpression re(QStringLiteral("^\\[[^\\]]{1,24}\\]$"));
    return re.match(s.trimmed()).hasMatch();
}

}

QString MobileHistorySync::phoneLocalId(const QString& cliMsgId, const QString& sender, const QString& thread) {
    return cliMsgId + QLatin1Char('_') + sender + QLatin1Char('_') + thread;
}

bool MobileHistorySync::isPhoneLocalId(const QString& msgId) {
    return msgId.contains(QLatin1Char('_'));
}

QJsonArray MobileHistorySync::toMessages(const BackupConversation& conv, const QHash<QString, QString>& ids,
                                         const QString& myPlainUid, const QString& myNoisedUid, int* skipped,
                                         int startRow, int maxRows, QHash<QString, int>* reasons, bool v2Rows) {
    QJsonArray out;
    int skip = 0;
    auto skipRow = [&skip, reasons](const QString& reason) {
        ++skip;
        if (reasons) (*reasons)[reason] += 1;
    };
    const QString thread = ids.value(conv.plainId);
    const int totalRows = static_cast<int>(conv.rows.size());
    const int begin = qMax(0, startRow);
    const int end = (maxRows < 0) ? totalRows : qMin(totalRows, begin + maxRows);
    if (thread.isEmpty()) {
        if (skipped) *skipped += qMax(0, end - begin);
        if (reasons) (*reasons)[QStringLiteral("no_thread")] += qMax(0, end - begin);
        return out;
    }
    auto noised = [&](const QString& plain) -> QString {
        if (plain.isEmpty()) return {};
        if (plain == myPlainUid) return myNoisedUid;
        return ids.value(plain);
    };

    for (int rowIdx = begin; rowIdx < end; ++rowIdx) {
        const BackupRow& row = conv.rows.at(rowIdx);
        if (isSkippedType(row.msgType)) {
            skipRow(QStringLiteral("type_%1").arg(row.msgType));
            continue;
        }
        const bool mine = row.senderId == QLatin1String("0")
                          || (!myPlainUid.isEmpty() && row.senderId == myPlainUid);
        QString uidFrom;
        QString idTo;
        if (conv.isGroup) {
            if (mine) {
                uidFrom = QStringLiteral("0");
            } else {
                uidFrom = noised(row.senderId);
                if (uidFrom.isEmpty() && !v2Rows) uidFrom = row.senderId;
            }
            idTo = thread;
        } else {
            uidFrom = mine ? QStringLiteral("0") : thread;
            idTo = mine ? thread : myNoisedUid;
        }
        if (uidFrom.isEmpty() || idTo.isEmpty()) {
            skipRow(QStringLiteral("no_sender"));
            continue;
        }

        const Crypto::BinNetMessage& bin = row.parsedBin;
        const QString type = typeName(row.msgType);
        const bool noGlobalId = row.globalMsgId.isEmpty() || row.globalMsgId == "0";
        const bool noCliId = row.cliMsgId.isEmpty() || row.cliMsgId == QLatin1String("0");
        if (v2Rows && noGlobalId && noCliId) {
            skipRow(QStringLiteral("no_global_id"));
            continue;
        }
        const QString rowMsgId = !noGlobalId ? row.globalMsgId
                                 : v2Rows   ? phoneLocalId(row.cliMsgId, uidFrom, thread)
                                            : row.cliMsgId;
        auto jsonObjectOf = [](const QString& raw) {
            const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
            return doc.isObject() ? doc.object() : QJsonObject();
        };
        auto attachParams = [&]() {
            return bin.attachs.empty() ? QJsonObject() : jsonObjectOf(str(bin.attachs.front().params));
        };
        auto pickId = [](const QJsonObject& o, std::initializer_list<const char*> keys) {
            for (const char* key : keys) {
                const QString v = o.value(QLatin1String(key)).toVariant().toString();
                if (!v.isEmpty() && v != QLatin1String("0")) return v;
            }
            return QString();
        };
        if (row.msgType == 36) {
            const QJsonObject src = jsonObjectOf(row.text);
            const QString explicitId = pickId(src, {"globalMsgId", "msgId"});
            const QString targetId = explicitId.isEmpty() ? rowMsgId : explicitId;
            if (targetId.isEmpty()) {
                skipRow(QStringLiteral("undo_unparsed{no_id}"));
                continue;
            }
            out.append(QJsonObject{
                {"msgId", targetId},
                {"cliMsgId", row.cliMsgId},
                {"msgType", QStringLiteral("webchat")},
                {"uidFrom", uidFrom},
                {"idTo", idTo},
                {"ts", QString::number(row.ts)},
                {"content", QString()},
                {"ttl", 0},
            });
            out.append(QJsonObject{
                {"msgId", QStringLiteral("undo:%1").arg(targetId)},
                {"cliMsgId", QString()},
                {"msgType", QStringLiteral("chat.undo")},
                {"uidFrom", uidFrom},
                {"idTo", idTo},
                {"ts", QString::number(row.ts)},
                {"content", QJsonObject{{"globalMsgId", targetId}, {"cliMsgId", row.cliMsgId}, {"deleteMsg", 1}}},
            });
            continue;
        }
        if (row.msgType == 26) {
            QJsonObject poll = jsonObjectOf(row.text);
            if (pickId(poll, {"poll_id", "pollId"}).isEmpty() && pickId(poll.value("params").toObject(), {"pollId", "poll_id"}).isEmpty()) {
                QJsonObject params = attachParams();
                poll = QJsonObject{{"action", bin.attachs.empty() ? QString() : str(bin.attachs.front().action)}, {"params", params}};
                if (pickId(params, {"pollId", "poll_id"}).isEmpty()) {
                    skipRow(QStringLiteral("poll_unparsed"));
                    continue;
                }
            }
            out.append(QJsonObject{
                {"msgId", rowMsgId},
                {"cliMsgId", row.cliMsgId},
                {"msgType", type},
                {"uidFrom", uidFrom},
                {"idTo", idTo},
                {"ts", QString::number(row.ts)},
                {"content", poll},
                {"ttl", row.ttl},
            });
            continue;
        }
        QJsonValue content;
        if (type == QLatin1String("webchat") || bin.attachs.empty()) {
            if ((row.msgType == 3 || row.msgType == 4 || row.msgType == 31) && bin.attachs.empty()
                && isBareMediaUrl(row.text)) {
                const QString url = row.text.trimmed();
                content = QJsonObject{{"title", QString()}, {"href", url}, {"thumb", url}};
            } else {
                const QString text = row.text.isEmpty() ? str(bin.text) : row.text;
                if ((text.isEmpty() && bin.attachs.empty()) || (type != QLatin1String("webchat") && isPlaceholderCaption(text))) {
                    skipRow(QStringLiteral("empty_or_placeholder"));
                    continue;
                }
                content = text;
            }
        } else {
            const auto& a = bin.attachs.front();
            QJsonObject obj{{"title", str(a.title)}, {"href", str(a.href)}, {"thumb", str(a.thumb)},
                            {"description", str(a.description)}, {"action", str(a.action)},
                            {"params", str(a.params)}, {"type", str(a.type)}};
            if (type == QLatin1String("chat.sticker")) {
                obj["id"] = a.id;
                obj["catId"] = a.catId;
            }
            const QStringList urls{str(a.href), str(a.thumb)};
            if (type == QLatin1String("chat.photo") || type == QLatin1String("chat.gif")
                || type == QLatin1String("chat.doodle") || type == QLatin1String("chat.video.msg")) {
                obj["title"] = sanitizeMediaCaption(obj.value("title").toString(), urls);
                obj["description"] = sanitizeMediaCaption(obj.value("description").toString(), urls);
            }
            if (obj.value("title").toString().isEmpty() && !isPlaceholderCaption(row.text)) {
                const QString clean = sanitizeMediaCaption(row.text, urls);
                if (!clean.isEmpty()) obj["title"] = clean;
            }
            content = obj;
        }

        if (rowMsgId.isEmpty()) {
            skipRow(QStringLiteral("no_id"));
            continue;
        }
        QJsonObject msg{
            {"msgId", rowMsgId},
            {"cliMsgId", row.cliMsgId},
            {"msgType", type},
            {"uidFrom", uidFrom},
            {"idTo", idTo},
            {"ts", QString::number(row.ts)},
            {"content", content},
            {"ttl", row.ttl},
        };
        if (bin.quote.globalMsgId > 0 || bin.quote.cliMsgId > 0 || !bin.quote.msg.empty()) {
            const QString owner = bin.quote.ownerId > 0 ? QString::number(bin.quote.ownerId) : QString();
            const QString noisedOwner = noised(owner);
            msg["quote"] = QJsonObject{{"ownerId", noisedOwner.isEmpty() ? owner : noisedOwner},
                                       {"globalMsgId", QString::number(bin.quote.globalMsgId)},
                                       {"cliMsgId", QString::number(bin.quote.cliMsgId)},
                                       {"msg", str(bin.quote.msg)},
                                       {"attach", str(bin.quote.attach)},
                                       {"fromD", str(bin.quote.fromD)},
                                       {"ts", QString::number(bin.quote.ts)}};
        } else if (row.v2Quote.has_value()) {
            const auto& vq = *row.v2Quote;
            if (vq.globalMsgId > 0 || vq.cliMsgId > 0 || !vq.msg.isEmpty()) {
                const QString noisedOwner = noised(vq.ownerId);
                msg["quote"] = QJsonObject{{"ownerId", noisedOwner.isEmpty() && !v2Rows ? vq.ownerId : noisedOwner},
                                           {"globalMsgId", QString::number(vq.globalMsgId)},
                                           {"cliMsgId", QString::number(vq.cliMsgId)},
                                           {"msg", vq.msg},
                                           {"attach", vq.attach},
                                           {"fromD", vq.fromD},
                                           {"ts", QString::number(vq.ts)}};
            }
        }
        if (!bin.mentions.empty()) {
            QJsonArray mentionsArr;
            for (const auto& m : bin.mentions) {
                QString mUid;
                if (m.uid < 0) {
                    mUid = QStringLiteral("-1");
                } else if (m.uid > 0) {
                    const QString plain = QString::number(m.uid);
                    mUid = noised(plain);
                    if (mUid.isEmpty()) mUid = plain;
                }
                if (mUid.isEmpty()) continue;
                mentionsArr.append(QJsonObject{{"uid", mUid}, {"pos", m.pos}, {"len", m.len}, {"type", m.type}});
            }
            if (!mentionsArr.isEmpty()) msg["mentions"] = mentionsArr;
        } else if (!row.v2Mentions.isEmpty()) {
            QJsonArray mentionsArr;
            for (const auto& m : row.v2Mentions) {
                QString mUid = m.uid;
                if (mUid != QLatin1String("-1") && !mUid.isEmpty()) {
                    const QString resolved = noised(mUid);
                    if (!resolved.isEmpty() || v2Rows) mUid = resolved;
                }
                if (mUid.isEmpty()) continue;
                mentionsArr.append(QJsonObject{{"uid", mUid}, {"pos", m.pos}, {"len", m.len}, {"type", m.type}});
            }
            if (!mentionsArr.isEmpty()) msg["mentions"] = mentionsArr;
        }
        out.append(msg);
    }
    if (skipped) *skipped += skip;
    return out;
}

void MobileHistorySync::startBackupImport() {
    m_importIndex = 0;
    m_importRowOffset = 0;
    m_importedRowsOfConv = 0;
    m_currentConvImported = false;
    m_importedMessages = 0;
    m_importedConversations = 0;
    m_importedConvKeys.clear();
    m_importV2Rows = false;
    m_rowsPerTick = 50;
    m_importTicks = 0;
    m_importConvertMs = m_importSaveMs = 0;
    m_skipped = 0;
    m_skipReasons.clear();
    m_storeInserted = m_storeUpdated = m_storeDeduped = m_storeFailed = 0;
    m_ingestReasons.clear();
    importNextChunk();
}

void MobileHistorySync::importNextChunk() {
    if (m_importIndex >= m_conversations.size()) {
        m_conversations.clear();
        if (m_v2Active && m_v2Importing) {
            if (m_v2Stream) {
                readNextV2Chunk();
                return;
            }
            m_v2Importing = false;
            pumpV2();
            return;
        }
        finishImport();
        return;
    }
    const BackupConversation& conv = m_conversations.at(m_importIndex);
    if (conv.rows.isEmpty() && !conv.sourceFile.isEmpty()) readNextPage();
    else importRows();
}

void MobileHistorySync::readNextPage() {
    const quint64 gen = m_generation;
    const QString path = m_conversations.at(m_importIndex).sourceFile;
    auto page = std::make_shared<QVector<BackupRow>>();
    auto reader = m_reader;
    QPointer<MobileHistorySync> self(this);
    QThreadPool::globalInstance()->start([self, gen, path, page, reader]() mutable {
        if (!reader) reader = std::make_shared<PhoneBackup::Reader>(path);
        *page = reader->next(kBackupPageRows);
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, gen, page, reader = std::move(reader)]() mutable {
            if (!self || gen != self->m_generation) return;
            BackupConversation& conv = self->m_conversations[self->m_importIndex];
            conv.rows = std::move(*page);
            if (conv.rows.isEmpty()) {
                self->m_reader.reset();
                conv.sourceFile.clear();
            } else {
                self->m_reader = std::move(reader);
            }
            self->importRows();
        }, Qt::QueuedConnection);
    });
}

void MobileHistorySync::finishImport() {
    const QString stopNote = std::exchange(m_v2StopNote, QString());
    cleanup();
    QString status = L("Đã chuyển %1 tin nhắn của %2 hội thoại từ điện thoại.",
                       "Transferred %1 messages from %2 conversations.")
                         .arg(m_importedMessages).arg(m_importedConversations);
    if (!stopNote.isEmpty()) status += QLatin1Char(' ') + stopNote;
    if (m_metaSet) {
        m_metaSet(kMetaPhoneSynced, QStringLiteral("1"));
        m_metaSet(kMetaIncrementalFailed, QString());
    }
    m_v2Incremental = false;
    if (m_skipped > 0) status += L(" Bỏ qua %1 tin không hiển thị được.", " Skipped %1 messages that can't be shown.").arg(m_skipped);
    QStringList reasons;
    for (auto it = m_skipReasons.constBegin(); it != m_skipReasons.constEnd(); ++it) {
        reasons << QStringLiteral("%1=%2").arg(it.key()).arg(it.value());
    }
    std::sort(reasons.begin(), reasons.end());
    log(QStringLiteral("import done: transferred=%1 conversations=%2 skipped=%3 reasons=[%4]")
            .arg(m_importedMessages).arg(m_importedConversations).arg(m_skipped).arg(reasons.join(QStringLiteral(", "))));
    log(QStringLiteral("import time: ticks=%1 convert_ms=%2 save_ms=%3")
            .arg(m_importTicks).arg(m_importConvertMs).arg(m_importSaveMs));
    log(QStringLiteral("store: inserted=%1 updated=%2 deduped=%3 failed=%4")
            .arg(m_storeInserted).arg(m_storeUpdated).arg(m_storeDeduped).arg(m_storeFailed));
    QStringList ingest;
    for (auto it = m_ingestReasons.constBegin(); it != m_ingestReasons.constEnd(); ++it) {
        ingest << QStringLiteral("%1=%2").arg(it.key()).arg(it.value());
    }
    std::sort(ingest.begin(), ingest.end());
    log(QStringLiteral("ingest drops: [%1]").arg(ingest.join(QStringLiteral(", "))));
    setState(Done, status, 100);
}

void MobileHistorySync::importRows() {
    const int rowsThisTick = m_rowsPerTick;
    QElapsedTimer tick;
    tick.start();
    BackupConversation& conv = m_conversations[m_importIndex];
    const int totalRows = static_cast<int>(conv.rows.size());
    const QJsonArray messages = toMessages(conv, m_ids, m_myPlainUid, m_myNoisedUid, &m_skipped,
                                           m_importRowOffset, rowsThisTick, &m_skipReasons, m_importV2Rows);
    const qint64 convertMs = tick.elapsed();
    if (!messages.isEmpty()) {
        emit messagesImported(messages, conv.isGroup);
        m_importedMessages += messages.size();
        if (!m_currentConvImported) {
            const QString key = (conv.isGroup ? QStringLiteral("g") : QStringLiteral("u")) + conv.plainId;
            if (!m_importedConvKeys.contains(key)) {
                m_importedConvKeys.insert(key);
                m_importedConversations++;
            }
            m_currentConvImported = true;
        }
    }
    const qint64 tickMs = tick.elapsed();
    m_importConvertMs += convertMs;
    m_importSaveMs += tickMs - convertMs;
    ++m_importTicks;
    m_rowsPerTick = nextRowsPerTick(rowsThisTick, tickMs);
    m_importRowOffset = qMin(totalRows, m_importRowOffset + rowsThisTick);
    const double convFrac = conv.rowCount > 0 ? qMin(1.0, double(m_importedRowsOfConv + m_importRowOffset) / conv.rowCount)
                            : totalRows > 0   ? double(m_importRowOffset) / double(totalRows)
                                              : 1.0;
    const int displayConv = m_v2Stream ? m_v2ChunkFirstPartition + m_importIndex + 1
                                       : qMin<int>(m_importIndex + 1, m_conversations.size());
    const int displayTotal = m_v2Stream ? m_v2BatchPartitions : int(m_conversations.size());
    if (m_importRowOffset >= totalRows) {
        conv.rows.clear();
        conv.rows.squeeze();
        m_importRowOffset = 0;
        if (conv.sourceFile.isEmpty()) {
            m_importIndex++;
            m_importedRowsOfConv = 0;
            m_currentConvImported = false;
        } else {
            m_importedRowsOfConv += totalRows;
        }
    }
    const double doneRatio = (double(m_importIndex) + (m_importRowOffset > 0 || m_importedRowsOfConv > 0 ? convFrac : 0.0))
                             / double(qMax(1, int(m_conversations.size())));
    const int progress = m_v2Active ? m_lastProgress : 70 + int(29.0 * doneRatio);
    setState(Importing, L("Đang nhập tin nhắn (%1/%2 hội thoại)...", "Importing messages (%1/%2 conversations)...")
                            .arg(displayConv).arg(displayTotal), progress);
    const quint64 gen = m_generation;
    QTimer::singleShot(10, this, [this, gen]() {
        if (gen == m_generation) importNextChunk();
    });
}

int MobileHistorySync::nextRowsPerTick(int current, qint64 elapsedMs) {
    constexpr int kMinRows = 10;
    constexpr int kMaxRows = 300;
    if (elapsedMs > 60) return qMax(kMinRows, current / 2);
    if (elapsedMs < 20) return qMin(kMaxRows, current * 2);
    return current;
}

QStringList MobileHistorySync::messageIdsOf(const QJsonArray& messages) {
    QStringList ids;
    ids.reserve(messages.size());
    for (const QJsonValue& v : messages) ids << v.toObject().value("msgId").toVariant().toString();
    return ids;
}

QJsonArray MobileHistorySync::withoutSavedMessages(const QJsonArray& messages,
                                                   const QHash<QString, QString>& savedSenders, bool sendersTrusted,
                                                   int* dropped, QHash<QString, QString>* senderFixes) {
    if (savedSenders.isEmpty()) return messages;
    QJsonArray out;
    for (const QJsonValue& v : messages) {
        const QJsonObject msg = v.toObject();
        const QString id = msg.value("msgId").toVariant().toString();
        const auto saved = savedSenders.constFind(id);
        if (saved == savedSenders.cend()) {
            out.append(v);
            continue;
        }
        if (dropped) ++*dropped;
        const QString sender = msg.value("uidFrom").toVariant().toString();
        if (sendersTrusted && senderFixes && !isPhoneLocalId(id) && !sender.isEmpty() && sender != QLatin1String("0") && sender != saved.value()) {
            senderFixes->insert(id, sender);
        }
    }
    return out;
}

}
