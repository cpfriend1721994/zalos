#pragma once

#include <QtQml/qqmlregistration.h>

#include "base/message_row_data.h"
#include "base/dense_hash.h"
#include <QAbstractListModel>
#include <QCache>
#include <QPair>
#include <QSharedData>
#include <QSharedDataPointer>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <QVariantMap>
#include <QVector>
#include <QHash>
#include <atomic>
#include <functional>

namespace Zalos::Core::Models {

struct MessageMention {
    QString uid;
    int pos{0};
    int len{0};
    bool operator==(const MessageMention&) const = default;
};

enum class TsOrigin : quint8 { Provisional, Stored, Server };

enum class MessageType : quint8 {
    Text = 0,
    Image,
    File,
    Sticker,
    Voice,
    Video,
    Location,
    Ecard,
    System,
    Link,
    Bankcard,
    Call,
    Card,
    Poll,
    Custom
};

enum class MessageStatus : quint8 {
    None = 0,
    Sending,
    Sent,
    Delivered,
    Seen,
    Failed,
    Custom
};

struct MessageExtras : public QSharedData {
    QString mediaUrl;
    QString href;
    QString quoteMsgId;
    QString quoteSenderId;
    QString quoteSender;
    QString quoteText;
    QString customMessageType;
    QString customStatus;
    QVariantMap pollData;
    QVariantMap extra;
    QVector<MessageMention> mentions;
    QStringList seenUids;
    qint64 fileSize{0};
    qint64 expireOn{0};
};

struct MessageItem {
    QString id;
    QString senderName;
    QString text;
    QString timeStr;
    QString reaction;
    QString senderId;
    QString senderAvatar;
    QString cliMsgId;
    mutable QString layoutIdCache;
    qint64 ts{0};
    mutable quint64 derivedRevision{nextDerivedRevision()};
    QSharedDataPointer<MessageExtras> m_extras;
    mutable qint32 dayCache{-1};
    mutable qint16 jumboCache{-1};
    mutable qint8 captionCache{-1};
    TsOrigin tsOrigin{TsOrigin::Stored};
    bool isMine{false};
    bool isE2EE{false};
    bool isForwarded{false};
    bool isRecalled{false};
    bool pollCard{true};
    mutable bool layoutIdCached{false};
    MessageType m_type{MessageType::Text};
    MessageStatus m_status{MessageStatus::None};

    static quint64 nextDerivedRevision() {
        static std::atomic<quint64> seq{0};
        return seq.fetch_add(1, std::memory_order_relaxed) + 1;
    }
    void adoptTime(qint64 newTs, const QString& newTimeStr) {
        ts = newTs;
        timeStr = newTimeStr;
        dayCache = -1;
    }
    void invalidateDerived() const {
        jumboCache = -1;
        captionCache = -1;
        layoutIdCached = false;
        layoutIdCache.clear();
        derivedRevision = nextDerivedRevision();
    }

    static MessageType parseMessageType(QStringView type);
    static QString messageTypeName(MessageType type);
    static MessageStatus parseStatus(QStringView status);
    static QString statusName(MessageStatus status);

    bool hasExtras() const { return m_extras.constData() != nullptr; }
    MessageExtras* ensureExtras() {
        if (!m_extras) m_extras = new MessageExtras;
        return m_extras.data();
    }
    void clearExtras() {
        m_extras.reset();
        if (m_type == MessageType::Custom) m_type = MessageType::Text;
        if (m_status == MessageStatus::Custom) m_status = MessageStatus::None;
    }

    MessageType type() const { return m_type; }
    MessageStatus statusKind() const { return m_status; }

    QString messageType() const {
        if (m_type == MessageType::Custom) {
            const MessageExtras* ex = m_extras.constData();
            return ex ? ex->customMessageType : QString();
        }
        return messageTypeName(m_type);
    }
    void setMessageType(MessageType type) {
        m_type = type;
        const MessageExtras* ex = m_extras.constData();
        if (type != MessageType::Custom && ex && !ex->customMessageType.isEmpty()) {
            ensureExtras()->customMessageType.clear();
        }
    }
    void setMessageType(QStringView type) {
        const MessageType parsed = parseMessageType(type);
        m_type = parsed;
        const MessageExtras* ex = m_extras.constData();
        if (parsed == MessageType::Custom) {
            const QString custom = type.toString();
            if (!ex || ex->customMessageType != custom) ensureExtras()->customMessageType = custom;
        } else if (ex && !ex->customMessageType.isEmpty()) {
            ensureExtras()->customMessageType.clear();
        }
    }

    QString status() const {
        if (m_status == MessageStatus::Custom) {
            const MessageExtras* ex = m_extras.constData();
            return ex ? ex->customStatus : QString();
        }
        return statusName(m_status);
    }
    void setStatus(MessageStatus status) {
        m_status = status;
        const MessageExtras* ex = m_extras.constData();
        if (status != MessageStatus::Custom && ex && !ex->customStatus.isEmpty()) {
            ensureExtras()->customStatus.clear();
        }
    }
    void setStatus(QStringView status) {
        const MessageStatus parsed = parseStatus(status);
        m_status = parsed;
        const MessageExtras* ex = m_extras.constData();
        if (parsed == MessageStatus::Custom) {
            const QString custom = status.toString();
            if (!ex || ex->customStatus != custom) ensureExtras()->customStatus = custom;
        } else if (ex && !ex->customStatus.isEmpty()) {
            ensureExtras()->customStatus.clear();
        }
    }

    const QString& mediaUrl() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->mediaUrl : emptyString();
    }
    void setMediaUrl(const QString& value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value.isEmpty()) return;
        if (ex && ex->mediaUrl == value) return;
        ensureExtras()->mediaUrl = value;
    }

    const QString& href() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->href : emptyString();
    }
    void setHref(const QString& value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value.isEmpty()) return;
        if (ex && ex->href == value) return;
        ensureExtras()->href = value;
    }

    const QString& quoteMsgId() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->quoteMsgId : emptyString();
    }
    void setQuoteMsgId(const QString& value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value.isEmpty()) return;
        if (ex && ex->quoteMsgId == value) return;
        ensureExtras()->quoteMsgId = value;
    }

    const QString& quoteSenderId() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->quoteSenderId : emptyString();
    }
    void setQuoteSenderId(const QString& value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value.isEmpty()) return;
        if (ex && ex->quoteSenderId == value) return;
        ensureExtras()->quoteSenderId = value;
    }

    const QString& quoteSender() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->quoteSender : emptyString();
    }
    void setQuoteSender(const QString& value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value.isEmpty()) return;
        if (ex && ex->quoteSender == value) return;
        ensureExtras()->quoteSender = value;
    }

    const QString& quoteText() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->quoteText : emptyString();
    }
    void setQuoteText(const QString& value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value.isEmpty()) return;
        if (ex && ex->quoteText == value) return;
        ensureExtras()->quoteText = value;
    }

    const QVariantMap& pollData() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->pollData : emptyMap();
    }
    void setPollData(const QVariantMap& value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value.isEmpty()) return;
        if (ex && ex->pollData == value) return;
        ensureExtras()->pollData = value;
    }

    const QVariantMap& extra() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->extra : emptyMap();
    }
    void setExtra(const QVariantMap& value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value.isEmpty()) return;
        if (ex && ex->extra == value) return;
        ensureExtras()->extra = value;
    }
    void insertExtra(const QString& key, const QVariant& value) {
        const MessageExtras* ex = m_extras.constData();
        if (ex && ex->extra.contains(key) && ex->extra.value(key) == value) return;
        ensureExtras()->extra.insert(key, value);
    }
    void removeExtra(const QString& key) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex || !ex->extra.contains(key)) return;
        ensureExtras()->extra.remove(key);
    }

    const QVector<MessageMention>& mentions() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->mentions : emptyMentions();
    }
    void setMentions(const QVector<MessageMention>& value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value.isEmpty()) return;
        if (ex && ex->mentions == value) return;
        ensureExtras()->mentions = value;
    }
    QVector<MessageMention>& mutableMentions() { return ensureExtras()->mentions; }

    const QStringList& seenUids() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->seenUids : emptyStringList();
    }
    void setSeenUids(const QStringList& value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value.isEmpty()) return;
        if (ex && ex->seenUids == value) return;
        ensureExtras()->seenUids = value;
    }
    QStringList& mutableSeenUids() { return ensureExtras()->seenUids; }

    qint64 fileSize() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->fileSize : 0;
    }
    void setFileSize(qint64 value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value == 0) return;
        if (ex && ex->fileSize == value) return;
        ensureExtras()->fileSize = value;
    }

    qint64 expireOn() const {
        const MessageExtras* ex = m_extras.constData();
        return ex ? ex->expireOn : 0;
    }
    void setExpireOn(qint64 value) {
        const MessageExtras* ex = m_extras.constData();
        if (!ex && value == 0) return;
        if (ex && ex->expireOn == value) return;
        ensureExtras()->expireOn = value;
    }

    void sanitizeRemoteReferences();

private:
    static const QString& emptyString();
    static const QVariantMap& emptyMap();
    static const QVector<MessageMention>& emptyMentions();
    static const QStringList& emptyStringList();
};

class MessageModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS

public:

    enum Roles {
        IdRole = Qt::UserRole + 1,
        SenderNameRole,
        TextRole,
        TimeRole,
        IsMineRole,
        ReactionRole,
        MessageTypeRole,
        MediaUrlRole,
        TimestampRole,
        SenderIdRole,
        SenderAvatarRole,
        StatusRole,
        IsRecalledRole,
        PollDataRole,
        PollCardRole,
        QuoteMsgIdRole,
        QuoteSenderRole,
        QuoteTextRole,
        HrefRole,
        FileSizeRole,
        FirstInGroupRole,
        LastInGroupRole,
        DateSeparatorRole,
        ShowStatusRole,
        RichTextRole,
        HasRichMarkupRole,
        ExtraRole,
        UnreadMarkerRole,
        MediaRunRole,
        InMediaRunRole,
        SeenUidsRole,
        JumboEmojiSizeRole,
        CanReactRole,
        CanReplyRole,
        CanForwardRole,
        HasMenuRole,
        IsLocalRole,
        DisplayTextRole,
        QuoteDisplayTextRole,
        MediaTooLargeRole,
        SeenAvatarsRole,
        RowKindRole,
        CardKindRole,
        LayoutFlagsRole,
        LinkifiedTextRole,
        LinkifiedDescRole,
        HasUnreadReactionRole,
        RunHeadRole,
        RowDataRole
    };
    enum Action {
        ActionReact = 0x1,
        ActionReply = 0x2,
        ActionForward = 0x4,
        ActionCopy = 0x8,
        ActionMenu = 0x10
    };
    static int actionsFor(const MessageItem& item);
    const MessageItem* heldMessage(const QString& msgId) const;
    QVariantMap displayExtra(const MessageItem& item) const;
    static bool isServerId(const QString& msgId);
    static constexpr qint64 kMediaRunGapMs = 5 * 60 * 1000;

    explicit MessageModel(QObject* parent = nullptr);
    using SenderResolver = std::function<QPair<QString, QString>(const QString& uid)>;
    void setSenderResolver(SenderResolver resolver) { m_senderResolver = std::move(resolver); }
    using AvatarResolver = std::function<QString(const QString& uid)>;
    void setAvatarResolver(AvatarResolver resolver) { m_avatarResolver = std::move(resolver); }
    using BankTextTest = std::function<bool(const QString& text)>;
    void setBankTextTest(BankTextTest test) { m_bankTextTest = std::move(test); }
    using UnreadReactionResolver = std::function<bool(const QString& msgId)>;
    void setUnreadReactionResolver(UnreadReactionResolver resolver) { m_unreadReactionResolver = std::move(resolver); }
    void refreshUnreadReactions();
    void setEnglish(bool english);
    void refreshMediaTooLarge(const QString& url);
    void refreshSenders();
    void refreshRunsAround(int row);
    void resetRunStarts(int fromRow);
    void refreshTimeAround(int row);
    void clearRichTextCache();
    static constexpr int kMaxRowMoves = 32;
    static constexpr int kMaxInsertRuns = 32;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    MessageRowData rowData(int row) const;
    void emitRows(const QModelIndex& from, const QModelIndex& to, QList<int> roles = {});
    QHash<int, QByteArray> roleNames() const override;

    void mergeMessages(const QString& convId, const QVector<MessageItem>& items);
    void confirmMessage(const QString& convId, const QString& localId, const QString& serverId);
    void removeMessage(const QString& convId, const QString& msgId);
    void setReaction(const QString& convId, const QString& msgId, const QString& summary);
    void markRecalled(const QString& convId, const QString& msgId, const QString& placeholder,
                      const QString& kind = QStringLiteral("undo"));
    void setMedia(const QString& convId, const QString& msgId, const QString& mediaUrl);
    void setAttachment(const QString& convId, const QString& msgId, const QString& mediaUrl, const QString& href,
                       qint64 fileSize);
    void setSticker(const QString& convId, const QString& msgId, const QVariantMap& info);
    void setMessageExtra(const QString& convId, const QString& msgId, const QString& text, const QVariantMap& extra);
    void setStatus(const QString& convId, const QString& msgId, const QString& status);
    void setSender(const QString& convId, const QString& msgId, const QString& senderId);
    void markSeenUpTo(const QString& convId, const QString& msgId);
    void recordGroupSeen(const QString& convId, const QString& msgId, const QString& userId);
    void markDeliveredUpTo(const QString& convId, const QString& msgId);
    bool contains(const QString& convId, const QString& msgId) const;
    int threadSize(const QString& convId) const { return int(threadOf(convId).size()); }
    int residentThreadCount() const { return int(m_store.size()) + (m_currentConvId.isEmpty() ? 0 : 1); }
    qsizetype residentMessageCount() const;
    qsizetype textCacheBytes() const { return m_richTextLru.totalCost() + m_derivedLru.totalCost(); }
    bool hasAnyMessages() const {
        if (!m_items.isEmpty()) return true;
        for (const auto& list : m_store) {
            if (!list.isEmpty()) return true;
        }
        return false;
    }
    bool isActiveThreadDuplicatedForTesting() const { return !m_currentConvId.isEmpty() && m_store.contains(m_currentConvId); }
    qsizetype richTextCacheCostForTesting() const { return m_richTextLru.totalCost(); }
    qsizetype richTextCacheCountForTesting() const { return m_richTextLru.count(); }
    bool richTextCachedForTesting(const QString& msgId) const { return m_richTextLru.contains(msgId); }
    qsizetype derivedCacheCountForTesting() const { return m_derivedLru.count(); }
    qsizetype sharedOriginCountForTesting() const { return m_sharedOrigins.size(); }
    static constexpr qsizetype kRichTextCacheBytes = 4 * 1024 * 1024;
    static qsizetype richTextEntryCost(const QString& msgId, const QString& html) {
        return (msgId.size() + html.size()) * qsizetype(sizeof(QChar)) + 96;
    }
    QString oldestMessageId(const QString& convId) const;
    qint64 oldestTimestamp(const QString& convId) const;
    qint64 latestTimestamp(const QString& convId) const;
    qint64 provisionalTsOf(const QString& convId, const QString& msgId, const QString& cliMsgId) const;
    QString latestMessageId(const QString& convId) const;
    QString latestOwnMessageIdAtOrBefore(const QString& convId, qint64 ts) const;
    MessageItem message(const QString& convId, const QString& msgId) const;
    QVector<MessageItem> bankCardMessages(const QString& convId) const;
    const QVector<MessageItem>& threadOf(const QString& convId) const;
    int countIncomingAfter(const QString& convId, const QString& readPoint) const;
    void clearThread(const QString& convId);
    void trimThreadWindow(const QString& convId, int maxItems);
    void removeMessagesUpTo(const QString& convId, const QString& lastMsgId);
    bool hasLocalEcho(const QString& convId) const;
    bool hasLocalEchoMediaUrl(const QString& mediaUrl) const;
    void loadConversation(const QString& conversationId);
    void setUnreadMarker(const QString& convId, int unreadCount);
    void clearUnreadMarker();
    int unreadMarkerRow() const;
    QString messageIdAt(int row) const;
    void setSharedOrigin(const QString& msgId, const QVariantMap& origin);
    void clearAll();
    QString currentConversationId() const { return m_currentConvId; }

    QVariantMap getMessageById(const QString& msgId) const;
    int actionsOf(const QString& msgId) const;
    Q_INVOKABLE int rowOfMessage(const QString& msgId) const;
    QString replyStep(const QString& fromId, int direction) const;
    Q_INVOKABLE QVariantList mediaItems() const;
    Q_INVOKABLE int mediaIndexOf(const QString& msgId) const;
    QStringList albumIds(const QString& msgId) const;
    static bool isPickable(const MessageItem& item);
    QStringList pickIds(const QString& msgId) const;
    QStringList pickRange(const QString& fromId, const QString& toId) const;
    QStringList albumUrls(const QString& msgId) const;
    QVariantList saveItems(const QStringList& msgIds) const;
    struct LinkSpan {
        int start = 0;
        int length = 0;
        QString href;
    };
    static QVector<LinkSpan> findLinks(const QString& text);
    static QString linkifyPlain(const QString& text);
    static QString linkify(const QString& text, qreal uiScale = 1.0);
    static QString linkify(const QString& text, const QVector<MessageMention>& mentions, qreal uiScale = 1.0);
    static QString styledHtml(const QString& text, const QVector<MessageMention>& mentions, const QVariantList& styles,
                              qreal uiScale = 1.0);
    static int jumboEmojiSizeFor(const QString& text, qreal uiScale = 1.0);
    qreal uiScale() const { return m_uiScale; }
    void setUiScale(qreal scale);
    void setPollData(qint64 pollId, const QVariantMap& data, const QString& convId = QString());
    void refreshPollCards(const QString& convId);


signals:
    void incomingAppended(int count);
    void outgoingAppended();
    void unreadMarkerChanged(int row);
    void olderPrepended(int count);

private:
    struct MergeBatch;
    void noteTimeChange(MergeBatch& batch, int row);
    void settleTime(MergeBatch& batch, int row, qint64 oldTs, bool wasProvisional);
    void enrichKnownRow(MergeBatch& batch, int row, const MessageItem& incoming);
    void replaceRow(MergeBatch& batch, int row, const MessageItem& incoming);
    static void addRow(MergeBatch& batch, const MessageItem& incoming);
    void showMerged(MergeBatch& batch);
    void prependRows(QVector<MessageItem> sorted, int count);
    void insertRowsAt(int at, QVector<MessageItem> added);
    bool insertRuns(const QVector<MessageItem>& added);
    void appendRows(QVector<MessageItem> added);
    void resetRows(QVector<MessageItem> sorted);
    QVector<MessageItem>& threadFor(const QString& convId);
    void recomputeLastMineRow();
    void rebuildActiveIndex();
    void reindexActiveRows(int from, int to);
    bool moveRowsIntoOrder(const QVector<int>& changedRows);
    int activeRowOf(const QString& msgId) const;
    void markOwnUpTo(const QString& convId, const QString& msgId, const QString& status);
    void placeUnreadMarker();
    bool isRunTile(int row) const;
    bool runPairsWithPrevious(int row) const;
    bool joinsPrevious(int row) const;
    QVector<int> albumRows(const QString& msgId) const;
    int runStartOf(int row) const;
    static bool drawsBubble(const MessageItem& item);
    bool breaksGroup(const MessageItem& above, const MessageItem& below) const;
    bool firstInGroup(int row) const;
    bool lastInGroup(int row) const;
    bool startsDay(int row) const;
    bool isUnreadMarker(const MessageItem& item) const;
    bool isRunHead(int row) const;
    bool showsStatus(int row) const;
    bool hasUnreadReaction(const MessageItem& item) const;
    int jumboPxOf(const MessageItem& item) const;
    std::pair<QString, QString> senderOf(const MessageItem& item) const;
    void forgetCaches(const QString& msgId);
    QStringList seenAvatarsOf(const MessageItem& item) const;
    QVariantList mediaRunAt(int row) const;

    struct DerivedEntry {
        quint64 revision{0};
        int rowKind{0};
        int cardKind{0};
        int layoutFlags{0};
        QString linkifiedText;
        QString linkifiedDesc;
        QVariantMap extra;
    };
    const DerivedEntry* derivedOf(const MessageItem& item) const;
    DerivedEntry buildDerived(const MessageItem& item) const;
    static constexpr qsizetype kDerivedCacheBytes = 2 * 1024 * 1024;
    mutable QCache<QString, DerivedEntry> m_derivedLru{kDerivedCacheBytes};
    mutable DerivedEntry m_uncachedDerived;

    QVector<MessageItem> m_items;
    mutable QVector<int> m_runStarts;
    StringMap<int> m_activeRowById;
    QHash<QString, QVariantMap> m_sharedOrigins;
    StringMap<int> m_activeRowByCliId;
    SenderResolver m_senderResolver;
    AvatarResolver m_avatarResolver;
    BankTextTest m_bankTextTest;
    UnreadReactionResolver m_unreadReactionResolver;
    bool m_english{true};
    QHash<QString, QVector<MessageItem>> m_store;
    QString m_currentConvId;
    QString m_unreadMarkerId;
    int m_pendingUnread{0};
    int m_lastMineRow{-1};
    qreal m_uiScale{1.0};
    struct RichTextEntry {
        QString html;
        quint64 revision{0};
        bool hasRichMarkup{false};
    };
    RichTextEntry buildRichTextEntry(const MessageItem& item) const;
    mutable QCache<QString, RichTextEntry> m_richTextLru{kRichTextCacheBytes};
};

}
