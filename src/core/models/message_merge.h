#pragma once

#include "models/message_model.h"

namespace Zalos::Core::Models {

class MergeRows {
public:
    MergeRows(const QVector<MessageItem>& stored, const QVector<MessageItem>& added) : m_stored(stored), m_added(added) {}

    int storedCount() const { return int(m_stored.size()); }
    int count() const { return int(m_stored.size() + m_added.size()); }
    const MessageItem& at(int row) const { return row < m_stored.size() ? m_stored.at(row) : m_added.at(row - m_stored.size()); }

private:
    const QVector<MessageItem>& m_stored;
    const QVector<MessageItem>& m_added;
};

bool hasClientId(const MessageItem& item);
bool isLocalEcho(const QString& msgId);
int localEchoRow(const MergeRows& rows, const MessageItem& incoming);
MessageItem mergedMessage(const MessageItem& existing, const MessageItem& incoming);
bool sameRichInput(const MessageItem& a, const MessageItem& b);
bool sameIdsFrom(const QVector<MessageItem>& rows, const QVector<MessageItem>& all, qsizetype offset);
bool continuesInOrder(const QVector<MessageItem>& rows, const QVector<MessageItem>& added);

}
