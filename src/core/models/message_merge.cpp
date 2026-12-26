#include "models/message_merge.h"

#include <algorithm>

namespace Zalos::Core::Models {

namespace {

constexpr qint64 kCallEchoMs = 120000;
constexpr qint64 kBankCardEchoMs = 300000;

QString extraText(const MessageItem& item, const QString& key) {
    return item.extra.value(key).toString();
}

bool isBankCard(const MessageItem& item) {
    return item.messageType == QLatin1String("bankcard");
}

int callEchoRow(const MergeRows& rows, const MessageItem& incoming) {
    for (int i = rows.count() - 1; i >= 0; --i) {
        const MessageItem& cand = rows.at(i);
        if (i < rows.storedCount() && cand.ts < incoming.ts - kCallEchoMs) break;
        if (cand.messageType == QLatin1String("call")
            && (cand.id.startsWith(QLatin1String("local-call-")) || cand.id.startsWith(QLatin1String("gcall-start-")))
            && qAbs(cand.ts - incoming.ts) <= kCallEchoMs) return i;
    }
    return -1;
}

int sameAccountRow(const MergeRows& rows, const MessageItem& incoming) {
    for (int i = rows.count() - 1; i >= 0; --i) {
        const MessageItem& cand = rows.at(i);
        if (i < rows.storedCount() && cand.ts < incoming.ts - kBankCardEchoMs) break;
        if (!isBankCard(cand) || !isLocalEcho(cand.id) || qAbs(cand.ts - incoming.ts) > kBankCardEchoMs) continue;
        const QString account = extraText(cand, QStringLiteral("accountNumber"));
        if (account.isEmpty()) continue;
        if (extraText(incoming, QStringLiteral("accountNumber")) == account || incoming.text.contains(account)) return i;
    }
    return -1;
}

int nearestBankCardRow(const MergeRows& rows, const MessageItem& incoming) {
    int found = -1;
    qint64 bestDelta = kBankCardEchoMs + 1;
    for (int i = rows.count() - 1; i >= 0; --i) {
        const MessageItem& cand = rows.at(i);
        if (i < rows.storedCount() && cand.ts < incoming.ts - kBankCardEchoMs) break;
        if (!isBankCard(cand) || !isLocalEcho(cand.id)) continue;
        const qint64 delta = qAbs(cand.ts - incoming.ts);
        if (delta < bestDelta) {
            bestDelta = delta;
            found = i;
        }
    }
    return found;
}

QString mergedStatus(const MessageItem& existing, const QString& incoming) {
    if (incoming.isEmpty()) {
        return isLocalEcho(existing.id) || existing.status.isEmpty() ? QStringLiteral("sent") : existing.status;
    }
    const bool further = existing.status == QLatin1String("seen") || existing.status == QLatin1String("delivered");
    return further && incoming == QLatin1String("sent") ? existing.status : incoming;
}

void addSeenUids(QStringList* into, const QStringList& from) {
    StringSet have;
    have.reserve(into->size());
    for (const QString& uid : std::as_const(*into)) have.insert(uid);
    for (const QString& uid : from) {
        if (have.contains(uid)) continue;
        have.insert(uid);
        into->append(uid);
    }
}

void keepBankDetails(MessageItem* merged, const MessageItem& existing) {
    const QString bin = QStringLiteral("binBank");
    const QString account = QStringLiteral("accountNumber");
    const QString holder = QStringLiteral("accountHolder");
    const QString desc = QStringLiteral("desc");
    if (merged->extra.value(bin).toInt() <= 0 && existing.extra.value(bin).toInt() > 0) merged->extra.insert(bin, existing.extra.value(bin));
    for (const QString& key : {account, holder, QStringLiteral("bankName")}) {
        if (extraText(*merged, key).isEmpty() && !extraText(existing, key).isEmpty()) merged->extra.insert(key, existing.extra.value(key));
    }
    const QString holderName = extraText(*merged, holder);
    if (!holderName.isEmpty()) {
        merged->extra.insert(desc, holderName);
    } else if (extraText(*merged, desc).isEmpty() && !extraText(existing, desc).isEmpty()) {
        merged->extra.insert(desc, existing.extra.value(desc));
    }
    const bool genericText = merged->text.isEmpty() || merged->text == QLatin1String("Thông tin chuyển khoản")
                             || merged->text == QLatin1String("Bank transfer details");
    if (genericText && !existing.text.isEmpty() && !extraText(*merged, account).isEmpty()) merged->text = existing.text;
}

}

bool hasClientId(const MessageItem& item) {
    return !item.cliMsgId.isEmpty() && item.cliMsgId != QLatin1String("0");
}

bool isLocalEcho(const QString& msgId) {
    return msgId.startsWith(QLatin1String("local-"));
}

int localEchoRow(const MergeRows& rows, const MessageItem& incoming) {
    if (isLocalEcho(incoming.id)) return -1;
    int row = -1;
    if (incoming.messageType == QLatin1String("call") && !incoming.id.startsWith(QLatin1String("gcall-"))) row = callEchoRow(rows, incoming);
    if (row < 0 && incoming.isMine) row = sameAccountRow(rows, incoming);
    if (row < 0 && incoming.isMine && isBankCard(incoming)) row = nearestBankCardRow(rows, incoming);
    return row;
}

MessageItem mergedMessage(const MessageItem& existing, const MessageItem& incoming) {
    const QString animatedUrl = QStringLiteral("animatedUrl");
    const QString styles = QStringLiteral("styles");
    MessageItem merged = incoming;
    if (merged.tsOrigin < existing.tsOrigin) {
        merged.adoptTime(existing.ts, existing.timeStr);
        merged.tsOrigin = existing.tsOrigin;
    }
    merged.status = mergedStatus(existing, incoming.status);
    if (merged.reaction.isEmpty()) merged.reaction = existing.reaction;
    addSeenUids(&merged.seenUids, existing.seenUids);
    if (existing.isRecalled) {
        merged.isRecalled = true;
        merged.text = existing.text;
    }
    if (merged.mentions.isEmpty() && merged.text == existing.text) merged.mentions = existing.mentions;
    if (extraText(merged, animatedUrl).isEmpty()) {
        const QString known = extraText(existing, animatedUrl);
        if (!known.isEmpty()) merged.extra.insert(animatedUrl, known);
    }
    if (merged.extra.value(styles).toList().isEmpty()) {
        const QVariantList known = existing.extra.value(styles).toList();
        if (!known.isEmpty()) merged.extra.insert(styles, known);
    }
    if (isBankCard(merged) && isBankCard(existing)) keepBankDetails(&merged, existing);
    return merged;
}

bool sameRichInput(const MessageItem& a, const MessageItem& b) {
    return a.text == b.text && a.messageType == b.messageType && a.mediaUrl == b.mediaUrl && a.href == b.href
           && a.isRecalled == b.isRecalled && a.mentions == b.mentions
           && a.extra.value(QStringLiteral("styles")) == b.extra.value(QStringLiteral("styles"));
}

bool sameIdsFrom(const QVector<MessageItem>& rows, const QVector<MessageItem>& all, qsizetype offset) {
    return std::equal(rows.cbegin(), rows.cend(), all.cbegin() + offset,
                      [](const MessageItem& a, const MessageItem& b) { return a.id == b.id; });
}

bool continuesInOrder(const QVector<MessageItem>& rows, const QVector<MessageItem>& added) {
    const MessageItem* prev = rows.isEmpty() ? nullptr : &rows.last();
    for (const MessageItem& item : added) {
        if (prev && item.ts < prev->ts) return false;
        prev = &item;
    }
    return true;
}

}
