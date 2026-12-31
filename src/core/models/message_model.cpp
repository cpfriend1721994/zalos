#include "models/message_model_internal.h"

#include "base/image_failures.h"
#include "base/notice_localizer.h"
#include "base/url_policy.h"

#include <QMetaType>
#include <QRegularExpression>

namespace Zalos::Core::Models {

const QString& MessageItem::emptyString() {
    static const QString kEmpty;
    return kEmpty;
}

const QVariantMap& MessageItem::emptyMap() {
    static const QVariantMap kEmpty;
    return kEmpty;
}

const QVector<MessageMention>& MessageItem::emptyMentions() {
    static const QVector<MessageMention> kEmpty;
    return kEmpty;
}

const QStringList& MessageItem::emptyStringList() {
    static const QStringList kEmpty;
    return kEmpty;
}

MessageType MessageItem::parseMessageType(QStringView type) {
    if (type.isEmpty() || type == u"text") return MessageType::Text;
    if (type == u"image") return MessageType::Image;
    if (type == u"file") return MessageType::File;
    if (type == u"sticker") return MessageType::Sticker;
    if (type == u"voice") return MessageType::Voice;
    if (type == u"video") return MessageType::Video;
    if (type == u"location") return MessageType::Location;
    if (type == u"ecard") return MessageType::Ecard;
    if (type == u"system") return MessageType::System;
    if (type == u"link") return MessageType::Link;
    if (type == u"bankcard") return MessageType::Bankcard;
    if (type == u"call") return MessageType::Call;
    if (type == u"card") return MessageType::Card;
    if (type == u"poll") return MessageType::Poll;
    return MessageType::Custom;
}

QString MessageItem::messageTypeName(MessageType type) {
    static const QString kText = QStringLiteral("text");
    static const QString kImage = QStringLiteral("image");
    static const QString kFile = QStringLiteral("file");
    static const QString kSticker = QStringLiteral("sticker");
    static const QString kVoice = QStringLiteral("voice");
    static const QString kVideo = QStringLiteral("video");
    static const QString kLocation = QStringLiteral("location");
    static const QString kEcard = QStringLiteral("ecard");
    static const QString kSystem = QStringLiteral("system");
    static const QString kLink = QStringLiteral("link");
    static const QString kBankcard = QStringLiteral("bankcard");
    static const QString kCall = QStringLiteral("call");
    static const QString kCard = QStringLiteral("card");
    static const QString kPoll = QStringLiteral("poll");
    switch (type) {
    case MessageType::Text: return kText;
    case MessageType::Image: return kImage;
    case MessageType::File: return kFile;
    case MessageType::Sticker: return kSticker;
    case MessageType::Voice: return kVoice;
    case MessageType::Video: return kVideo;
    case MessageType::Location: return kLocation;
    case MessageType::Ecard: return kEcard;
    case MessageType::System: return kSystem;
    case MessageType::Link: return kLink;
    case MessageType::Bankcard: return kBankcard;
    case MessageType::Call: return kCall;
    case MessageType::Card: return kCard;
    case MessageType::Poll: return kPoll;
    case MessageType::Custom: return {};
    }
    return kText;
}

MessageStatus MessageItem::parseStatus(QStringView status) {
    if (status.isEmpty()) return MessageStatus::None;
    if (status == u"sending") return MessageStatus::Sending;
    if (status == u"sent") return MessageStatus::Sent;
    if (status == u"delivered") return MessageStatus::Delivered;
    if (status == u"seen") return MessageStatus::Seen;
    if (status == u"failed") return MessageStatus::Failed;
    return MessageStatus::Custom;
}

QString MessageItem::statusName(MessageStatus status) {
    static const QString kSending = QStringLiteral("sending");
    static const QString kSent = QStringLiteral("sent");
    static const QString kDelivered = QStringLiteral("delivered");
    static const QString kSeen = QStringLiteral("seen");
    static const QString kFailed = QStringLiteral("failed");
    switch (status) {
    case MessageStatus::None: return {};
    case MessageStatus::Sending: return kSending;
    case MessageStatus::Sent: return kSent;
    case MessageStatus::Delivered: return kDelivered;
    case MessageStatus::Seen: return kSeen;
    case MessageStatus::Failed: return kFailed;
    case MessageStatus::Custom: return {};
    }
    return {};
}

void MessageItem::sanitizeRemoteReferences() {
    const MessageExtras* ex = m_extras.constData();
    if (!ex) return;
    const QString cleanMedia = UrlPolicy::sanitizeRemoteReference(ex->mediaUrl);
    const QString cleanHref = UrlPolicy::sanitizeRemoteReference(ex->href);
    const QString animatedKey = QStringLiteral("animatedUrl");
    const bool hasAnim = ex->extra.contains(animatedKey);
    const QString cleanAnim = hasAnim ? UrlPolicy::sanitizeRemoteReference(ex->extra.value(animatedKey).toString()) : QString();
    const bool animChanged = hasAnim && (cleanAnim.isEmpty() || cleanAnim != ex->extra.value(animatedKey).toString());
    if (cleanMedia == ex->mediaUrl && cleanHref == ex->href && !animChanged) return;
    MessageExtras* mut = ensureExtras();
    mut->mediaUrl = cleanMedia;
    mut->href = cleanHref;
    if (hasAnim) {
        if (cleanAnim.isEmpty()) mut->extra.remove(animatedKey);
        else mut->extra.insert(animatedKey, cleanAnim);
    }
}

namespace {
constexpr qint64 kGroupBreakMs = 30 * 60 * 1000;

int rowKindOf(const QString& type) {
    if (type == QLatin1String("system")) return MessageKinds::RowSystem;
    if (type == QLatin1String("ecard")) return MessageKinds::RowEcard;
    if (type == QLatin1String("poll")) return MessageKinds::RowPoll;
    return MessageKinds::RowBubble;
}

int cardKindOf(const QString& type) {
    if (type == QLatin1String("file")) return MessageKinds::CardFile;
    if (type == QLatin1String("link")) return MessageKinds::CardLink;
    if (type == QLatin1String("voice")) return MessageKinds::CardVoice;
    if (type == QLatin1String("call")) return MessageKinds::CardCall;
    if (type == QLatin1String("card")) return MessageKinds::CardContact;
    if (type == QLatin1String("location")) return MessageKinds::CardLocation;
    if (type == QLatin1String("bankcard")) return MessageKinds::CardBank;
    return MessageKinds::CardNone;
}

int layoutFlagsOf(const MessageItem& item, const QString& type, const QString& text, int cardKind,
                  const QVariantMap& extra) {
    int flags = 0;
    const bool photo = type == QLatin1String("image") || type == QLatin1String("video");
    const bool sticker = type == QLatin1String("sticker");
    if (photo) flags |= MessageKinds::FlagPhoto;
    if (sticker) flags |= MessageKinds::FlagSticker;
    if ((photo && text.isEmpty() && item.quoteText().isEmpty()) || sticker) flags |= MessageKinds::FlagBubbleless;
    if (cardKind != MessageKinds::CardNone) flags |= MessageKinds::FlagHasCard;
    if (Detail::itemJumboEmojiSize(item) > 0) flags |= MessageKinds::FlagJumbo;
    if (extra.value(QStringLiteral("urgency")).toInt() > 0) flags |= MessageKinds::FlagUrgency;
    if (!extra.value(QStringLiteral("sharedMsgId")).toString().isEmpty()) flags |= MessageKinds::FlagSharedHeader;
    if (!extra.value(QStringLiteral("animatedUrl")).toString().isEmpty()) flags |= MessageKinds::FlagAnimatedMedia;
    if (item.isRecalled) {
        const QString recall = extra.value(QStringLiteral("recall")).toString();
        if (recall == QLatin1String("delete")) flags |= MessageKinds::FlagRecallDelete;
        else if (recall == QLatin1String("undo")) flags |= MessageKinds::FlagRecallUndo;
    }
    return flags;
}

bool canHoldBankNote(const MessageItem& item, const QString& type) {
    return !item.isMine && !item.isRecalled
           && (type == QLatin1String("text") || type == QLatin1String("image") || type == QLatin1String("video"));
}

QString escapedHtml(const QString& text) {
    return text.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}

qsizetype estimateVariantCost(const QVariant& v, int depth = 0) {
    if (depth > 3 || !v.isValid() || v.isNull()) return 16;
    const int id = v.metaType().id();
    if (id == QMetaType::QString) return v.toString().size() * qsizetype(sizeof(QChar)) + 32;
    if (id == QMetaType::QStringList) {
        qsizetype total = 32;
        const QStringList list = v.toStringList();
        for (const QString& s : list) total += s.size() * qsizetype(sizeof(QChar)) + 24;
        return total;
    }
    if (id == QMetaType::QVariantMap) {
        qsizetype total = 48;
        const QVariantMap map = v.toMap();
        for (auto it = map.cbegin(); it != map.cend(); ++it) {
            total += it.key().size() * qsizetype(sizeof(QChar)) + 48 + estimateVariantCost(it.value(), depth + 1);
        }
        return total;
    }
    if (id == QMetaType::QVariantList) {
        qsizetype total = 32;
        const QVariantList list = v.toList();
        for (const QVariant& elem : list) total += estimateVariantCost(elem, depth + 1);
        return total;
    }
    return 24;
}

qsizetype estimateMapCost(const QVariantMap& map) {
    qsizetype total = 48;
    for (auto it = map.cbegin(); it != map.cend(); ++it) {
        total += it.key().size() * qsizetype(sizeof(QChar)) + 48 + estimateVariantCost(it.value(), 1);
    }
    return total;
}
}

MessageModel::MessageModel(QObject* parent)
    : QAbstractListModel(parent) {
}

int MessageModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return m_items.size();
}

void MessageModel::refreshSenders() {
    if (m_items.isEmpty()) return;
    emitRows(index(0), index(int(m_items.size()) - 1), {SenderNameRole, SenderAvatarRole, SeenAvatarsRole});
}

void MessageModel::refreshUnreadReactions() {
    if (m_items.isEmpty()) return;
    emitRows(index(0), index(int(m_items.size()) - 1), {HasUnreadReactionRole});
}

void MessageModel::setEnglish(bool english) {
    if (m_english == english) return;
    m_english = english;
    if (m_items.isEmpty()) return;
    emitRows(index(0), index(int(m_items.size()) - 1), {DisplayTextRole, QuoteDisplayTextRole});
}

void MessageModel::refreshMediaTooLarge(const QString& url) {
    if (url.isEmpty()) return;
    for (int row = 0; row < m_items.size(); ++row) {
        if (m_items.at(row).mediaUrl() == url) emitRows(index(row), index(row), {MediaTooLargeRole});
    }
}

QVariant MessageModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return {};
    }

    const auto& item = m_items.at(index.row());
    switch (role) {
        case IdRole: return item.id;
        case SenderNameRole:
            if (item.senderName.isEmpty() && !item.isMine && m_senderResolver && !item.senderId.isEmpty()
                && item.senderId != QLatin1String("system"))
                return m_senderResolver(item.senderId).first;
            return item.senderName;
        case TextRole: return Detail::displayText(item);
        case TimeRole: return item.timeStr;
        case IsMineRole: return item.isMine;
        case ReactionRole: return item.reaction;
        case MessageTypeRole: return Detail::displayMessageType(item);
        case MediaUrlRole: return item.mediaUrl();
        case TimestampRole: return item.ts;
        case SenderIdRole: return item.senderId;
        case SenderAvatarRole:
            if (item.senderAvatar.isEmpty() && !item.isMine && m_senderResolver && !item.senderId.isEmpty()
                && item.senderId != QLatin1String("system"))
                return m_senderResolver(item.senderId).second;
            return item.senderAvatar;
        case StatusRole: return item.status();
        case IsRecalledRole: return item.isRecalled;
        case PollDataRole: return item.pollData();
        case PollCardRole: return item.pollCard;
        case QuoteMsgIdRole: return item.quoteMsgId();
        case QuoteSenderRole: return item.quoteSender();
        case QuoteTextRole: return item.quoteText();
        case HrefRole: return item.href();
        case FileSizeRole: return item.fileSize();
        case FirstInGroupRole: {
            if (index.row() == 0 || !drawsBubble(item)) return true;
            const auto& prev = m_items.at(index.row() - 1);
            return !drawsBubble(prev) || item.id == m_unreadMarkerId || prev.senderId != item.senderId
                   || prev.isMine != item.isMine || item.ts - prev.ts > kGroupBreakMs || Detail::localDay(prev) != Detail::localDay(item);
        }
        case LastInGroupRole: {
            int last = index.row();
            while (last + 1 < m_items.size() && joinsPrevious(last + 1)) ++last;
            if (last + 1 >= m_items.size() || !drawsBubble(m_items.at(last))) return true;
            const auto& next = m_items.at(last + 1);
            return !drawsBubble(next) || next.id == m_unreadMarkerId || next.senderId != item.senderId
                   || next.isMine != item.isMine || next.ts - item.ts > kGroupBreakMs || Detail::localDay(next) != Detail::localDay(item);
        }
        case DateSeparatorRole:
            return item.ts > 0 && (index.row() == 0
                   || Detail::localDay(m_items.at(index.row() - 1)) != Detail::localDay(item));
        case UnreadMarkerRole: return !m_unreadMarkerId.isEmpty() && item.id == m_unreadMarkerId;
        case ShowStatusRole:
            return item.isMine && index.row() == m_lastMineRow;
        case RichTextRole:
            return buildRichTextEntry(item).html;
        case HasRichMarkupRole:
            return buildRichTextEntry(item).hasRichMarkup;
        case JumboEmojiSizeRole: {
            const int baseJumboPx = Detail::itemJumboEmojiSize(item);
            return baseJumboPx > 0 ? Detail::scaledPx(baseJumboPx, m_uiScale) : 0;
        }
        case CanReactRole: return (actionsFor(item) & ActionReact) != 0;
        case CanReplyRole: return (actionsFor(item) & ActionReply) != 0;
        case CanForwardRole: return (actionsFor(item) & ActionForward) != 0;
        case HasMenuRole: return (actionsFor(item) & ActionMenu) != 0;
        case IsLocalRole: return item.id.startsWith(QLatin1String("local-"));
        case DisplayTextRole: return localizeNotice(Detail::displayText(item), m_english);
        case QuoteDisplayTextRole: return localizeNotice(item.quoteText(), m_english);
        case MediaTooLargeRole: return ImageFailures::isTooLarge(item.mediaUrl());
        case SeenAvatarsRole: {
            const QStringList& uids = item.seenUids();
            QStringList avatars;
            avatars.reserve(uids.size());
            for (const QString& uid : uids)
                avatars.append(m_avatarResolver ? m_avatarResolver(uid) : QString());
            return avatars;
        }
        case ExtraRole: return derivedOf(item)->extra;
        case RowKindRole: return derivedOf(item)->rowKind;
        case CardKindRole: return derivedOf(item)->cardKind;
        case LayoutFlagsRole: return derivedOf(item)->layoutFlags;
        case LinkifiedTextRole: return derivedOf(item)->linkifiedText;
        case LinkifiedDescRole: return derivedOf(item)->linkifiedDesc;
        case RowDataRole: return QVariant::fromValue(rowData(index.row()));
        case HasUnreadReactionRole: return m_unreadReactionResolver ? m_unreadReactionResolver(item.id) : false;
        case SeenUidsRole: return item.seenUids();
        case InMediaRunRole: return joinsPrevious(index.row());
        case RunHeadRole: {
            const int row = index.row();
            return isRunTile(row) && !joinsPrevious(row) && row + 1 < m_items.size() && joinsPrevious(row + 1);
        }
        case MediaRunRole: {
            const int row = index.row();
            if (!isRunTile(row) || joinsPrevious(row) || row + 1 >= m_items.size() || !joinsPrevious(row + 1))
                return QVariantList{};
            QVariantList tiles;
            for (int r = row; r < m_items.size() && tiles.size() < 16 && (r == row || joinsPrevious(r)); ++r) {
                const auto& t = m_items.at(r);
                const QVariantMap& tex = t.extra();
                tiles.append(QVariantMap{{"msgId", t.id}, {"messageType", t.messageType()}, {"mediaUrl", t.mediaUrl()},
                                         {"href", t.href()}, {"animatedUrl", tex.value("animatedUrl")}, {"sticker", tex.value("sticker")},
                                         {"mediaW", tex.value("mediaW")}, {"mediaH", tex.value("mediaH")},
                                         {"isMine", t.isMine}, {"senderName", t.senderName}, {"ts", t.ts}});
            }
            return tiles;
        }
        default: return {};
    }
}

MessageRowData MessageModel::rowData(int row) const {
    MessageRowData out;
    if (row < 0 || row >= m_items.size()) return out;
    const auto& item = m_items.at(row);
    const QModelIndex at = index(row);
    const auto text = [&](int role) { return data(at, role).toString(); };
    const auto flag = [&](int role) { return data(at, role).toBool(); };
    out.id = item.id;
    out.senderId = item.senderId;
    out.senderName = text(SenderNameRole);
    out.senderAvatar = text(SenderAvatarRole);
    out.text = text(TextRole);
    out.displayText = text(DisplayTextRole);
    out.messageType = text(MessageTypeRole);
    out.status = item.status();
    out.time = item.timeStr;
    out.href = item.href();
    out.mediaUrl = item.mediaUrl();
    out.reaction = item.reaction;
    out.quoteMsgId = item.quoteMsgId();
    out.quoteSender = item.quoteSender();
    out.quoteText = item.quoteText();
    out.quoteDisplayText = text(QuoteDisplayTextRole);
    out.pollData = item.pollData();
    out.mediaRun = data(at, MediaRunRole);
    out.seenUids = item.seenUids();
    out.seenAvatars = data(at, SeenAvatarsRole).toStringList();
    out.ts = double(item.ts);
    out.fileSize = double(item.fileSize());
    out.jumboEmojiSize = data(at, JumboEmojiSizeRole).toInt();
    const RichTextEntry rich = buildRichTextEntry(item);
    out.richText = rich.html;
    out.hasRichMarkup = rich.hasRichMarkup;
    const DerivedEntry* derived = derivedOf(item);
    out.extra = derived->extra;
    out.rowKind = derived->rowKind;
    out.cardKind = derived->cardKind;
    out.layoutFlags = derived->layoutFlags;
    out.linkifiedText = derived->linkifiedText;
    out.linkifiedDesc = derived->linkifiedDesc;
    out.isMine = item.isMine;
    out.isRecalled = item.isRecalled;
    out.pollCard = item.pollCard;
    out.dateSeparator = flag(DateSeparatorRole);
    out.firstInGroup = flag(FirstInGroupRole);
    out.lastInGroup = flag(LastInGroupRole);
    out.inMediaRun = flag(InMediaRunRole);
    out.runHead = flag(RunHeadRole);
    out.showStatus = flag(ShowStatusRole);
    out.unreadMarker = flag(UnreadMarkerRole);
    out.hasUnreadReaction = flag(HasUnreadReactionRole);
    const int actions = actionsFor(item);
    out.canReact = (actions & ActionReact) != 0;
    out.canReply = (actions & ActionReply) != 0;
    out.canForward = (actions & ActionForward) != 0;
    out.hasMenu = (actions & ActionMenu) != 0;
    out.isLocal = flag(IsLocalRole);
    out.mediaTooLarge = flag(MediaTooLargeRole);
    return out;
}

void MessageModel::emitRows(const QModelIndex& from, const QModelIndex& to, QList<int> roles) {
    if (!roles.isEmpty()) roles.append(RowDataRole);
    emit dataChanged(from, to, roles);
}

QHash<int, QByteArray> MessageModel::roleNames() const {
    static const QHash<int, QByteArray> kRoles{
        {IdRole, "msgId"},
        {SenderNameRole, "senderName"},
        {TextRole, "text"},
        {TimeRole, "time"},
        {IsMineRole, "isMine"},
        {ReactionRole, "reaction"},
        {MessageTypeRole, "messageType"},
        {MediaUrlRole, "mediaUrl"},
        {TimestampRole, "ts"},
        {SenderIdRole, "senderId"},
        {SenderAvatarRole, "senderAvatar"},
        {StatusRole, "status"},
        {IsRecalledRole, "isRecalled"},
        {PollDataRole, "pollData"},
        {PollCardRole, "pollCard"},
        {QuoteMsgIdRole, "quoteMsgId"},
        {QuoteSenderRole, "quoteSender"},
        {QuoteTextRole, "quoteText"},
        {HrefRole, "href"},
        {FileSizeRole, "fileSize"},
        {FirstInGroupRole, "firstInGroup"},
        {LastInGroupRole, "lastInGroup"},
        {UnreadMarkerRole, "unreadMarker"},
        {DateSeparatorRole, "dateSeparator"},
        {ShowStatusRole, "showStatus"},
        {RichTextRole, "richText"},
        {HasRichMarkupRole, "hasRichMarkup"},
        {ExtraRole, "extra"},
        {SeenUidsRole, "seenUids"},
        {JumboEmojiSizeRole, "jumboEmojiSize"},
        {MediaRunRole, "mediaRun"},
        {InMediaRunRole, "inMediaRun"},
        {CanReactRole, "canReact"},
        {CanReplyRole, "canReply"},
        {CanForwardRole, "canForward"},
        {HasMenuRole, "hasMenu"},
        {IsLocalRole, "isLocal"},
        {DisplayTextRole, "displayText"},
        {QuoteDisplayTextRole, "quoteDisplayText"},
        {MediaTooLargeRole, "mediaTooLarge"},
        {SeenAvatarsRole, "seenAvatars"},
        {RowKindRole, "rowKind"},
        {CardKindRole, "cardKind"},
        {LayoutFlagsRole, "layoutFlags"},
        {LinkifiedTextRole, "linkifiedText"},
        {LinkifiedDescRole, "linkifiedDesc"},
        {HasUnreadReactionRole, "hasUnreadReaction"},
        {RunHeadRole, "runHead"},
        {RowDataRole, "rowData"}
    };
    return kRoles;
}

bool MessageModel::drawsBubble(const MessageItem& item) {
    return item.type() != MessageType::System && item.type() != MessageType::Ecard
           && item.type() != MessageType::Poll;
}

void MessageModel::clearRichTextCache() {
    m_richTextLru.clear();
    m_derivedLru.clear();
}

void MessageModel::refreshTimeAround(int row) {
    if (row < 0 || row >= m_items.size()) return;
    const int from = qMax(0, row - 1);
    const int to = qMin(int(m_items.size()) - 1, row + 1);
    resetRunStarts(row);
    emitRows(index(row), index(row), {TimeRole, TimestampRole});
    emitRows(index(from), index(to), {FirstInGroupRole, LastInGroupRole, DateSeparatorRole});
    for (int r = from; r <= to; ++r) refreshRunsAround(r);
}

QVariantMap MessageModel::displayExtra(const MessageItem& item) const {
    if (m_sharedOrigins.isEmpty()) return item.extra();
    const auto origin = m_sharedOrigins.constFind(item.id);
    if (origin == m_sharedOrigins.constEnd()) return item.extra();
    QVariantMap extra = item.extra();
    for (auto it = origin->cbegin(); it != origin->cend(); ++it) extra.insert(it.key(), it.value());
    return extra;
}

const MessageModel::DerivedEntry* MessageModel::derivedOf(const MessageItem& item) const {
    if (item.id.isEmpty()) {
        m_uncachedDerived = buildDerived(item);
        return &m_uncachedDerived;
    }
    if (const DerivedEntry* cached = m_derivedLru.object(item.id); cached && cached->revision == item.derivedRevision)
        return cached;
    DerivedEntry entry = buildDerived(item);
    const qsizetype cost = (item.id.size() + entry.linkifiedText.size() + entry.linkifiedDesc.size())
                               * qsizetype(sizeof(QChar)) + estimateMapCost(entry.extra) + 256;
    if (cost > m_derivedLru.maxCost()) {
        m_uncachedDerived = std::move(entry);
        return &m_uncachedDerived;
    }
    auto* ptr = new DerivedEntry(std::move(entry));
    if (!m_derivedLru.insert(item.id, ptr, cost)) {
        m_uncachedDerived = buildDerived(item);
        return &m_uncachedDerived;
    }
    return m_derivedLru.object(item.id);
}

MessageModel::DerivedEntry MessageModel::buildDerived(const MessageItem& item) const {
    DerivedEntry entry;
    entry.revision = item.derivedRevision;
    entry.extra = displayExtra(item);
    const QString type = Detail::displayMessageType(item);
    const QString text = Detail::displayText(item);
    entry.rowKind = rowKindOf(type);
    entry.cardKind = cardKindOf(type);
    entry.layoutFlags = layoutFlagsOf(item, type, text, entry.cardKind, entry.extra);
    if (m_bankTextTest && canHoldBankNote(item, type) && m_bankTextTest(text)) entry.layoutFlags |= MessageKinds::FlagBankNote;
    const bool plainLinkCard = type == QLatin1String("link") && !item.href().isEmpty();
    const bool linkNote = plainLinkCard && !entry.extra.value(QStringLiteral("linkTitle")).toString().isEmpty();
    if (entry.rowKind == MessageKinds::RowSystem || entry.cardKind == MessageKinds::CardLink)
        entry.linkifiedText = plainLinkCard && !linkNote ? escapedHtml(text) : linkifyPlain(text);
    if (type == QLatin1String("link") || type == QLatin1String("ecard")) {
        const QString desc = entry.extra.value(QStringLiteral("desc")).toString();
        entry.linkifiedDesc = plainLinkCard ? escapedHtml(desc) : linkifyPlain(desc);
    }
    return entry;
}

int MessageModel::actionsFor(const MessageItem& item) {
    if (item.isRecalled) return 0;
    int actions = 0;
    switch (item.type()) {
    case MessageType::Text:
    case MessageType::Image:
    case MessageType::Video:
        actions = ActionReact | ActionReply | ActionForward | ActionCopy | ActionMenu;
        break;
    case MessageType::Link:
        actions = item.extra().value(QStringLiteral("template")).toBool()
                      ? ActionForward | ActionCopy | ActionMenu
                      : ActionReact | ActionReply | ActionForward | ActionCopy | ActionMenu;
        break;
    case MessageType::File:
        actions = ActionReact | ActionReply | ActionForward | ActionMenu;
        break;
    case MessageType::Location:
    case MessageType::Card:
        actions = ActionReply | ActionForward | ActionMenu;
        break;
    case MessageType::Sticker:
        actions = ActionReply | ActionMenu;
        if (const QVariantMap sticker = item.extra().value(QStringLiteral("sticker")).toMap();
            sticker.value(QStringLiteral("id")).toLongLong() > 0 || sticker.value(QStringLiteral("aiId")).toLongLong() > 0)
            actions |= ActionForward;
        break;
    case MessageType::Voice:
        actions = ActionReply | ActionMenu;
        break;
    case MessageType::Call:
        actions = ActionMenu;
        break;
    case MessageType::Bankcard:
        actions = ActionForward | ActionMenu;
        break;
    case MessageType::Ecard:
    case MessageType::System:
    case MessageType::Poll:
    case MessageType::Custom:
        break;
    }
    if (!isServerId(item.id)) actions &= ActionCopy | ActionMenu;
    return actions;
}

bool MessageModel::isServerId(const QString& msgId) {
    return !msgId.isEmpty() && !msgId.startsWith(QLatin1String("local-")) && !msgId.contains(QLatin1Char('_'));
}

QVariantMap MessageModel::getMessageById(const QString& msgId) const {
    auto toMap = [this](const MessageItem& item) -> QVariantMap {
        const int actions = actionsFor(item);
        const bool resolvable = !item.isMine && m_senderResolver && !item.senderId.isEmpty()
                                && item.senderId != QLatin1String("system");
        const QString senderName = item.senderName.isEmpty() && resolvable ? m_senderResolver(item.senderId).first : item.senderName;
        const QString senderAvatar = item.senderAvatar.isEmpty() && resolvable ? m_senderResolver(item.senderId).second : item.senderAvatar;
        const QVariantMap& ex = item.extra();
        const QVariantMap stickerMap = ex.value(QStringLiteral("sticker")).toMap();
        return {
            {"id", item.id},
            {"senderName", senderName},
            {"senderAvatar", senderAvatar},
            {"text", item.text},
            {"time", item.timeStr},
            {"isMine", item.isMine},
            {"messageType", item.messageType()},
            {"mediaUrl", item.mediaUrl()},
            {"href", item.href()},
            {"ts", item.ts},
            {"senderId", item.senderId},
            {"actions", actions},
            {"canReact", (actions & ActionReact) != 0},
            {"canReply", (actions & ActionReply) != 0},
            {"canForward", (actions & ActionForward) != 0},
            {"canCopy", (actions & ActionCopy) != 0},
            {"hasMenu", (actions & ActionMenu) != 0},
            {"hasCoords", ex.value(QStringLiteral("hasCoords")).toBool()},
            {"lat", ex.value(QStringLiteral("lat")).toDouble()},
            {"lng", ex.value(QStringLiteral("lng")).toDouble()},
            {"bankBin", ex.value(QStringLiteral("binBank")).toInt()},
            {"bankName", ex.value(QStringLiteral("bankName")).toString()},
            {"bankAccount", ex.value(QStringLiteral("accountNumber")).toString()},
            {"bankHolder", ex.value(QStringLiteral("accountHolder")).toString()},
            {"stickerId", stickerMap.value(QStringLiteral("id")).toLongLong()},
            {"stickerCateId", stickerMap.value(QStringLiteral("cateId")).toLongLong()},
            {"stickerType", stickerMap.value(QStringLiteral("type")).toInt()},
            {"aiSticker", stickerMap.contains(QStringLiteral("aiId")) ? stickerMap : QVariantMap()},
            {"uid", ex.value(QStringLiteral("uid")).toString()},
            {"phone", ex.value(QStringLiteral("phone")).toString()}
        };
    };
    const int activeRow = denseValue(m_activeRowById, msgId, -1);
    if (activeRow >= 0 && activeRow < m_items.size()) {
        return toMap(m_items.at(activeRow));
    }
    for (auto it = m_store.constBegin(); it != m_store.constEnd(); ++it) {
        for (const auto& item : it.value()) {
            if (item.id == msgId) return toMap(item);
        }
    }
    return {};
}

void MessageModel::setUiScale(qreal scale) {
    const qreal clamped = qBound(0.8, scale, 1.5);
    if (qAbs(clamped - m_uiScale) < 0.001) return;
    m_uiScale = clamped;
    m_richTextLru.clear();
    if (!m_items.isEmpty()) {
        emitRows(index(0), index(m_items.size() - 1), {RichTextRole, HasRichMarkupRole, JumboEmojiSizeRole});
    }
}

QString MessageModel::replyStep(const QString& fromId, int direction) const {
    if (direction == 0) return {};
    const int count = int(m_items.size());
    int row = fromId.isEmpty() ? -1 : rowOfMessage(fromId);
    if (row < 0) {
        if (direction > 0) return {};
        row = count;
    }
    const int step = direction < 0 ? -1 : 1;
    for (int r = row + step; r >= 0 && r < count; r += step) {
        const MessageItem& m = m_items.at(r);
        if (actionsFor(m) & ActionReply) return m.id;
    }
    return {};
}

int MessageModel::rowOfMessage(const QString& msgId) const {
    const int row = activeRowOf(msgId);
    return (row >= 0 && row < m_items.size()) ? row : -1;
}

QString MessageModel::internMessageType(QStringView type) {
    const MessageType parsed = MessageItem::parseMessageType(type);
    return parsed == MessageType::Custom ? type.toString() : MessageItem::messageTypeName(parsed);
}

QString MessageModel::internStatus(QStringView status) {
    const MessageStatus parsed = MessageItem::parseStatus(status);
    return parsed == MessageStatus::Custom ? status.toString() : MessageItem::statusName(parsed);
}

}
