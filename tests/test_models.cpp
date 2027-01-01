#include <QElapsedTimer>
#include <QTest>
#include <QDateTime>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QTextCursor>
#include <QTextDocument>
#include <memory>
#include "models/conversation_model.h"
#include "models/selection_set.h"
#include "models/message_model.h"
#include "models/message_merge.h"
#include "models/contact_model.h"
#include "base/dense_hash.h"
#include "base/repeat_gate.h"
#include "base/text_fold.h"
#include "models/encrypted_payload.h"
#include "models/html_paste.h"
#include "models/emoji_catalog.h"
#include "models/cloud_items_model.h"
#include "models/variant_row_model.h"
#include "models/conversation_shared_model.h"
#include "models/message_splitter.h"
#include "views/chat_suggest_views.h"
#include "views/message_extra_views.h"
#include "views/chat_composer_views.h"
#include "views/media_views.h"
#include "views/settings_views.h"
#include "views/social_views.h"
#include "models/message_search_model.h"
#include <algorithm>

using namespace Zalos::Core;
using namespace Zalos::Core::Models;

namespace {

QString convIdAt(const ConversationModel& model, int row)
{
    return model.data(model.index(row), ConversationModel::IdRole).toString();
}

struct EmojiCell {
    QString glyph;
    QString code;
    QString insert;
    QString icon;
};

QStringList emojiSections(EmojiCatalog& catalog)
{
    EmojiRowModel rows;
    rows.setCatalog(&catalog);
    QStringList names;
    for (int row = 0; row < rows.rowCount(); ++row) {
        const QModelIndex idx = rows.index(row);
        if (rows.data(idx, EmojiRowModel::IsHeaderRole).toBool()) names << rows.data(idx, EmojiRowModel::NameEnRole).toString();
    }
    return names;
}

QVector<EmojiCell> emojiCells(EmojiCatalog& catalog, const QString& section)
{
    EmojiRowModel rows;
    rows.setCatalog(&catalog);
    QVector<EmojiCell> cells;
    bool inside = false;
    for (int row = 0; row < rows.rowCount(); ++row) {
        const QModelIndex idx = rows.index(row);
        if (rows.data(idx, EmojiRowModel::IsHeaderRole).toBool()) {
            inside = rows.data(idx, EmojiRowModel::NameEnRole).toString() == section;
            continue;
        }
        if (!inside) continue;
        const QStringList glyphs = rows.glyphsAt(row);
        const QStringList codes = rows.codesAt(row);
        const QStringList inserts = rows.insertsAt(row);
        const QStringList icons = rows.iconsAt(row);
        for (int col = 0; col < glyphs.size(); ++col)
            cells.append({glyphs.at(col), codes.at(col), inserts.at(col), icons.at(col)});
    }
    return cells;
}

qint64 runBaseMs()
{
    return QDateTime(QDate(2026, 11, 2), QTime(9, 0)).toMSecsSinceEpoch();
}

MessageItem runImage(int i)
{
    MessageItem m;
    m.id = QStringLiteral("run-%1").arg(i);
    m.cliMsgId = QStringLiteral("cli-run-%1").arg(i);
    m.senderId = QStringLiteral("u-new");
    m.setMessageType(MessageType::Image);
    m.setMediaUrl(QStringLiteral("https://cdn.example/run-%1.jpg").arg(i));
    m.ts = runBaseMs() + i * 1000LL;
    return m;
}

void loadImageRun(MessageModel& model, const QString& convId, int count)
{
    QVector<MessageItem> rows;
    rows.reserve(count);
    for (int i = 0; i < count; ++i) rows.append(runImage(i));
    model.loadConversation(convId);
    model.mergeMessages(convId, rows);
}

QStringList pasteStyles(const HtmlPaste& paste)
{
    QStringList out;
    for (const QVariant& v : paste.styles) {
        const QVariantMap m = v.toMap();
        out << QStringLiteral("%1:%2").arg(m.value(QStringLiteral("st")).toString(),
                                            paste.text.mid(m.value(QStringLiteral("start")).toInt(), m.value(QStringLiteral("len")).toInt()));
    }
    return out;
}

QString headRows(const MessageModel& model)
{
    QStringList heads;
    for (int row = 0; row < model.rowCount(); ++row) {
        if (!model.data(model.index(row), MessageModel::InMediaRunRole).toBool()) heads << QString::number(row);
    }
    return heads.join(QStringLiteral(","));
}

QString rowKey(const MessageModel& model, int row)
{
    static const int roles[] = {
        MessageModel::IdRole, MessageModel::MessageTypeRole, MessageModel::MediaUrlRole, MessageModel::TextRole,
        MessageModel::TimestampRole, MessageModel::IsRecalledRole, MessageModel::FirstInGroupRole,
        MessageModel::LastInGroupRole, MessageModel::DateSeparatorRole, MessageModel::ShowStatusRole,
        MessageModel::UnreadMarkerRole, MessageModel::InMediaRunRole, MessageModel::MediaRunRole
    };
    QStringList parts;
    const QModelIndex idx = model.index(row);
    for (const int role : roles) {
        if (role == MessageModel::MediaRunRole) {
            QStringList ids;
            for (const QVariant& tile : model.data(idx, role).toList()) {
                ids << tile.toMap().value(QStringLiteral("msgId")).toString();
            }
            parts << ids.join(QStringLiteral(","));
        } else {
            parts << model.data(idx, role).toString();
        }
    }
    return parts.join(QStringLiteral("|"));
}

void loadFreshCopy(const MessageModel& source, const QString& convId, int unreadCount, MessageModel& fresh)
{
    const QVector<MessageItem> rows = source.threadOf(convId);
    fresh.loadConversation(QStringLiteral("c-fresh"));
    fresh.mergeMessages(QStringLiteral("c-fresh"), rows);
    if (unreadCount > 0) fresh.setUnreadMarker(QStringLiteral("c-fresh"), unreadCount);
}

MessageItem ownLocal(const QString& cliMsgId, qint64 ts)
{
    MessageItem m;
    m.id = QStringLiteral("local-") + cliMsgId;
    m.cliMsgId = cliMsgId;
    m.senderId = QStringLiteral("u-me");
    m.isMine = true;
    m.text = QStringLiteral("fixture ") + cliMsgId;
    m.setStatus(MessageStatus::Sending);
    m.ts = ts;
    m.tsOrigin = TsOrigin::Provisional;
    return m;
}

MessageItem ownServerCopy(const QString& id, const QString& cliMsgId, qint64 ts)
{
    MessageItem m = ownLocal(cliMsgId, ts);
    m.id = id;
    m.setStatus(MessageStatus::Sent);
    m.timeStr = QStringLiteral("srv-") + id;
    m.tsOrigin = TsOrigin::Server;
    return m;
}

MessageItem peerMessage(const QString& id, qint64 ts)
{
    MessageItem m;
    m.id = id;
    m.senderId = QStringLiteral("u-peer");
    m.text = QStringLiteral("fixture ") + id;
    m.ts = ts;
    m.tsOrigin = TsOrigin::Server;
    return m;
}

QString threadIds(const MessageModel& model, const QString& convId)
{
    QStringList ids;
    for (const MessageItem& m : model.threadOf(convId)) ids << m.id;
    return ids.join(QStringLiteral(","));
}

void compareRows(const MessageModel& actual, const MessageModel& expected)
{
    QCOMPARE(actual.rowCount(), expected.rowCount());
    for (int row = 0; row < actual.rowCount(); ++row) {
        QCOMPARE(rowKey(actual, row), rowKey(expected, row));
    }
}

}

static SharedItem cloudRow(const char* id, SharedKind kind, const char* title, const char* url, qint64 ts, qint64 size) {
    SharedItem row;
    row.id = QString::fromLatin1(id);
    row.kind = kind;
    row.title = QString::fromUtf8(title);
    row.url = QString::fromLatin1(url);
    row.ts = ts;
    row.fileSize = size;
    return row;
}

static QVector<SharedItem> cloudRowsOf(const QVector<SharedItem>& rows, const QString& kind) {
    static const QStringList kinds{"media", "video", "file", "link", "voice", "map", "bank"};
    QVector<SharedItem> out;
    for (const SharedItem& row : rows) {
        if (kind == QLatin1String("all") || kinds.at(int(row.kind)) == kind) out.append(row);
    }
    return out;
}

class TestModels : public QObject {
    Q_OBJECT

private slots:
    void testRowSnapshotFollowsTheRoles() {
        MessageModel model;
        QSignalSpy changes(&model, &QAbstractItemModel::dataChanged);
        QVector<MessageItem> items;
        for (int i = 0; i < 4; ++i) {
            MessageItem m;
            m.id = QStringLiteral("snap-%1").arg(i);
            m.senderId = i < 2 ? QStringLiteral("u-a") : QStringLiteral("u-b");
            m.senderName = QStringLiteral("Fixture %1").arg(i / 2);
            m.text = i == 1 ? QStringLiteral("https://example.invalid/fixture") : QStringLiteral("Fixture line");
            m.ts = 1760000000000 + i * 20000;
            m.timeStr = QStringLiteral("10:0%1").arg(i);
            m.isMine = i >= 2;
            m.setStatus(m.isMine ? MessageStatus::Sent : MessageStatus::None);
            items.append(m);
        }
        items[3].setQuoteMsgId(QStringLiteral("snap-0"));
        items[3].setQuoteText(QStringLiteral("Fixture quote"));
        model.loadConversation(QStringLiteral("c-snap"));
        model.mergeMessages(QStringLiteral("c-snap"), items);
        QCOMPARE(model.rowCount(), 4);

        const auto check = [&model]() {
            for (int row = 0; row < model.rowCount(); ++row) {
                const QModelIndex at = model.index(row);
                const auto snapshot = at.data(MessageModel::RowDataRole).value<MessageRowData>();
                QVERIFY(snapshot == model.rowData(row));
                QCOMPARE(snapshot.id, at.data(MessageModel::IdRole).toString());
                QCOMPARE(snapshot.text, at.data(MessageModel::TextRole).toString());
                QCOMPARE(snapshot.richText, at.data(MessageModel::RichTextRole).toString());
                QCOMPARE(snapshot.senderName, at.data(MessageModel::SenderNameRole).toString());
                QCOMPARE(snapshot.status, at.data(MessageModel::StatusRole).toString());
                QCOMPARE(snapshot.reaction, at.data(MessageModel::ReactionRole).toString());
                QCOMPARE(snapshot.quoteText, at.data(MessageModel::QuoteTextRole).toString());
                QCOMPARE(snapshot.firstInGroup, at.data(MessageModel::FirstInGroupRole).toBool());
                QCOMPARE(snapshot.lastInGroup, at.data(MessageModel::LastInGroupRole).toBool());
                QCOMPARE(snapshot.dateSeparator, at.data(MessageModel::DateSeparatorRole).toBool());
                QCOMPARE(snapshot.layoutFlags, at.data(MessageModel::LayoutFlagsRole).toInt());
                QCOMPARE(snapshot.isRecalled, at.data(MessageModel::IsRecalledRole).toBool());
            }
        };
        check();
        changes.clear();
        model.setReaction(QStringLiteral("c-snap"), QStringLiteral("snap-0"), QStringLiteral("👍 1"));
        model.setStatus(QStringLiteral("c-snap"), QStringLiteral("snap-3"), QStringLiteral("seen"));
        model.markRecalled(QStringLiteral("c-snap"), QStringLiteral("snap-1"), QStringLiteral("Fixture gone"));
        QVERIFY(changes.count() >= 3);
        for (const QList<QVariant>& change : std::as_const(changes)) {
            const auto roles = change.at(2).value<QList<int>>();
            QVERIFY(roles.isEmpty() || roles.contains(int(MessageModel::RowDataRole)));
        }
        check();
        QCOMPARE(model.rowData(0).reaction, QStringLiteral("👍 1"));
        QCOMPARE(model.rowData(3).status, QStringLiteral("seen"));
        QVERIFY(model.rowData(1).isRecalled);
        QVERIFY(model.rowData(-1) == MessageRowData());
    }

    void testRowListModelsKeepTheirRoles() {
        const auto namesOf = [](const QAbstractListModel& model) {
            const QHash<int, QByteArray> names = model.roleNames();
            QList<int> roles = names.keys();
            std::sort(roles.begin(), roles.end());
            QByteArrayList out;
            for (int i = 0; i < roles.size(); ++i) {
                if (roles.at(i) != Qt::UserRole + 1 + i) return QByteArray("gap");
                out.append(names.value(roles.at(i)));
            }
            return out.join(' ');
        };
        QCOMPARE(namesOf(Zalos::Core::Views::LabelCandidateModel()), QByteArray("convId convName convAvatar convIsGroup labelId foldedName"));
        QCOMPARE(namesOf(Zalos::Core::Views::ForwardTargetModel()), QByteArray("convId convName convAvatar convIsGroup convMemberCount convMemberAvatars convLastMessage foldedName"));
        QCOMPARE(namesOf(Zalos::Core::Views::GroupInviteModel()), QByteArray("groupId groupName groupAvatar groupMemberCount groupIsMember foldedName"));
        QCOMPARE(namesOf(Zalos::Core::Views::LocalPeopleModel()), QByteArray("uid name avatar isFriend subtitle isSent"));
        QCOMPARE(namesOf(Zalos::Core::Views::ProfileGroupModel()), QByteArray("groupId groupName groupAvatar groupMemberCount"));
        QCOMPARE(namesOf(Zalos::Core::Views::AvatarHistoryModel()), QByteArray("photoId thumb url"));
        QCOMPARE(namesOf(Zalos::Core::Views::OptionListModel()), QByteArray("value label family"));
        QCOMPARE(namesOf(Zalos::Core::Views::GifGridModel()), QByteArray("gifId preview url gifWidth gifHeight"));
        QCOMPARE(namesOf(Zalos::Core::Views::StickerGridModel()), QByteArray("stickerId cateId stickerType url animatedUrl spriteUrl frames duration stickerText stickerData"));
        QCOMPARE(namesOf(Zalos::Core::Views::ChatSearchHitModel()), QByteArray("msgId avatar senderName text ts"));
        QCOMPARE(namesOf(Zalos::Core::Views::DraftAttachmentModel()), QByteArray("url name isImage isVideo fileSize glyph"));
        QCOMPARE(namesOf(MessageSearchModel([](const QString&) { return QVector<MessageSearchModel::Hit>(); })), QByteArray("msgId convId convName avatar isGroup senderName text ts memberAvatars memberCount"));
    }

    void testMessageSearchStopsOlderRuns() {
        QList<Zalos::Core::StopFlag> flags;
        QList<std::function<void(QVector<MessageSearchModel::Hit>)>> replies;
        {
            MessageSearchModel model(MessageSearchModel::Async{},
                                     [&](const QString&, const Zalos::Core::StopFlag& stop, std::function<void(QVector<MessageSearchModel::Hit>)> done) {
                                         flags.append(stop);
                                         replies.append(std::move(done));
                                     });
            model.setQuery(QStringLiteral("first"));
            QTRY_COMPARE(flags.size(), 1);
            QVERIFY(!flags.at(0)->load());
            model.setQuery(QStringLiteral("second"));
            QVERIFY(flags.at(0)->load());
            QTRY_COMPARE(flags.size(), 2);
            QVERIFY(!flags.at(1)->load());
            replies.at(0)({MessageSearchModel::Hit{.msgId = QStringLiteral("old")}});
            QCOMPARE(model.rowCount(), 0);
            replies.at(1)({MessageSearchModel::Hit{.msgId = QStringLiteral("new")}});
            QCOMPARE(model.rowCount(), 1);
            model.setQuery(QStringLiteral("third"));
            QTRY_COMPARE(flags.size(), 3);
            model.clear();
            QVERIFY(flags.at(2)->load());
            model.setQuery(QStringLiteral("fourth"));
            QTRY_COMPARE(flags.size(), 4);
        }
        QVERIFY(flags.at(3)->load());
    }

    void testRowListModelReadsAndDiffsRows() {
        using Zalos::Core::Views::LocalPeopleModel;
        LocalPeopleModel people;
        const auto person = [](const QString& id, const QString& name, bool isFriend) {
            return QVariant(QVariantMap{{"uid", id}, {"name", name}, {"avatar", "a" + id}, {"isFriend", isFriend}, {"subtitle", "s" + id}});
        };
        QSignalSpy counts(&people, &LocalPeopleModel::countChanged);
        QSignalSpy resets(&people, &QAbstractItemModel::modelReset);
        QSignalSpy changes(&people, &QAbstractItemModel::dataChanged);
        people.setRows({person("1", "An", true), person("2", "Binh", false)});
        QCOMPARE(people.property("count").toInt(), 2);
        QCOMPARE(people.rowCount(people.index(0)), 0);
        QCOMPARE(people.data(people.index(0), LocalPeopleModel::UidRole), QVariant(QString("1")));
        QCOMPARE(people.data(people.index(0), LocalPeopleModel::IsFriendRole), QVariant(true));
        QCOMPARE(people.data(people.index(1), LocalPeopleModel::SubtitleRole), QVariant(QString("s2")));
        QVERIFY(!people.data(people.index(0), Qt::DisplayRole).isValid());
        QVERIFY(!people.data(people.index(0), LocalPeopleModel::IsSentRole + 1).isValid());
        QVERIFY(!people.data(QModelIndex(), LocalPeopleModel::UidRole).isValid());
        people.setRows({person("1", "An", true), person("2", "Binh", true)});
        QCOMPARE(changes.size(), 1);
        QCOMPARE(changes.first().at(2).value<QList<int>>(), QList<int>{LocalPeopleModel::IsFriendRole});
        QCOMPARE(counts.size(), 1);
        people.setRows({person("2", "Binh", true)});
        QCOMPARE(counts.size(), 2);
        QCOMPARE(resets.size(), 1);

        Zalos::Core::Views::StickerGridModel stickers;
        stickers.setSource({QVariantMap{{"id", "7"}, {"cateId", 3}, {"type", 2}}});
        QCOMPARE(stickers.count(), 1);
        QCOMPARE(stickers.data(stickers.index(0), Zalos::Core::Views::StickerGridModel::CateIdRole), QVariant(3));
        QCOMPARE(stickers.data(stickers.index(0), Zalos::Core::Views::StickerGridModel::StickerDataRole).toMap().value("id").toString(),
                 QString("7"));
        stickers.setActive(false);
        QCOMPARE(stickers.rowCount(), 0);
        QVERIFY(!stickers.data(stickers.index(0), Zalos::Core::Views::StickerGridModel::CateIdRole).isValid());
    }

    void testSharedModelLinkPreviewsAndFileExtension() {
        ConversationSharedModel shared;
        QSignalSpy previews(&shared, &ConversationSharedModel::linkPreviewsChanged);
        const double march = double(QDateTime(QDate(2024, 3, 5), QTime(12, 0)).toMSecsSinceEpoch());
        QCOMPARE(ConversationSharedModel::formatMonthText(march, false), QStringLiteral("Tháng 3, 2024"));
        QCOMPARE(ConversationSharedModel::formatMonthText(march, true), QStringLiteral("March 2024"));
        QVERIFY(ConversationSharedModel::formatMonthText(0, false).isEmpty());
        QVERIFY(!shared.hasLinkPreviews());
        shared.setCategoryItems("links", {QVariantMap{{"msgId", "l1"}, {"url", "https://example.org/a"}, {"title", "A"}}});
        QVERIFY(!shared.hasLinkPreviews());
        QCOMPARE(previews.count(), 0);
        shared.setCategoryItems("links", {QVariantMap{{"msgId", "l1"}, {"url", "https://example.org/a"}, {"title", "A"}},
                                          QVariantMap{{"msgId", "l2"}, {"url", "https://example.org/b"}, {"title", "B"},
                                                      {"thumb", "https://example.org/b.jpg"}}});
        QVERIFY(shared.hasLinkPreviews());
        QCOMPARE(previews.count(), 1);
        shared.setCategoryItems("media", {QVariantMap{{"msgId", "m1"}, {"thumb", "https://example.org/m.jpg"}, {"isVideo", false}}});
        QVERIFY(!shared.hasLinkPreviews());
        QCOMPARE(previews.count(), 2);
        QCOMPARE(shared.count(), 1);
        shared.setCategoryItems("links", {QVariantMap{{"msgId", "l2"}, {"url", "https://example.org/b"}, {"thumb", "https://example.org/b.jpg"}}});
        QVERIFY(shared.hasLinkPreviews());
        QCOMPARE(previews.count(), 3);
        shared.setCategoryItems("links", {});
        QVERIFY(!shared.hasLinkPreviews());
        QCOMPARE(previews.count(), 4);
        QCOMPARE(shared.count(), 0);

        shared.setCategoryItems("files", {QVariantMap{{"msgId", "f1"}, {"title", "report.PDF"}, {"url", "https://example.org/f"},
                                                      {"fileSize", 2048}}});
        int row = -1;
        for (int i = 0; i < shared.rowCount(); ++i) {
            if (shared.data(shared.index(i), ConversationSharedModel::MsgIdRole).toString() == QLatin1String("f1")) row = i;
        }
        QVERIFY(row >= 0);
        QCOMPARE(shared.data(shared.index(row), ConversationSharedModel::ExtRole).toString().toLower(), QString("pdf"));
        QVERIFY(!shared.data(shared.index(row), ConversationSharedModel::FileSizeTextRole).toString().isEmpty());
        shared.clear();
        QVERIFY(!shared.hasLinkPreviews());
    }

    void testSetSenderRefreshesPresentationAndRuns() {
        MessageModel model;
        loadImageRun(model, QStringLiteral("c-run"), 6);
        QSignalSpy spy(&model, &QAbstractItemModel::dataChanged);
        model.setSender(QStringLiteral("c-run"), QStringLiteral("run-3"), QStringLiteral("u-other"));
        bool headRefreshed = false;
        for (const QList<QVariant>& args : std::as_const(spy)) {
            const int top = args.at(0).toModelIndex().row();
            const QList<int> roles = args.at(2).value<QList<int>>();
            if (top == 0 && (roles.isEmpty() || roles.contains(MessageModel::MediaRunRole))) headRefreshed = true;
        }
        QVERIFY(headRefreshed);

        MessageItem named = runImage(10);
        named.id = QStringLiteral("named");
        named.setMessageType(MessageType::Text);
        named.senderName = QStringLiteral("Old Name");
        named.senderAvatar = QStringLiteral("https://cdn.example/old.png");
        model.mergeMessages(QStringLiteral("c-run"), {named});
        model.setSender(QStringLiteral("c-run"), QStringLiteral("named"), QStringLiteral("u-other"));
        QVERIFY(model.message(QStringLiteral("c-run"), QStringLiteral("named")).senderName.isEmpty());
        QVERIFY(model.message(QStringLiteral("c-run"), QStringLiteral("named")).senderAvatar.isEmpty());
    }

    void testLeftWholeKeepsSurrogatePairs() {
        const QString emoji = QStringLiteral("😀");
        QCOMPARE(emoji.size(), 2);
        const QString text = QStringLiteral("ab") + emoji + QStringLiteral("cd");
        QCOMPARE(leftWhole(text, 3), QStringLiteral("ab"));
        QCOMPARE(leftWhole(text, 4), QStringLiteral("ab") + emoji);
        QCOMPARE(leftWhole(text, 2), QStringLiteral("ab"));
        QCOMPARE(leftWhole(text, 100), text);
        QCOMPARE(leftWhole(text, 0), QString());
        QCOMPARE(leftWhole(QString(), 5), QString());
        const QString lone = QStringLiteral("ab") + QChar(0xD83D) + QStringLiteral("cd");
        QCOMPARE(leftWhole(lone, 3), QStringLiteral("ab") + QChar(0xD83D));
        for (qsizetype n = 1; n <= text.size(); ++n) {
            const QString cut = leftWhole(text, n);
            QVERIFY(cut.size() <= n);
            QVERIFY(!cut.endsWith(QChar(0xD83D)));
        }
    }

    void testAccentInsensitiveSearch() {
        QCOMPARE(foldForSearch(QStringLiteral("Nguyễn Đức Thắng")), QStringLiteral("nguyen duc thang"));

        ConversationModel convs;
        ConversationItem a; a.id = "c1"; a.name = QStringLiteral("Nhóm Đi Học");
        ConversationItem b; b.id = "c2"; b.name = QStringLiteral("Fixture Peer");
        convs.setConversations({a, b});
        convs.setSearchFilter("di hoc");
        QCOMPARE(convs.rowCount(), 1);
        convs.setSearchFilter("");
        QCOMPARE(convs.rowOfConversation(QStringLiteral("c1")), 0);
        QCOMPARE(convs.rowOfConversation(QStringLiteral("c2")), 1);
        QCOMPARE(convs.rowOfConversation(QStringLiteral("missing")), -1);
        QCOMPARE(convs.idAtRow(0), QStringLiteral("c1"));
        QCOMPARE(convs.idAtRow(1), QStringLiteral("c2"));
        QCOMPARE(convs.idAtRow(-1), QString());
        QCOMPARE(convs.idAtRow(99), QString());
    }

    void testConversationRangeSelection() {
        ConversationModel convs;
        ConversationItem a; a.id = "c1"; a.name = QStringLiteral("Fixture One");
        ConversationItem b; b.id = "c2"; b.name = QStringLiteral("Fixture Two");
        ConversationItem c; c.id = "c3"; c.name = QStringLiteral("Fixture Three");
        ConversationItem d; d.id = "c4"; d.name = QStringLiteral("Fixture Four");
        convs.setConversations({a, b, c, d});
        QCOMPARE(convs.idsInRowRange(1, 2), (QStringList{QStringLiteral("c2"), QStringLiteral("c3")}));
        QCOMPARE(convs.idsInRowRange(2, 1), (QStringList{QStringLiteral("c2"), QStringLiteral("c3")}));
        QCOMPARE(convs.idsInRowRange(-3, 99), (QStringList{QStringLiteral("c1"), QStringLiteral("c2"),
                                                           QStringLiteral("c3"), QStringLiteral("c4")}));
        QVERIFY(convs.idsInRowRange(7, 9).isEmpty());

        SelectionSet picks;
        picks.setMaxCount(3);
        QVERIFY(picks.add(QStringLiteral("c1")));
        QVERIFY(picks.addAll({QStringLiteral("c1"), QStringLiteral("c2")}));
        QCOMPARE(picks.count(), 2);
        QVERIFY(!picks.addAll(convs.idsInRowRange(0, 3)));
        QCOMPARE(picks.count(), 3);
        QVERIFY(picks.contains(QStringLiteral("c3")));
        QVERIFY(!picks.contains(QStringLiteral("c4")));
    }

    void testLocalEchoBridgedByCliMsgId() {
        MessageModel model;
        model.loadConversation("t");
        MessageItem echo1; echo1.id = "local-1-1"; echo1.cliMsgId = "1700000000001"; echo1.text = "ok"; echo1.ts = 10;
        echo1.isMine = true; echo1.setStatus(MessageStatus::Sending);
        MessageItem echo2; echo2.id = "local-1-2"; echo2.cliMsgId = "1700000000002"; echo2.text = "ok"; echo2.ts = 11;
        echo2.isMine = true; echo2.setStatus(MessageStatus::Sending);
        model.mergeMessages("t", {echo1, echo2});

        MessageItem server; server.id = "5002"; server.cliMsgId = "1700000000002"; server.text = "ok"; server.ts = 11;
        server.isMine = true;
        model.mergeMessages("t", {server});
        QCOMPARE(model.rowCount(), 2);
        QVERIFY(model.contains("t", "local-1-1"));
        QVERIFY(model.contains("t", "5002"));
        QVERIFY(!model.contains("t", "local-1-2"));
        QCOMPARE(model.data(model.index(1), MessageModel::StatusRole).toString(), QString("sent"));

        QCOMPARE(model.oldestMessageId("t"), QString("5002"));
        QCOMPARE(model.latestMessageId("t"), QString("5002"));
    }

    void testSameBatchCliMsgIdDuplicatesInOpenThread() {
        MessageModel model;
        model.loadConversation("t");
        MessageItem first; first.id = "100"; first.cliMsgId = "1700000000100"; first.senderId = "u1"; first.ts = 1;
        model.mergeMessages("t", {first});
        QCOMPARE(model.rowCount(), 1);

        MessageItem phoneCopy; phoneCopy.id = "1700000000200"; phoneCopy.cliMsgId = "1700000000200";
        phoneCopy.senderId = "u1"; phoneCopy.text = "fixture"; phoneCopy.ts = 2;
        MessageItem serverCopy = phoneCopy; serverCopy.id = "9200";
        model.mergeMessages("t", {phoneCopy, serverCopy});
        QCOMPARE(model.rowCount(), 2);
        QVERIFY(model.contains("t", "9200"));
        QVERIFY(!model.contains("t", "1700000000200"));
    }

    void testLateMessagesSlotInWithoutAReset() {
        const QString conv = QStringLiteral("u-slot");
        const auto make = [&](int minute, bool mine = false) {
            MessageItem m;
            m.id = QString::number(60000 + minute);
            m.cliMsgId = m.id;
            m.setMessageType(MessageType::Text);
            m.text = QStringLiteral("fixture");
            m.isMine = mine;
            m.senderId = mine ? QStringLiteral("0") : conv;
            m.ts = 1700000000000 + qint64(minute) * 60000;
            return m;
        };
        const auto fill = [&](MessageModel& model, int step) {
            QVector<MessageItem> rows;
            for (int i = 100; i < 200; i += step) rows.append(make(i, i == 150));
            model.loadConversation(conv);
            model.mergeMessages(conv, rows);
        };
        MessageModel model;
        fill(model, 10);
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        QSignalSpy inserts(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy older(&model, &MessageModel::olderPrepended);
        QSignalSpy incoming(&model, &MessageModel::incomingAppended);
        model.mergeMessages(conv, {make(205), make(155, true), make(90), make(91), make(123), make(124), make(160)});
        QCOMPARE(resets.count(), 0);
        QCOMPARE(inserts.count(), 4);
        QCOMPARE(older.count(), 1);
        QCOMPARE(older.at(0).at(0).toInt(), 2);
        QCOMPARE(incoming.count(), 1);
        QStringList ids;
        for (int row = 0; row < model.rowCount(); ++row) {
            ids << model.messageIdAt(row);
            QCOMPARE(model.rowOfMessage(ids.last()), row);
        }
        QStringList sorted = ids;
        std::sort(sorted.begin(), sorted.end());
        QCOMPARE(ids, sorted);
        QCOMPARE(ids.size(), 16);

        MessageModel dense;
        fill(dense, 2);
        QSignalSpy denseResets(&dense, &QAbstractItemModel::modelReset);
        QVector<MessageItem> between;
        for (int i = 101; i < 199; i += 2) between.append(make(i));
        dense.mergeMessages(conv, between);
        QCOMPARE(denseResets.count(), 1);
        QCOMPARE(dense.rowCount(), 99);
    }

    void testLocalEchoRowFindsTheCopyToReplace() {
        const auto make = [](const QString& id, const QString& type, qint64 ts, const QString& account = QString()) {
            MessageItem m;
            m.id = id;
            m.setMessageType(type);
            m.ts = ts;
            m.isMine = true;
            if (!account.isEmpty()) m.insertExtra(QStringLiteral("accountNumber"), account);
            return m;
        };
        const qint64 t0 = 1700000000000;
        const QVector<MessageItem> stored{make("local-call-1", "call", t0 - 200000), make("local-bank-1", "bankcard", t0 - 1000, "111"),
                                          make("local-bank-2", "bankcard", t0 + 5000, "222")};
        const QVector<MessageItem> added{make("gcall-start-1", "call", t0)};
        const MergeRows rows(stored, added);
        QCOMPARE(rows.count(), 4);
        QCOMPARE(rows.at(3).id, QStringLiteral("gcall-start-1"));

        QCOMPARE(localEchoRow(rows, make("9001", "call", t0 + 120000)), 3);
        QCOMPARE(localEchoRow(rows, make("9001", "call", t0 + 120001)), -1);
        QCOMPARE(localEchoRow(rows, make("gcall-9", "call", t0)), -1);
        QCOMPARE(localEchoRow(rows, make("local-call-9", "call", t0)), -1);
        QCOMPARE(localEchoRow(rows, make("9002", "bankcard", t0, "222")), 2);
        QCOMPARE(localEchoRow(rows, make("9002", "bankcard", t0)), 1);
        MessageItem spelled = make("9003", "text", t0);
        spelled.text = QStringLiteral("ACB 222");
        QCOMPARE(localEchoRow(rows, spelled), 2);
        spelled.isMine = false;
        QCOMPARE(localEchoRow(rows, spelled), -1);
        QCOMPARE(localEchoRow(rows, make("9004", "bankcard", t0 + 400000)), -1);
    }

    void testMergedMessageKeepsWhatIsKnown() {
        MessageItem known;
        known.id = "local-1";
        known.text = "fixture";
        known.setStatus(MessageStatus::Seen);
        known.reaction = "x";
        known.ts = 10;
        known.tsOrigin = TsOrigin::Server;
        known.setSeenUids({"u1", "u2"});
        known.setMentions({{"u1", 0, 3}});
        known.setExtra({{"animatedUrl", "https://fixture.invalid/a.gif"}, {"styles", QVariantList{1}}});
        MessageItem fresh;
        fresh.id = "9001";
        fresh.text = "fixture";
        fresh.setStatus(MessageStatus::Sent);
        fresh.ts = 5;
        fresh.setSeenUids({"u2", "u3"});

        MessageItem merged = mergedMessage(known, fresh);
        QCOMPARE(merged.id, QStringLiteral("9001"));
        QCOMPARE(merged.status(), QStringLiteral("seen"));
        QCOMPARE(merged.reaction, QStringLiteral("x"));
        QCOMPARE(merged.ts, 10);
        QCOMPARE(merged.seenUids(), (QStringList{"u2", "u3", "u1"}));
        QCOMPARE(merged.mentions(), known.mentions());
        QCOMPARE(merged.extra().value("animatedUrl"), known.extra().value("animatedUrl"));

        fresh.setStatus(MessageStatus::None);
        QCOMPARE(mergedMessage(known, fresh).status(), QStringLiteral("sent"));
        known.id = "9001";
        QCOMPARE(mergedMessage(known, fresh).status(), QStringLiteral("seen"));
        fresh.text = "changed";
        merged = mergedMessage(known, fresh);
        QVERIFY(merged.mentions().isEmpty());
        known.isRecalled = true;
        merged = mergedMessage(known, fresh);
        QVERIFY(merged.isRecalled);
        QCOMPARE(merged.text, QStringLiteral("fixture"));
    }

    void testMergeOrderHelpers() {
        const auto row = [](const QString& id, qint64 ts) {
            MessageItem m;
            m.id = id;
            m.ts = ts;
            return m;
        };
        const QVector<MessageItem> rows{row("a", 1), row("b", 2)};
        QVERIFY(continuesInOrder(rows, {row("c", 2), row("d", 3)}));
        QVERIFY(!continuesInOrder(rows, {row("c", 1)}));
        QVERIFY(!continuesInOrder(rows, {row("c", 4), row("d", 3)}));
        QVERIFY(continuesInOrder({}, {row("c", 1)}));
        QVERIFY(sameIdsFrom(rows, {row("a", 1), row("b", 2), row("c", 3)}, 0));
        QVERIFY(sameIdsFrom(rows, {row("z", 0), row("a", 1), row("b", 2)}, 1));
        QVERIFY(!sameIdsFrom(rows, {row("a", 1), row("z", 1), row("b", 2)}, 0));
    }

    void testBankCardLocalEchoIsConfirmedNotDuplicated() {
        MessageModel model;
        model.loadConversation("c-bank");
        MessageItem local;
        local.id = "local-bank-1";
        local.cliMsgId = "9001";
        local.ts = 1700000000000;
        local.isMine = true;
        local.senderId = "u-me";
        local.setStatus(MessageStatus::Sending);
        local.setMessageType(MessageType::Bankcard);
        local.text = "ACB · 19176667";
        local.setExtra({{"accountNumber", "19176667"}});
        model.mergeMessages("c-bank", {local});
        QCOMPARE(model.rowCount(), 1);

        model.confirmMessage("c-bank", "local-bank-1", "srv-bank-9");
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), MessageModel::IdRole).toString(), QStringLiteral("srv-bank-9"));

        MessageItem echo;
        echo.id = "srv-bank-9";
        echo.cliMsgId = "9001";
        echo.ts = 1700000000000;
        echo.isMine = true;
        echo.senderId = "u-me";
        echo.setMessageType(MessageType::Bankcard);
        echo.text = "ACB 19176667";
        echo.setExtra({{"accountNumber", "19176667"}});
        model.mergeMessages("c-bank", {echo});
        QCOMPARE(model.rowCount(), 1);
    }

    void testBankCardEchoWithoutAccountMergesWithLocal() {
        MessageModel model;
        model.loadConversation("c-bank-echo");
        MessageItem local;
        local.id = "local-bank-2";
        local.cliMsgId = "9101";
        local.ts = 1700000000000;
        local.isMine = true;
        local.senderId = "u-me";
        local.setStatus(MessageStatus::Sending);
        local.setMessageType(MessageType::Bankcard);
        local.text = "ACB · 19176667";
        local.setExtra({{"accountNumber", "19176667"}, {"bankName", "ACB"}, {"binBank", 970416}, {"accountHolder", "FIXTURE HOLDER"}});
        model.mergeMessages("c-bank-echo", {local});

        MessageItem echo;
        echo.id = "srv-bank-echo";
        echo.cliMsgId = "7777";
        echo.ts = 1700000002000;
        echo.isMine = true;
        echo.senderId = "u-me";
        echo.setMessageType(MessageType::Bankcard);
        echo.text = "Thông tin chuyển khoản";
        echo.setExtra({{"desc", "Open Zalo on your phone"}});
        model.mergeMessages("c-bank-echo", {echo});
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), MessageModel::IdRole).toString(), QStringLiteral("srv-bank-echo"));
        QCOMPARE(model.data(model.index(0), MessageModel::ExtraRole).toMap().value("accountNumber").toString(), QStringLiteral("19176667"));
    }

    void testResyncDedupesByCliMsgId() {
        MessageModel model;
        model.loadConversation("t");
        MessageItem synced; synced.id = "1700000000009"; synced.cliMsgId = "1700000000009"; synced.text = "x";
        synced.ts = 5; synced.isMine = true;
        model.mergeMessages("t", {synced});
        MessageItem server = synced; server.id = "9001";
        model.mergeMessages("t", {server});
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(model.contains("t", "9001"));
    }

    void testLinkDetectionCoversBareDomainsAndStyles() {
        const auto links = MessageModel::findLinks(QStringLiteral("xem vt.example.com/abc, fb.watch/x1 va https://a.example.vn/p?q=1."));
        QCOMPARE(links.size(), 3);
        QCOMPARE(links.at(0).href, QStringLiteral("https://vt.example.com/abc"));
        QCOMPARE(links.at(1).href, QStringLiteral("https://fb.watch/x1"));
        QCOMPARE(links.at(2).href, QStringLiteral("https://a.example.vn/p?q=1"));
        QVERIFY(MessageModel::findLinks(QStringLiteral("fixture@example.com")).isEmpty());
        QVERIFY(MessageModel::findLinks(QStringLiteral("ver 1.2.3 and file.txt")).isEmpty());
        QVERIFY(MessageModel::findLinks(QStringLiteral("example.community")).isEmpty());
        QCOMPARE(MessageModel::linkifyPlain(QStringLiteral("a <b> example.com")),
                 QStringLiteral("a &lt;b&gt; <a href=\"https://example.com\">example.com</a>"));

        const QString text = QStringLiteral("go https://example.com/long/path now");
        const QVariantList styles{QVariantMap{{"start", 12}, {"len", 6}, {"st", "b"}}};
        const QString html = MessageModel::styledHtml(text, {}, styles);
        QCOMPARE(html.count(QStringLiteral("href=\"https://example.com/long/path\"")), 3);
        QVERIFY(!html.contains(QStringLiteral("href=\"https://example.com/lo\"")));
    }

    void testEmoticonShortcodes() {
        QVERIFY(MessageModel::linkify(QStringLiteral("hay :v")).contains(QStringLiteral("width=\"19\" height=\"19\"")));
        QVERIFY(MessageModel::linkify(QStringLiteral("hay :V")).contains(QStringLiteral("image://icon/pacman/19")));
        QVERIFY(MessageModel::linkify(QStringLiteral("peace :v:")).contains(QString::fromUtf8("✌️")));
        QVERIFY(MessageModel::linkify(QStringLiteral("haha :>")).contains(QString::fromUtf8("🤣")));
        QVERIFY(MessageModel::linkify(QStringLiteral("gui /-loveu")).contains(QString::fromUtf8("🤟")));
        QVERIFY(MessageModel::linkify(QStringLiteral("ngau 8-) va b-)")).contains(QString::fromUtf8("😎")));
        QVERIFY(MessageModel::linkify(QStringLiteral("ngau 8-) va b-)")).contains(QString::fromUtf8("😀")));
        QVERIFY(MessageModel::linkify(QStringLiteral("dep :b")).contains(QString::fromUtf8("😍")));
        QVERIFY(MessageModel::linkify(QStringLiteral("tuc :-h")).contains(QString::fromUtf8("😡")));
        QVERIFY(MessageModel::linkify(QStringLiteral("vo tay :handclap")).contains(QStringLiteral("image://icon/clapping/19")));
        QVERIFY(MessageModel::linkify(QStringLiteral("tang /-rose va /-coffee")).contains(QString::fromUtf8("🌹")));
        QVERIFY(MessageModel::linkify(QStringLiteral("tang /-rose va /-coffee")).contains(QString::fromUtf8("☕")));
        QVERIFY(MessageModel::linkify(QStringLiteral("ok /-strong")).contains(QString::fromUtf8("👍")));
        QVERIFY(MessageModel::linkify(QStringLiteral("cam on /-thanks _()_")).contains(QString::fromUtf8("🙏")));
        QVERIFY(MessageModel::linkify(QStringLiteral("12:30")).contains(QStringLiteral("12:30")));
        QVERIFY(MessageModel::linkify(QStringLiteral("https://a.b:8080/v")).contains(QStringLiteral("8080/v")));
        for (const char* typed : {":)))", ":))))", "=))", "=)))", ":-)", ":-(", ":-D", ":-d", ":-P", ":-p", ":-/", ":/", ";)", "<3", "/--|", "$ -)"}) {
            const QString code = QString::fromLatin1(typed);
            QCOMPARE(MessageModel::linkify(code), code.toHtmlEscaped());
            QCOMPARE(MessageModel::jumboEmojiSizeFor(code), 0);
        }
        QVERIFY(!MessageModel::linkify(QStringLiteral("(:))")).contains(QStringLiteral("image://icon/cool-laugh")));
        QVERIFY(!MessageModel::linkify(QStringLiteral(":))!")).contains(QStringLiteral("image://icon/cool-laugh")));
        QVERIFY(MessageModel::linkify(QStringLiteral("hi :)) ok")).contains(QStringLiteral("image://icon/cool-laugh/19")));
        QVERIFY(MessageModel::linkify(QStringLiteral("hi :+ ok")).contains(QStringLiteral("image://icon/bandit/19")));
        QVERIFY(MessageModel::linkify(QStringLiteral("hi --b ok")).contains(QString::fromUtf8("😓")));
        QVERIFY(MessageModel::linkify(QStringLiteral("hi :-| ok")).contains(QStringLiteral("image://icon/embarrassed/19")));
        QVERIFY(MessageModel::linkify(QStringLiteral("hi :-BYE /-HEART")).contains(QStringLiteral("image://icon/bye/19")));
        QVERIFY(MessageModel::linkify(QStringLiteral("hi :-BYE /-HEART")).contains(QString::fromUtf8("❤️")));
        QVERIFY(MessageModel::linkify(QStringLiteral("hi :-BYEBYE")).contains(QStringLiteral(":-BYEBYE")));
        {
            const auto store = std::make_shared<QStringList>();
            EmojiCatalog catalog(EmojiCatalog::RecentStore{[store]() { return *store; },
                                                            [store](const QStringList& list) { *store = list; }});
            const QVector<EmojiCell> zaloCells = emojiCells(catalog, QStringLiteral("Zalo Emoji"));
            QVERIFY(!zaloCells.isEmpty());
            for (const EmojiCell& cell : zaloCells)
                QVERIFY2(MessageModel::jumboEmojiSizeFor(cell.insert) == 44, qPrintable(cell.insert));
        }
        QCOMPARE(MessageModel::jumboEmojiSizeFor(QStringLiteral(":))")), 44);
        QCOMPARE(MessageModel::jumboEmojiSizeFor(QStringLiteral(":)) :v")), 36);

        const QString mixed = MessageModel::linkify(
            QStringLiteral("Xin chao 123 😄 ❤️ 👍🏽 🇻🇳 👨‍👩‍👧‍👦 1️⃣ 12:30"));
        QVERIFY(mixed.contains(QStringLiteral("<span style=\"font-size:19px;\">😄</span>")));
        QVERIFY(mixed.contains(QStringLiteral("<span style=\"font-size:19px;\">❤️</span>")));
        QVERIFY(mixed.contains(QStringLiteral("<span style=\"font-size:19px;\">👍🏽</span>")));
        QVERIFY(mixed.contains(QStringLiteral("<span style=\"font-size:19px;\">🇻🇳</span>")));
        QVERIFY(mixed.contains(QStringLiteral("<span style=\"font-size:19px;\">👨‍👩‍👧‍👦</span>")));
        QVERIFY(mixed.contains(QStringLiteral("<span style=\"font-size:19px;\">1️⃣</span>")));
        QVERIFY(!MessageModel::linkify(QStringLiteral("Xin chào 123 12:30")).contains(QStringLiteral("font-size:")));

        const QString smallStyled = MessageModel::styledHtml(
            QStringLiteral("hi 😄 :v"), {},
            QVariantList{QVariantMap{{"start", 0}, {"len", 8}, {"st", "f_13"}}});
        QVERIFY(smallStyled.contains(QStringLiteral("<span style=\"font-size:16px;\">😄</span>")));
        QVERIFY(smallStyled.contains(QStringLiteral("image://icon/pacman/16")));
        QVERIFY(smallStyled.contains(QStringLiteral("width=\"16\" height=\"16\"")));

        const QString normalStyled = MessageModel::styledHtml(
            QStringLiteral("hi 😄 :v"), {},
            QVariantList{QVariantMap{{"start", 0}, {"len", 8}, {"st", "b"}}});
        QVERIFY(normalStyled.contains(QStringLiteral("<span style=\"font-size:19px;\">😄</span>")));
        QVERIFY(normalStyled.contains(QStringLiteral("image://icon/pacman/19")));
        QVERIFY(normalStyled.contains(QStringLiteral("width=\"19\" height=\"19\"")));

        const QString largeStyled = MessageModel::styledHtml(
            QStringLiteral("hi 😄 :v"), {},
            QVariantList{QVariantMap{{"start", 0}, {"len", 8}, {"st", "f_18"}}});
        QVERIFY(largeStyled.contains(QStringLiteral("<span style=\"font-size:23px;\">😄</span>")));
        QVERIFY(largeStyled.contains(QStringLiteral("image://icon/pacman/23")));
        QVERIFY(largeStyled.contains(QStringLiteral("width=\"23\" height=\"23\"")));

        const QString giantStyled = MessageModel::styledHtml(
            QStringLiteral("hi 😄 :v"), {},
            QVariantList{QVariantMap{{"start", 0}, {"len", 8}, {"st", "f_20"}}});
        QVERIFY(giantStyled.contains(QStringLiteral("<span style=\"font-size:24px;\">")));
        QVERIFY(giantStyled.contains(QStringLiteral("<span style=\"font-size:30px;\">😄</span>")));
        QVERIFY(giantStyled.contains(QStringLiteral("image://icon/pacman/30")));
        QVERIFY(giantStyled.contains(QStringLiteral("width=\"30\" height=\"30\"")));

        QCOMPARE(MessageModel::jumboEmojiSizeFor(QStringLiteral("😄")), 44);
        QCOMPARE(MessageModel::jumboEmojiSizeFor(QStringLiteral(":v")), 44);
        QCOMPARE(MessageModel::jumboEmojiSizeFor(QStringLiteral(" 😄 :v ")), 36);
        QCOMPARE(MessageModel::jumboEmojiSizeFor(QStringLiteral("😄 ❤️ :v")), 32);
        QCOMPARE(MessageModel::jumboEmojiSizeFor(QStringLiteral("👨‍👩‍👧‍👦 🇻🇳 👍🏽")), 32);
        QCOMPARE(MessageModel::jumboEmojiSizeFor(QStringLiteral("😄 ❤️ 👍 :v")), 0);
        QCOMPARE(MessageModel::jumboEmojiSizeFor(QStringLiteral("hi :v")), 0);
        QCOMPARE(MessageModel::jumboEmojiSizeFor(QStringLiteral("123")), 0);

        MessageModel jm;
        jm.loadConversation(QStringLiteral("c-jumbo"));
        MessageItem j1; j1.id = QStringLiteral("j1"); j1.ts = 1; j1.text = QStringLiteral(":v");
        MessageItem j2; j2.id = QStringLiteral("j2"); j2.ts = 2; j2.text = QStringLiteral("😄 ❤️");
        MessageItem j3; j3.id = QStringLiteral("j3"); j3.ts = 3; j3.text = QStringLiteral("😄 ❤️ :v");
        MessageItem jQuoted; jQuoted.id = QStringLiteral("jq"); jQuoted.ts = 4; jQuoted.text = QStringLiteral("😄"); jQuoted.setQuoteText(QStringLiteral("ref"));
        MessageItem jMent; jMent.id = QStringLiteral("jm"); jMent.ts = 5; jMent.text = QStringLiteral("😄");
        jMent.mutableMentions().append({QStringLiteral("u1"), 0, 1});
        MessageItem jStyled; jStyled.id = QStringLiteral("js"); jStyled.ts = 6; jStyled.text = QStringLiteral("😄");
        jStyled.insertExtra(QStringLiteral("styles"), QVariantList{QVariantMap{{"start", 0}, {"len", 2}, {"st", "b"}}});
        jm.mergeMessages(QStringLiteral("c-jumbo"), {j1, j2, j3, jQuoted, jMent, jStyled});

        QCOMPARE(jm.data(jm.index(0), MessageModel::JumboEmojiSizeRole).toInt(), 44);
        QVERIFY(jm.data(jm.index(0), MessageModel::RichTextRole).toString().contains(QStringLiteral("image://icon/pacman/44")));
        QVERIFY(jm.data(jm.index(0), MessageModel::RichTextRole).toString().contains(QStringLiteral("width=\"44\" height=\"44\"")));
        QCOMPARE(jm.data(jm.index(1), MessageModel::JumboEmojiSizeRole).toInt(), 36);
        QVERIFY(jm.data(jm.index(1), MessageModel::RichTextRole).toString().contains(QStringLiteral("font-size:36px;")));
        QCOMPARE(jm.data(jm.index(2), MessageModel::JumboEmojiSizeRole).toInt(), 32);
        QVERIFY(jm.data(jm.index(2), MessageModel::RichTextRole).toString().contains(QStringLiteral("image://icon/pacman/32")));
        QVERIFY(jm.data(jm.index(2), MessageModel::RichTextRole).toString().contains(QStringLiteral("width=\"32\" height=\"32\"")));
        QCOMPARE(jm.data(jm.index(3), MessageModel::JumboEmojiSizeRole).toInt(), 0);
        QCOMPARE(jm.data(jm.index(4), MessageModel::JumboEmojiSizeRole).toInt(), 0);
        QCOMPARE(jm.data(jm.index(5), MessageModel::JumboEmojiSizeRole).toInt(), 0);

        jm.markRecalled(QStringLiteral("c-jumbo"), QStringLiteral("j1"), QStringLiteral("Recalled"));
        QCOMPARE(jm.data(jm.index(0), MessageModel::JumboEmojiSizeRole).toInt(), 0);

        const QString scaledLink = MessageModel::linkify(QStringLiteral("hi 😄 :v"), 1.25);
        QVERIFY(scaledLink.contains(QStringLiteral("<span style=\"font-size:24px;\">😄</span>")));
        QVERIFY(scaledLink.contains(QStringLiteral("image://icon/pacman/24")));
        QVERIFY(scaledLink.contains(QStringLiteral("width=\"24\" height=\"24\"")));

        const QString scaledSmall = MessageModel::styledHtml(
            QStringLiteral("hi 😄 :v"), {},
            QVariantList{QVariantMap{{"start", 0}, {"len", 8}, {"st", "f_13"}}}, 1.25);
        QVERIFY(scaledSmall.contains(QStringLiteral("<span style=\"font-size:20px;\">😄</span>")));
        QVERIFY(scaledSmall.contains(QStringLiteral("image://icon/pacman/20")));

        QCOMPARE(MessageModel::jumboEmojiSizeFor(QStringLiteral("😄 ❤️ :v"), 0.94), 30);

        MessageModel scaledModel;
        scaledModel.loadConversation(QStringLiteral("c-scale"));
        MessageItem sj1; sj1.id = QStringLiteral("sj1"); sj1.ts = 1; sj1.text = QStringLiteral(":v");
        MessageItem sj2; sj2.id = QStringLiteral("sj2"); sj2.ts = 2; sj2.text = QStringLiteral("😄");
        scaledModel.mergeMessages(QStringLiteral("c-scale"), {sj1, sj2});
        QCOMPARE(scaledModel.data(scaledModel.index(0), MessageModel::JumboEmojiSizeRole).toInt(), 44);
        QCOMPARE(scaledModel.data(scaledModel.index(1), MessageModel::JumboEmojiSizeRole).toInt(), 44);
        QVERIFY(scaledModel.data(scaledModel.index(0), MessageModel::RichTextRole).toString().contains(QStringLiteral("image://icon/pacman/44")));

        QSignalSpy scaleSpy(&scaledModel, &QAbstractItemModel::dataChanged);
        scaledModel.setUiScale(1.25);
        QCOMPARE(scaleSpy.count(), 1);
        const QList<int> roles = scaleSpy.first().at(2).value<QList<int>>();
        QVERIFY(roles.contains(MessageModel::RichTextRole));
        QVERIFY(roles.contains(MessageModel::JumboEmojiSizeRole));
        QCOMPARE(scaledModel.data(scaledModel.index(1), MessageModel::JumboEmojiSizeRole).toInt(), 55);
        QVERIFY(scaledModel.data(scaledModel.index(0), MessageModel::RichTextRole).toString().contains(QStringLiteral("image://icon/pacman/55")));
        QVERIFY(scaledModel.data(scaledModel.index(0), MessageModel::RichTextRole).toString().contains(QStringLiteral("width=\"55\" height=\"55\"")));

        scaledModel.setUiScale(1.0);
        QCOMPARE(scaledModel.data(scaledModel.index(1), MessageModel::JumboEmojiSizeRole).toInt(), 44);
        QVERIFY(scaledModel.data(scaledModel.index(0), MessageModel::RichTextRole).toString().contains(QStringLiteral("image://icon/pacman/44")));
    }

    void testSharedOriginReachesExtraAndSurvivesConfirm() {
        MessageModel model;
        model.loadConversation("c-share");
        MessageItem local;
        local.id = "local-share-1";
        local.cliMsgId = "7001";
        local.ts = 1700000000000;
        local.isMine = true;
        local.senderId = "u-me";
        local.setStatus(MessageStatus::Sending);
        local.setMessageType(MessageType::Text);
        local.text = "hello";
        model.mergeMessages("c-share", {local});
        const QVariantMap origin{{"sharedConvId", "c-src"}, {"sharedMsgId", "m-src"}, {"sharedName", "Me"}};
        model.setSharedOrigin("srv-share-1", origin);
        model.confirmMessage("c-share", "local-share-1", "srv-share-1");
        QCOMPARE(model.rowCount(), 1);
        const QVariantMap extra = model.data(model.index(0), MessageModel::ExtraRole).toMap();
        QCOMPARE(extra.value("sharedMsgId").toString(), QStringLiteral("m-src"));
        QCOMPARE(extra.value("sharedConvId").toString(), QStringLiteral("c-src"));
        model.setSharedOrigin("srv-share-1", {});
        QVERIFY(!model.data(model.index(0), MessageModel::ExtraRole).toMap().contains("sharedMsgId"));
    }

    void testSpecialConversationMessagesKeepCopyForwardAndMenu() {
        MessageItem link;
        link.id = "srv-link";
        link.setMessageType(MessageType::Link);
        link.setExtra({{"template", true}});
        const int linkActions = MessageModel::actionsFor(link);
        QVERIFY(linkActions & MessageModel::ActionCopy);
        QVERIFY(linkActions & MessageModel::ActionForward);
        QVERIFY(linkActions & MessageModel::ActionMenu);
        QVERIFY(!(linkActions & MessageModel::ActionReact));

        MessageItem bank;
        bank.id = "srv-bank";
        bank.setMessageType(MessageType::Bankcard);
        QVERIFY(MessageModel::actionsFor(bank) & MessageModel::ActionForward);

        MessageItem card;
        card.id = "srv-card";
        card.setMessageType(MessageType::Card);
        QVERIFY(MessageModel::actionsFor(card) & MessageModel::ActionForward);

        MessageItem sticker;
        sticker.id = "srv-sticker";
        sticker.setMessageType(MessageType::Sticker);
        QVERIFY(!(MessageModel::actionsFor(sticker) & MessageModel::ActionForward));
        sticker.setExtra({{"sticker", QVariantMap{{"id", 42}, {"cateId", 7}, {"type", 1}}}});
        QVERIFY(MessageModel::actionsFor(sticker) & MessageModel::ActionForward);

        MessageItem echo = sticker;
        echo.id = "local-1-1";
        QVERIFY(!(MessageModel::actionsFor(echo) & MessageModel::ActionForward));
    }

    void testOfficialAndStrangerConversationClassification() {
        ConversationModel convs;
        convs.setFriendContext({QStringLiteral("f1")}, {QStringLiteral("oa1")}, QStringLiteral("me"), true);
        ConversationItem buddy; buddy.id = "f1"; buddy.name = QStringLiteral("Fixture Friend");
        ConversationItem oa; oa.id = "oa1"; oa.name = QStringLiteral("Fixture Shop");
        ConversationItem stranger; stranger.id = "s1"; stranger.name = QStringLiteral("Fixture Stranger");
        ConversationItem group; group.id = "g1"; group.name = QStringLiteral("Fixture Group"); group.isGroup = true;
        convs.setConversations({buddy, oa, stranger, group});
        QVERIFY(convs.isOfficialConversation(oa));
        QVERIFY(!convs.isOfficialConversation(stranger));
        QVERIFY(convs.isStrangerConversation(stranger));
        QVERIFY(!convs.isStrangerConversation(buddy));
        QVERIFY(!convs.isStrangerConversation(oa));
        QVERIFY(!convs.isStrangerConversation(group));
    }

    void testVariantRowModelExposesTypedRoles() {
        using Zalos::Core::Models::VariantRowModel;
        VariantRowModel model;
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        model.setRows({
            QVariantMap{{"id", 7}, {"title", "Alpha"}, {"startTime", 1.5}, {"done", true}},
            QVariantMap{{"id", 8}, {"title", QVariant()}, {"done", false}},
        });
        QCOMPARE(resets.count(), 1);
        QCOMPARE(model.count(), 2);
        const QHash<int, QByteArray> names = model.roleNames();
        QCOMPARE(names.size(), 4);
        int titleRole = -1;
        int startRole = -1;
        for (auto it = names.cbegin(); it != names.cend(); ++it) {
            if (it.value() == "title") titleRole = it.key();
            if (it.value() == "startTime") startRole = it.key();
        }
        QVERIFY(titleRole >= 0 && startRole >= 0);
        QCOMPARE(model.data(model.index(0, 0), titleRole).toString(), QStringLiteral("Alpha"));
        QCOMPARE(model.data(model.index(1, 0), titleRole).toString(), QString());
        QCOMPARE(model.data(model.index(1, 0), startRole).toDouble(), 0.0);
        QVERIFY(model.data(model.index(1, 0), titleRole).typeId() == QMetaType::QString);
    }

    void testMessageExtraCardPropertiesReadSource() {
        using Zalos::Core::Views::MessageExtraView;
        MessageExtraView view;
        view.setSource(QVariantMap{{"missed", true}, {"duration", "3:00"}, {"hasCoords", true}, {"lat", 10.5},
                                   {"binBank", 970436}, {"accountNumber", "0123"}, {"official", false}, {"durationMs", 4500}});
        QVERIFY(view.callMissed());
        QVERIFY(!view.callVideo());
        QCOMPARE(view.callDuration(), QStringLiteral("3:00"));
        QCOMPARE(view.bankBin(), 970436);
        QCOMPARE(view.bankAccount(), QStringLiteral("0123"));
        QCOMPARE(view.lat(), 10.5);
        QCOMPARE(view.lng(), 0.0);
        QCOMPARE(view.voiceDurationMs(), 4500.0);
        QVERIFY(!view.contactOfficial());
        view.setSource(QVariant());
        QVERIFY(!view.callMissed());
        QCOMPARE(view.callDuration(), QString());
    }

    void testGifCommandMatchesOnlyAtMessageStart() {
        Zalos::Core::Views::ChatSuggestView view;
        QVERIFY(view.gifMatch("@gif"));
        QVERIFY(view.gifMatch("@GIF cat"));
        QCOMPARE(view.gifQuery("@gif  happy   cat "), QStringLiteral("happy cat"));
        QCOMPARE(view.gifQuery("@gif"), QString());
        QVERIFY(!view.gifMatch("@gifts"));
        QVERIFY(!view.gifMatch("hi @gif cat"));
        QVERIFY(!view.gifMatch("@gif cat\nmore"));
    }

    void testGroupSeenRecording() {
        MessageModel model;
        model.loadConversation("g-1");
        MessageItem m;
        m.id = "msg-101";
        m.text = "Hello group";
        m.ts = 1000;
        m.isMine = true;
        m.setStatus(MessageStatus::Sent);
        model.mergeMessages("g-1", {m});

        QCOMPARE(model.data(model.index(0), MessageModel::SeenUidsRole).toStringList().size(), 0);
        QCOMPARE(model.data(model.index(0), MessageModel::StatusRole).toString(), QString("sent"));

        model.recordGroupSeen("g-1", "msg-101", "user-2");
        model.recordGroupSeen("g-1", "msg-101", "user-3");
        model.recordGroupSeen("g-1", "msg-101", "user-2");

        const QStringList seen = model.data(model.index(0), MessageModel::SeenUidsRole).toStringList();
        QCOMPARE(seen.size(), 2);
        QCOMPARE(seen.at(0), QString("user-2"));
        QCOMPARE(seen.at(1), QString("user-3"));
        QCOMPARE(model.data(model.index(0), MessageModel::StatusRole).toString(), QString("seen"));
    }

    void testReadPointsAndConversationActions() {
        MessageModel msgs;
        MessageItem mine; mine.id = "100"; mine.isMine = true; mine.ts = 1;
        MessageItem in1; in1.id = "101"; in1.ts = 2;
        MessageItem in2; in2.id = "102"; in2.ts = 3;
        msgs.mergeMessages("t", {mine, in1, in2});
        QCOMPARE(msgs.countIncomingAfter("t", "100"), 2);
        QCOMPARE(msgs.countIncomingAfter("t", "101"), 1);
        QCOMPARE(msgs.countIncomingAfter("t", "102"), 0);

        ConversationModel convs;
        ConversationItem c; c.id = "t";
        convs.setConversations({c});
        convs.setUnreadCount("t", 2);
        QCOMPARE(convs.totalUnreadCount(), 2);
        convs.removeConversation("t");
        QCOMPARE(convs.rowCount(), 0);
        QCOMPARE(convs.totalUnreadCount(), 0);

        msgs.clearThread("t");
        QCOMPARE(msgs.threadSize("t"), 0);
    }

    void testAllUnreadMutedFollowsMuting() {
        ConversationModel convs;
        ConversationItem a; a.id = "a";
        ConversationItem b; b.id = "b";
        convs.setConversations({a, b});
        QVERIFY(!convs.allUnreadMuted());
        convs.setUnreadCount("a", 1);
        QVERIFY(!convs.allUnreadMuted());
        convs.setMuted("a", true);
        QVERIFY(convs.allUnreadMuted());
        convs.setUnreadCount("b", 1);
        QVERIFY(!convs.allUnreadMuted());
        convs.setMuted("b", true);
        QVERIFY(convs.allUnreadMuted());
        QVERIFY(convs.clearUnread("a"));
        QVERIFY(!convs.clearUnread("a"));
        QVERIFY(convs.clearUnread("b"));
        QVERIFY(!convs.allUnreadMuted());
    }

    void testQuoteRoles() {
        MessageModel model;
        model.loadConversation("t");
        MessageItem m; m.id = "1"; m.text = "reply"; m.setQuoteMsgId("0"); m.setQuoteSender("Fixture"); m.setQuoteText("orig");
        model.mergeMessages("t", {m});
        QCOMPARE(model.data(model.index(0), MessageModel::QuoteTextRole).toString(), QString("orig"));
        QCOMPARE(model.data(model.index(0), MessageModel::QuoteSenderRole).toString(), QString("Fixture"));
    }

    void testMessageActionsFollowMessageType() {
        constexpr int React = MessageModel::ActionReact;
        constexpr int Reply = MessageModel::ActionReply;
        constexpr int Forward = MessageModel::ActionForward;
        constexpr int Copy = MessageModel::ActionCopy;
        constexpr int Menu = MessageModel::ActionMenu;
        auto actions = [](const QString& type, const QString& id = QStringLiteral("1"), const QVariantMap& extra = {}) {
            MessageItem m;
            m.id = id;
            m.setMessageType(type);
            m.setExtra(extra);
            return MessageModel::actionsFor(m);
        };
        QCOMPARE(actions("text"), React | Reply | Forward | Copy | Menu);
        QCOMPARE(actions("image"), React | Reply | Forward | Copy | Menu);
        QCOMPARE(actions("video"), React | Reply | Forward | Copy | Menu);
        QCOMPARE(actions("file"), React | Reply | Forward | Menu);
        QCOMPARE(actions("link"), React | Reply | Forward | Copy | Menu);
        QCOMPARE(actions("location"), Reply | Forward | Menu);
        QCOMPARE(actions("sticker"), Reply | Menu);
        QCOMPARE(actions("voice"), Reply | Menu);
        QCOMPARE(actions("card"), Reply | Forward | Menu);
        QCOMPARE(actions("bankcard"), int(Forward | Menu));
        for (const char* none : {"system", "ecard", "poll", "unknown"})
            QCOMPARE(actions(QString::fromLatin1(none)), 0);
        QCOMPARE(actions("call"), int(Menu));
        QCOMPARE(actions("call", "local-call-1"), int(Menu));
        QCOMPARE(actions("link", "1", {{"template", true}}), Forward | Copy | Menu);
        QCOMPARE(actions("text", "local-1-1"), Copy | Menu);
        QCOMPARE(actions("sticker", "local-1-1"), int(Menu));
        QCOMPARE(actions("text", QString()), Copy | Menu);
        QCOMPARE(actions("image", "1700000000000_u1_u2"), Copy | Menu);
        QVERIFY(!MessageModel::isServerId("1700000000000_u1_u2"));
        QVERIFY(MessageModel::isServerId("1700000000000"));

        MessageModel model;
        model.loadConversation("t");
        MessageItem call; call.id = "c1"; call.setMessageType(MessageType::Call); call.text = "Fixture call";
        MessageItem text; text.id = "t1"; text.setMessageType(MessageType::Text); text.text = "hello";
        text.insertExtra(QStringLiteral("styles"), QVariantList{QVariantMap{{"start", 0}, {"len", 5}, {"st", "b"}}});
        model.mergeMessages("t", {call, text});
        const QModelIndex callIdx = model.index(model.rowOfMessage("c1"));
        const QModelIndex textIdx = model.index(model.rowOfMessage("t1"));
        QCOMPARE(model.data(callIdx, MessageModel::CanReactRole).toBool(), false);
        QCOMPARE(model.data(callIdx, MessageModel::HasMenuRole).toBool(), true);
        QCOMPARE(model.data(textIdx, MessageModel::CanReactRole).toBool(), true);
        QCOMPARE(model.data(textIdx, MessageModel::CanForwardRole).toBool(), true);
        QCOMPARE(model.getMessageById("c1").value("hasMenu").toBool(), true);
        QCOMPARE(model.getMessageById("t1").value("canReply").toBool(), true);
        QVERIFY(model.roleNames().values().contains("canReact"));

        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        model.markRecalled("t", "t1", "recalled");
        QCOMPARE(model.data(textIdx, MessageModel::CanReactRole).toBool(), false);
        QCOMPARE(model.data(textIdx, MessageModel::HasMenuRole).toBool(), false);
        bool reactRoleChanged = false;
        bool displayRoleChanged = false;
        bool extraRoleChanged = false;
        for (const QList<QVariant>& args : changed) {
            const QList<int> roles = args.at(2).value<QList<int>>();
            reactRoleChanged = reactRoleChanged || roles.contains(MessageModel::CanReactRole);
            displayRoleChanged = displayRoleChanged || roles.contains(MessageModel::DisplayTextRole);
            extraRoleChanged = extraRoleChanged || roles.contains(MessageModel::ExtraRole);
        }
        QVERIFY(reactRoleChanged);
        QVERIFY(displayRoleChanged);
        QVERIFY(extraRoleChanged);
        const QVariantMap extraAfter = model.data(textIdx, MessageModel::ExtraRole).toMap();
        QVERIFY(!extraAfter.contains(QStringLiteral("styles")));
        QCOMPARE(extraAfter.value(QStringLiteral("recall")).toString(), QStringLiteral("undo"));
    }

    void testReplyStepSkipsMessagesWithoutReply() {
        MessageModel model;
        model.loadConversation("r");
        auto item = [](const char* id, const char* type, qint64 ts) {
            MessageItem m;
            m.id = QString::fromLatin1(id);
            m.setMessageType(QString::fromLatin1(type));
            m.text = QStringLiteral("fixture");
            m.ts = ts;
            return m;
        };
        model.mergeMessages("r", {item("101", "text", 1000), item("102", "call", 2000), item("103", "sticker", 3000),
                                  item("local-1-1", "text", 4000), item("104", "system", 5000)});
        QCOMPARE(model.replyStep(QString(), -1), QStringLiteral("103"));
        QCOMPARE(model.replyStep(QStringLiteral("103"), -1), QStringLiteral("101"));
        QCOMPARE(model.replyStep(QStringLiteral("101"), -1), QString());
        QCOMPARE(model.replyStep(QStringLiteral("101"), 1), QStringLiteral("103"));
        QCOMPARE(model.replyStep(QStringLiteral("103"), 1), QString());
        QCOMPARE(model.replyStep(QString(), 1), QString());
        QCOMPARE(model.replyStep(QStringLiteral("missing"), -1), QStringLiteral("103"));
        QCOMPARE(model.replyStep(QStringLiteral("101"), 0), QString());
        model.markRecalled("r", "103", "recalled");
        QCOMPARE(model.replyStep(QString(), -1), QStringLiteral("101"));
    }

    void testEncryptedPayloadDetection() {
        using Zalos::Core::Models::isEncryptedPayload;
        QByteArray ratchet(48, '\x11');
        ratchet[0] = '\x00';
        ratchet[1] = '\x33';
        ratchet[2] = '\x0a';
        ratchet[3] = '\x21';
        QVERIFY(isEncryptedPayload(QString::fromLatin1(ratchet.toBase64())));
        QByteArray preKey(64, '\x22');
        preKey[0] = '\x01';
        preKey[1] = '\x33';
        preKey[2] = '\x08';
        QVERIFY(isEncryptedPayload(QString::fromLatin1(preKey.toBase64())));
        QByteArray shortPreKey(48, '\x22');
        shortPreKey[0] = '\x01';
        shortPreKey[1] = '\x33';
        shortPreKey[2] = '\x08';
        QVERIFY(!isEncryptedPayload(QString::fromLatin1(shortPreKey.toBase64())));
        QByteArray wrongVersion = ratchet;
        wrongVersion[0] = '\x04';
        QVERIFY(!isEncryptedPayload(QString::fromLatin1(wrongVersion.toBase64())));
        QVERIFY(!isEncryptedPayload(QStringLiteral("thấy khách than quá kk")));
        QVERIFY(!isEncryptedPayload(QStringLiteral("https://fixture.example/some/very/long/path/without/spaces")));
        QVERIFY(!isEncryptedPayload(QString(64, QLatin1Char('A'))));
        QVERIFY(!isEncryptedPayload(QString::fromLatin1(ratchet.toBase64()).replace(10, 1, QLatin1Char('='))));
        QVERIFY(!isEncryptedPayload(QString()));
    }

    void testDeadRolesStayUnexposed() {
        MessageModel model;
        const QList<QByteArray> names = model.roleNames().values();
        QVERIFY(!names.contains("isE2EE"));
        QVERIFY(!names.contains("canCopy"));
        model.loadConversation("t");
        MessageItem m; m.id = "1"; m.text = "fixture"; m.ts = 1;
        model.mergeMessages("t", {m});
        QCOMPARE(model.getMessageById("1").value("canCopy").toBool(), true);
    }

    void testServerCopyAfterConfirmMovesOwnMessageDown() {
        MessageModel model;
        const QString conv = QStringLiteral("t");
        const qint64 base = runBaseMs();
        model.loadConversation(conv);
        MessageItem local = ownLocal(QStringLiteral("701"), base);
        local.mutableMentions().append({QStringLiteral("u-peer"), 0, 3});
        local.insertExtra(QStringLiteral("styles"), QVariantList{QVariantMap{{"start", 0}, {"len", 3}, {"st", "b"}}});
        model.mergeMessages(conv, {peerMessage(QStringLiteral("101"), base)});
        model.mergeMessages(conv, {local});
        model.mergeMessages(conv, {peerMessage(QStringLiteral("102"), base + 2000)});
        QCOMPARE(threadIds(model, conv), QStringLiteral("101,local-701,102"));
        model.confirmMessage(conv, QStringLiteral("local-701"), QStringLiteral("201"));
        model.setStatus(conv, QStringLiteral("201"), QStringLiteral("seen"));
        model.setReaction(conv, QStringLiteral("201"), QStringLiteral("fixture-reaction"));

        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        QSignalSpy moves(&model, &QAbstractItemModel::rowsMoved);
        model.mergeMessages(conv, {ownServerCopy(QStringLiteral("201"), QStringLiteral("701"), base + 5000)});
        QCOMPARE(threadIds(model, conv), QStringLiteral("101,102,201"));
        QCOMPARE(resets.count(), 0);
        QCOMPARE(moves.count(), 1);
        QCOMPARE(model.rowOfMessage(QStringLiteral("201")), 2);
        const MessageItem settled = model.message(conv, QStringLiteral("201"));
        QCOMPARE(settled.ts, base + 5000);
        QCOMPARE(settled.timeStr, QStringLiteral("srv-201"));
        QCOMPARE(settled.status(), QStringLiteral("seen"));
        QCOMPARE(settled.reaction, QStringLiteral("fixture-reaction"));
        QCOMPARE(settled.mentions().size(), 1);
        QCOMPARE(settled.extra().value(QStringLiteral("styles")).toList().size(), 1);
        QVERIFY(model.data(model.index(2), MessageModel::ShowStatusRole).toBool());
        QVERIFY(!model.data(model.index(1), MessageModel::ShowStatusRole).toBool());
    }

    void testServerCopyAfterConfirmMovesOwnMessageUp() {
        MessageModel model;
        const QString conv = QStringLiteral("t");
        const qint64 base = runBaseMs();
        const qint64 day = 86400000;
        model.loadConversation(conv);
        model.mergeMessages(conv, {peerMessage(QStringLiteral("101"), base), peerMessage(QStringLiteral("102"), base + 10000)});
        model.setUnreadMarker(conv, 1);
        QCOMPARE(model.unreadMarkerRow(), 1);
        model.mergeMessages(conv, {ownLocal(QStringLiteral("701"), base + day)});
        model.mergeMessages(conv, {ownLocal(QStringLiteral("702"), base + day + 1)});
        QVERIFY(model.data(model.index(2), MessageModel::DateSeparatorRole).toBool());
        model.confirmMessage(conv, QStringLiteral("local-701"), QStringLiteral("201"));
        model.confirmMessage(conv, QStringLiteral("local-702"), QStringLiteral("202"));

        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        QSignalSpy moves(&model, &QAbstractItemModel::rowsMoved);
        model.mergeMessages(conv, {ownServerCopy(QStringLiteral("201"), QStringLiteral("701"), base + 5000)});
        QCOMPARE(threadIds(model, conv), QStringLiteral("101,201,102,202"));
        QCOMPARE(moves.count(), 1);
        QCOMPARE(model.unreadMarkerRow(), 2);
        QVERIFY(!model.data(model.index(1), MessageModel::DateSeparatorRole).toBool());
        QVERIFY(model.data(model.index(3), MessageModel::DateSeparatorRole).toBool());

        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        model.mergeMessages(conv, {ownServerCopy(QStringLiteral("202"), QStringLiteral("702"), base + 12000)});
        QCOMPARE(threadIds(model, conv), QStringLiteral("101,201,102,202"));
        QCOMPARE(moves.count(), 1);
        QCOMPARE(resets.count(), 0);
        QVERIFY(!model.data(model.index(3), MessageModel::DateSeparatorRole).toBool());
        QVERIFY(model.data(model.index(3), MessageModel::ShowStatusRole).toBool());
        bool separatorNotified = false;
        for (const QList<QVariant>& args : std::as_const(changed)) {
            if (args.at(1).toModelIndex().row() >= 3
                && args.at(2).value<QList<int>>().contains(int(MessageModel::DateSeparatorRole))) separatorNotified = true;
        }
        QVERIFY(separatorNotified);
    }

    void testServerCopyBeforeConfirmReordersOnce() {
        for (const qint64 offset : {qint64(-3000), qint64(5000)}) {
            MessageModel model;
            const QString conv = QStringLiteral("t");
            const qint64 base = runBaseMs();
            model.loadConversation(conv);
            model.mergeMessages(conv, {peerMessage(QStringLiteral("101"), base - 10000)});
            model.mergeMessages(conv, {peerMessage(QStringLiteral("102"), base)});
            model.mergeMessages(conv, {ownLocal(QStringLiteral("701"), base)});
            model.mergeMessages(conv, {peerMessage(QStringLiteral("103"), base + 2000)});
            model.mergeMessages(conv, {ownServerCopy(QStringLiteral("201"), QStringLiteral("701"), base + offset)});
            const QString expected = offset < 0 ? QStringLiteral("101,201,102,103") : QStringLiteral("101,102,103,201");
            QCOMPARE(threadIds(model, conv), expected);
            model.confirmMessage(conv, QStringLiteral("local-701"), QStringLiteral("201"));
            QCOMPARE(threadIds(model, conv), expected);
            QCOMPARE(model.message(conv, QStringLiteral("201")).ts, base + offset);
        }
    }

    void testServerCopyReordersInactiveThread() {
        const QString conv = QStringLiteral("c-idle");
        const qint64 base = runBaseMs();
        for (const bool confirmFirst : {true, false}) {
            MessageModel model;
            model.loadConversation(QStringLiteral("c-open"));
            model.mergeMessages(conv, {peerMessage(QStringLiteral("101"), base), ownLocal(QStringLiteral("701"), base),
                                       peerMessage(QStringLiteral("102"), base + 2000)});
            if (confirmFirst) model.confirmMessage(conv, QStringLiteral("local-701"), QStringLiteral("201"));
            model.mergeMessages(conv, {ownServerCopy(QStringLiteral("201"), QStringLiteral("701"), base + 5000)});
            if (!confirmFirst) model.confirmMessage(conv, QStringLiteral("local-701"), QStringLiteral("201"));
            QCOMPARE(threadIds(model, conv), QStringLiteral("101,102,201"));
            QCOMPARE(model.message(conv, QStringLiteral("201")).ts, base + 5000);
            model.loadConversation(conv);
            QCOMPARE(model.rowOfMessage(QStringLiteral("201")), 2);
        }
    }

    void testStoredCopyNeverOverridesServerTime() {
        const QString conv = QStringLiteral("t");
        const qint64 base = runBaseMs();
        MessageModel model;
        model.loadConversation(conv);
        model.mergeMessages(conv, {peerMessage(QStringLiteral("101"), base)});
        model.mergeMessages(conv, {ownLocal(QStringLiteral("701"), base)});
        model.mergeMessages(conv, {peerMessage(QStringLiteral("102"), base + 2000)});
        model.confirmMessage(conv, QStringLiteral("local-701"), QStringLiteral("201"));

        MessageItem stored = ownServerCopy(QStringLiteral("201"), QStringLiteral("701"), base);
        stored.tsOrigin = TsOrigin::Stored;
        model.mergeMessages(conv, {stored});
        QCOMPARE(threadIds(model, conv), QStringLiteral("101,201,102"));
        QCOMPARE(model.message(conv, QStringLiteral("201")).tsOrigin, TsOrigin::Provisional);

        model.mergeMessages(conv, {ownServerCopy(QStringLiteral("201"), QStringLiteral("701"), base + 5000)});
        QCOMPARE(threadIds(model, conv), QStringLiteral("101,102,201"));
        model.mergeMessages(conv, {stored});
        QCOMPARE(threadIds(model, conv), QStringLiteral("101,102,201"));
        QCOMPARE(model.message(conv, QStringLiteral("201")).ts, base + 5000);

        MessageItem renamed = stored;
        renamed.id = QStringLiteral("701");
        model.mergeMessages(conv, {renamed});
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.threadOf(conv).constLast().cliMsgId, QStringLiteral("701"));
        QCOMPARE(model.threadOf(conv).constLast().ts, base + 5000);

        model.mergeMessages(conv, {ownLocal(QStringLiteral("702"), base + 5000)});
        model.confirmMessage(conv, QStringLiteral("local-702"), QStringLiteral("202"));
        MessageItem saved = ownServerCopy(QStringLiteral("202"), QStringLiteral("702"), base + 1000);
        saved.tsOrigin = TsOrigin::Stored;
        model.mergeMessages(conv, {saved});
        QCOMPARE(model.rowOfMessage(QStringLiteral("202")), 1);
        model.mergeMessages(conv, {ownServerCopy(QStringLiteral("202"), QStringLiteral("702"), base + 6000)});
        QCOMPARE(model.rowOfMessage(QStringLiteral("202")), 3);
    }

    void testQuickSendsKeepOrderWhileServerCopiesArrive() {
        const QString conv = QStringLiteral("t");
        const qint64 base = runBaseMs();
        for (const bool active : {true, false}) {
            MessageModel model;
            if (active) model.loadConversation(conv);
            model.mergeMessages(conv, {peerMessage(QStringLiteral("101"), base)});
            for (const QString& cli : {QStringLiteral("701"), QStringLiteral("702"), QStringLiteral("703")}) {
                model.mergeMessages(conv, {ownLocal(cli, base)});
            }
            QCOMPARE(threadIds(model, conv), QStringLiteral("101,local-701,local-702,local-703"));
            QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
            model.confirmMessage(conv, QStringLiteral("local-701"), QStringLiteral("201"));
            model.mergeMessages(conv, {ownServerCopy(QStringLiteral("201"), QStringLiteral("701"), base + 3000)});
            QCOMPARE(threadIds(model, conv), QStringLiteral("101,201,local-702,local-703"));
            model.mergeMessages(conv, {ownServerCopy(QStringLiteral("202"), QStringLiteral("702"), base + 3500)});
            QCOMPARE(threadIds(model, conv), QStringLiteral("101,201,202,local-703"));
            model.mergeMessages(conv, {ownServerCopy(QStringLiteral("203"), QStringLiteral("703"), base + 4000)});
            QCOMPARE(threadIds(model, conv), QStringLiteral("101,201,202,203"));
            QCOMPARE(resets.count(), 0);
        }
    }

    void testLateServerCopyLeavesOlderFailedMessageInPlace() {
        const QString conv = QStringLiteral("t");
        const qint64 base = runBaseMs();
        MessageModel model;
        model.loadConversation(conv);
        model.mergeMessages(conv, {ownLocal(QStringLiteral("701"), base)});
        model.confirmMessage(conv, QStringLiteral("local-701"), QStringLiteral("201"));
        model.mergeMessages(conv, {peerMessage(QStringLiteral("101"), base + 1000)});
        model.mergeMessages(conv, {ownLocal(QStringLiteral("702"), base + 2000)});
        model.setStatus(conv, QStringLiteral("local-702"), QStringLiteral("failed"));
        model.mergeMessages(conv, {peerMessage(QStringLiteral("102"), base + 3000)});
        model.mergeMessages(conv, {ownServerCopy(QStringLiteral("201"), QStringLiteral("701"), base + 9000)});
        QCOMPARE(threadIds(model, conv), QStringLiteral("101,local-702,102,201"));
        QCOMPARE(model.message(conv, QStringLiteral("local-702")).ts, base + 2000);
    }

    void testReceiptStopsAtItsMessageWhenTimesTie() {
        const QString conv = QStringLiteral("t");
        const qint64 base = runBaseMs();
        MessageModel model;
        model.loadConversation(conv);
        model.mergeMessages(conv, {ownLocal(QStringLiteral("701"), base)});
        model.mergeMessages(conv, {ownLocal(QStringLiteral("702"), base)});
        for (const QString& n : {QStringLiteral("1"), QStringLiteral("2")}) {
            model.confirmMessage(conv, QStringLiteral("local-70") + n, QStringLiteral("20") + n);
            model.setStatus(conv, QStringLiteral("20") + n, QStringLiteral("sent"));
        }
        model.mergeMessages(conv, {ownServerCopy(QStringLiteral("201"), QStringLiteral("701"), base + 3000)});
        QCOMPARE(model.message(conv, QStringLiteral("202")).ts, base + 3000);
        QCOMPARE(model.latestOwnMessageIdAtOrBefore(conv, base + 3000), QStringLiteral("201"));
        model.markDeliveredUpTo(conv, QStringLiteral("201"));
        QCOMPARE(model.message(conv, QStringLiteral("201")).status(), QStringLiteral("delivered"));
        QCOMPARE(model.message(conv, QStringLiteral("202")).status(), QStringLiteral("sent"));
    }

    void testServerCopyAndNewMessageInOneBatchStaySorted() {
        const QString conv = QStringLiteral("t");
        const qint64 base = runBaseMs();
        for (const bool confirmFirst : {true, false}) {
            MessageModel model;
            model.loadConversation(conv);
            model.mergeMessages(conv, {peerMessage(QStringLiteral("101"), base)});
            model.mergeMessages(conv, {ownLocal(QStringLiteral("701"), base)});
            if (confirmFirst) model.confirmMessage(conv, QStringLiteral("local-701"), QStringLiteral("201"));
            model.mergeMessages(conv, {peerMessage(QStringLiteral("102"), base + 2000),
                                       ownServerCopy(QStringLiteral("201"), QStringLiteral("701"), base + 3000)});
            QCOMPARE(threadIds(model, conv), QStringLiteral("101,102,201"));
            QCOMPARE(model.rowOfMessage(QStringLiteral("201")), 2);
        }
    }

    void testReplaceLastTsOnlyTouchesMatchingTime() {
        ConversationModel model;
        ConversationItem a; a.id = "c-a"; a.name = QStringLiteral("Fixture A"); a.lastTs = 900;
        ConversationItem b; b.id = "c-b"; b.name = QStringLiteral("Fixture B"); b.lastTs = 500;
        model.setConversations({a, b});
        model.replaceLastTs("c-a", 0, 100);
        model.replaceLastTs("c-a", 800, 100);
        QCOMPARE(model.lastTsOf("c-a"), qint64(900));
        model.replaceLastTs("c-a", 900, 400);
        QCOMPARE(model.lastTsOf("c-a"), qint64(400));
        QCOMPARE(convIdAt(model, 0), QStringLiteral("c-b"));
        QCOMPARE(convIdAt(model, 1), QStringLiteral("c-a"));
    }

    void testTsMoveUsesRowMovesNotReset() {
        MessageModel model;
        model.loadConversation("t");
        QVector<MessageItem> seed;
        const QStringList ids{"10", "local-1", "30", "40", "50"};
        for (int i = 0; i < ids.size(); ++i) {
            MessageItem m; m.id = ids.at(i); m.senderId = "u-me"; m.isMine = true; m.text = "x"; m.ts = (i + 1) * 100;
            if (m.id == "local-1") m.cliMsgId = "cli-1";
            seed.append(m);
        }
        model.mergeMessages("t", seed);
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        QSignalSpy moves(&model, &QAbstractItemModel::rowsMoved);
        MessageItem server; server.id = "60"; server.cliMsgId = "cli-1"; server.senderId = "u-me"; server.isMine = true;
        server.text = "x"; server.ts = 600;
        model.mergeMessages("t", {server});
        QCOMPARE(resets.count(), 0);
        QCOMPARE(moves.count(), 1);
        QCOMPARE(model.messageIdAt(4), QStringLiteral("60"));
        QCOMPARE(model.rowOfMessage("60"), 4);
        QCOMPARE(model.rowOfMessage("cli-1"), 4);
        QCOMPARE(model.rowOfMessage("30"), 1);
        QCOMPARE(model.rowOfMessage("50"), 3);
        QVERIFY(model.data(model.index(4), MessageModel::ShowStatusRole).toBool());
        QVERIFY(!model.data(model.index(3), MessageModel::ShowStatusRole).toBool());

        MessageItem early; early.id = "70"; early.cliMsgId = "cli-7"; early.senderId = "u-me"; early.isMine = true;
        early.text = "y"; early.ts = 700;
        model.mergeMessages("t", {early});
        MessageItem earlyServer = early; earlyServer.id = "71"; earlyServer.ts = 50;
        model.mergeMessages("t", {earlyServer});
        QCOMPARE(resets.count(), 0);
        QCOMPARE(moves.count(), 2);
        QCOMPARE(model.messageIdAt(0), QStringLiteral("71"));
        for (int row = 1; row < model.rowCount(); ++row) {
            QVERIFY(model.data(model.index(row - 1), MessageModel::TimestampRole).toLongLong()
                    <= model.data(model.index(row), MessageModel::TimestampRole).toLongLong());
            QCOMPARE(model.rowOfMessage(model.messageIdAt(row)), row);
        }
    }

    void testConversationsReplacedInsideABatchAreShown() {
        ConversationModel model;
        ConversationItem item;
        item.id = QStringLiteral("u-batch");
        item.name = QStringLiteral("Fixture Batch");
        model.beginBatch();
        model.setConversations({item});
        QCOMPARE(model.rowCount(), 0);
        model.endBatch();
        QCOMPARE(model.rowCount(), 1);
    }

    void testRemoveMessagesUpToRemovesPrefixWithoutReset() {
        MessageModel model;
        model.loadConversation("t");
        QVector<MessageItem> seed;
        for (const QString& id : {QStringLiteral("10"), QStringLiteral("20"), QStringLiteral("30")}) {
            MessageItem m; m.id = id; m.text = id; m.ts = id.toLongLong();
            seed.append(m);
        }
        model.mergeMessages("t", seed);
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
        model.removeMessagesUpTo("t", "20");
        QCOMPARE(resets.count(), 0);
        QCOMPARE(removed.count(), 1);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.rowOfMessage("30"), 0);
        model.removeMessagesUpTo("t", "5");
        QCOMPARE(removed.count(), 1);
        QCOMPARE(resets.count(), 0);
    }

    void testRichTextEditKeepsOtherRowsCached() {
        MessageModel model;
        model.loadConversation("t");
        MessageItem a; a.id = "1"; a.text = "www.alpha.test"; a.ts = 1;
        MessageItem b; b.id = "2"; b.text = "www.beta2.test"; b.ts = 2;
        model.mergeMessages("t", {a, b});
        QVERIFY(model.data(model.index(0), MessageModel::RichTextRole).toString().contains("alpha"));
        QVERIFY(model.data(model.index(1), MessageModel::RichTextRole).toString().contains("beta"));
        model.setMessageExtra("t", "2", QStringLiteral("www.gamma.test"), {});
        QVERIFY(model.data(model.index(1), MessageModel::RichTextRole).toString().contains("gamma"));
        QVERIFY(model.data(model.index(0), MessageModel::RichTextRole).toString().contains("alpha"));
        model.markRecalled("t", "1", QStringLiteral("gone"));
        QCOMPARE(model.data(model.index(0), MessageModel::RichTextRole).toString(), QString());
        QCOMPARE(model.data(model.index(0), MessageModel::HasRichMarkupRole).toBool(), false);
        QVERIFY(model.data(model.index(1), MessageModel::RichTextRole).toString().contains("gamma"));
    }

    void testPresentationRoles() {
        MessageModel model;
        model.loadConversation("t");
        const qint64 day = QDateTime(QDate(2026, 11, 2), QTime(9, 0)).toMSecsSinceEpoch();
        MessageItem a; a.id = "1"; a.senderId = "u"; a.ts = day;
        MessageItem b; b.id = "2"; b.senderId = "u"; b.ts = day + 60000;
        MessageItem c; c.id = "3"; c.senderId = "u"; c.ts = day + 60000 + 31 * 60000;
        MessageItem d; d.id = "4"; d.isMine = true; d.senderId = "me"; d.ts = day + 86400000; d.setStatus(MessageStatus::Sent);
        MessageItem e; e.id = "5"; e.isMine = true; e.senderId = "me"; e.ts = day + 86400000 + 1000; e.setStatus(MessageStatus::Seen);
        model.mergeMessages("t", {a, b, c, d, e});
        auto role = [&](int row, int r) { return model.data(model.index(row), r).toBool(); };
        QVERIFY(role(0, MessageModel::FirstInGroupRole));
        QVERIFY(!role(0, MessageModel::LastInGroupRole));
        QVERIFY(!role(1, MessageModel::FirstInGroupRole));
        QVERIFY(role(1, MessageModel::LastInGroupRole));
        QVERIFY(role(2, MessageModel::FirstInGroupRole));
        QVERIFY(role(0, MessageModel::DateSeparatorRole));
        QVERIFY(!role(1, MessageModel::DateSeparatorRole));
        QVERIFY(role(3, MessageModel::DateSeparatorRole));
        QVERIFY(!role(3, MessageModel::ShowStatusRole));
        QVERIFY(role(4, MessageModel::ShowStatusRole));
        QVERIFY(!role(0, MessageModel::ShowStatusRole));
    }

    void testLinkifyEscapesAndLinks() {
        const QString html = MessageModel::linkify("xem https://example.com/a?b=1, và <b>đậm</b>\nwww.example.org.");
        QVERIFY(html.contains("<a href=\"https://example.com/a?b=1\">https://example.com/a?b=1</a>,"));
        QVERIFY(html.contains("&lt;b&gt;đậm&lt;/b&gt;"));
        QVERIFY(html.contains("<br>"));
        QVERIFY(html.contains("<a href=\"https://www.example.org\">www.example.org</a>."));
    }

    void testMediaItemsForViewer() {
        MessageModel model;
        model.loadConversation("t");
        MessageItem p1; p1.id = "1"; p1.ts = 1; p1.setMessageType(MessageType::Image); p1.setMediaUrl("file:///thumb1.png"); p1.setHref("file:///full1.png");
        MessageItem t1; t1.id = "2"; t1.ts = 2; t1.text = "hi";
        MessageItem p2; p2.id = "3"; p2.ts = 3; p2.setMessageType(MessageType::Image); p2.setMediaUrl("file:///only-thumb.png");
        MessageItem v1; v1.id = "4"; v1.ts = 4; v1.setMessageType(MessageType::Video); v1.setMediaUrl("file:///vthumb.png"); v1.setHref("file:///clip.mp4");
        MessageItem gone; gone.id = "5"; gone.ts = 5; gone.setMessageType(MessageType::Image); gone.setMediaUrl("x"); gone.isRecalled = true;
        model.mergeMessages("t", {p1, t1, p2, v1, gone});
        const QVariantList items = model.mediaItems();
        QCOMPARE(items.size(), 3);
        QCOMPARE(items.at(0).toMap().value("url").toString(), QString("file:///full1.png"));
        QCOMPARE(items.at(0).toMap().value("isVideo").toBool(), false);
        QCOMPARE(items.at(1).toMap().value("url").toString(), QString("file:///only-thumb.png"));
        QCOMPARE(items.at(2).toMap().value("url").toString(), QString("file:///clip.mp4"));
        QCOMPARE(items.at(2).toMap().value("isVideo").toBool(), true);
    }

    void testConversationModelInitial() {
        ConversationModel model;
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.totalUnreadCount(), 0);

        model.addConversation({
            .id = "conv-1", .name = "Hội bạn", .lastMessage = "Xin chào", .timestampStr = "10:00",
            .unreadCount = 2, .isOnline = true
        });
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.totalUnreadCount(), 2);
        QCOMPARE(model.conversations().size(), 1);
        QCOMPARE(model.conversations().first().id, QStringLiteral("conv-1"));
    }

    void testConversationClearUnread() {
        ConversationModel model;
        model.addConversation({
            .id = "conv-1", .name = "Hội bạn", .lastMessage = "Xin chào", .timestampStr = "10:00",
            .unreadCount = 2, .isOnline = true
        });
        QCOMPARE(model.totalUnreadCount(), 2);
        model.clearUnread("conv-1");
        QCOMPARE(model.totalUnreadCount(), 0);
    }

    void testConversationModelViewModeDirectAndArchived() {
        ConversationModel model;
        ConversationItem cDirect;
        cDirect.id = "c-direct";
        cDirect.name = "Alice";
        cDirect.isGroup = false;

        ConversationItem cGroup;
        cGroup.id = "c-group";
        cGroup.name = "Work Group";
        cGroup.isGroup = true;
        cGroup.hasUnreadMention = false;

        ConversationItem cMention;
        cMention.id = "c-mention";
        cMention.name = "Class Group";
        cMention.isGroup = true;
        cMention.hasUnreadMention = true;
        cMention.unreadCount = 3;

        ConversationItem cArchived;
        cArchived.id = "c-archived";
        cArchived.name = "Old Chat";
        cArchived.isGroup = false;

        model.setConversations({cDirect, cGroup, cMention, cArchived});
        model.setArchivedThreads({"c-archived"});

        model.setViewMode("normal");
        QCOMPARE(model.rowCount(), 3);

        model.setViewMode("archived");
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), ConversationModel::IdRole).toString(), "c-archived");

        model.setViewMode("direct");
        QCOMPARE(model.rowCount(), 2);
        QSet<QString> directIds;
        directIds.insert(model.data(model.index(0), ConversationModel::IdRole).toString());
        directIds.insert(model.data(model.index(1), ConversationModel::IdRole).toString());
        QVERIFY(directIds.contains("c-direct"));
        QVERIFY(directIds.contains("c-mention"));
        QVERIFY(!directIds.contains("c-group"));

        model.setViewMode("normal");
        QSignalSpy convResetSpy(&model, &QAbstractItemModel::modelReset);
        QSignalSpy convDataSpy(&model, &QAbstractItemModel::dataChanged);
        cDirect.lastMessage = QStringLiteral("Updated message");
        cDirect.unreadCount = 4;
        model.upsertConversation(cDirect);
        QCOMPARE(convResetSpy.count(), 0);
        QVERIFY(convDataSpy.count() >= 1);
        const QList<int> changedRoles = convDataSpy.last().at(2).value<QList<int>>();
        QVERIFY(changedRoles.contains(ConversationModel::LastMessageRole));
        QVERIFY(changedRoles.contains(ConversationModel::UnreadCountRole));
    }

    void testMessageModelAdd() {
        MessageModel model;
        model.loadConversation("c-add");
        MessageItem m;
        m.id = "add-1";
        m.cliMsgId = "cli-add-1";
        m.senderId = "u-me";
        m.text = "Xin chào từ bộ kiểm thử tự động";
        m.isMine = true;
        m.ts = 100;
        model.mergeMessages("c-add", {m});
        QCOMPARE(model.rowCount(), 1);

        QModelIndex lastIdx = model.index(0);
        QCOMPARE(model.data(lastIdx, MessageModel::TextRole).toString(), "Xin chào từ bộ kiểm thử tự động");
        QCOMPARE(model.data(lastIdx, MessageModel::IsMineRole).toBool(), true);
    }

    void testMessageGetById() {
        MessageModel model;
        MessageItem a;
        a.id = "m1"; a.senderName = "Alice"; a.text = "Xin chào mọi người"; a.timeStr = "10:00"; a.ts = 100;
        MessageItem b;
        b.id = "m2"; b.senderName = "Bob"; b.text = "Hôm nay thời tiết đẹp quá"; b.timeStr = "10:01"; b.ts = 200;
        MessageItem c;
        c.id = "m3"; c.senderName = "Tôi"; c.text = "Hẹn gặp mọi người vào chiều nay nhé"; c.timeStr = "10:02"; c.ts = 300;
        c.isMine = true;
        model.mergeMessages("conv-1", {a, b, c});

        model.loadConversation("conv-1");
        QCOMPARE(model.rowCount(), 3);

        QVariantMap item = model.getMessageById("m2");
        QCOMPARE(item.value("id").toString(), "m2");
        QCOMPARE(item.value("senderName").toString(), "Bob");
        QCOMPARE(item.value("text").toString(), "Hôm nay thời tiết đẹp quá");
    }

    void testContactModelFilteringAndCounts() {
        ContactModel model;
        QCOMPARE(model.rowCount(), 0);

        ContactItem c1{"u1", "Đới Chàn", "https://zadn.vn/ava1.jpg", true, false, 0, "friends"};
        ContactItem c2{"u2", "Nguyễn Văn A", "https://zadn.vn/ava2.jpg", false, false, 0, "friends"};
        ContactItem c3{"g1", "Nhóm Gia Đình", "https://zadn.vn/grp1.jpg", true, true, 5, "groups"};
        ContactItem c4{"u3", "Người Lạ", "", false, false, 0, "invites"};

        model.setContacts({c1, c2, c3, c4});
        QCOMPARE(model.friendCount(), 2);
        QCOMPARE(model.groupCount(), 1);
        QCOMPARE(model.inviteCount(), 1);

        QCOMPARE(model.rowCount(), 2);

        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);
        QSignalSpy dataSpy(&model, &QAbstractItemModel::dataChanged);

        model.setSearchFilter("Đới");
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), ContactModel::NameRole).toString(), "Đới Chàn");
        QCOMPARE(resetSpy.count(), 0);

        model.setSearchFilter("");
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(resetSpy.count(), 0);

        c2.isOnline = true;
        model.setContacts({c1, c2, c3, c4});
        QCOMPARE(resetSpy.count(), 0);
        QVERIFY(dataSpy.count() >= 1);
        const QList<int> contactRoles = dataSpy.last().at(2).value<QList<int>>();
        QVERIFY(contactRoles.contains(ContactModel::IsOnlineRole));

        model.setCategoryFilter("groups");
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), ContactModel::NameRole).toString(), "Nhóm Gia Đình");

        model.setCategoryFilter("invites");
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), ContactModel::NameRole).toString(), "Người Lạ");
    }

    void testContactModelOrderStaysCollated() {
        ContactModel model;
        const auto contact = [](const char* id, const QString& name) {
            ContactItem item;
            item.id = QString::fromLatin1(id);
            item.name = name;
            return item;
        };
        const auto expected = [](QVector<ContactItem> items) {
            std::stable_sort(items.begin(), items.end(), [](const ContactItem& a, const ContactItem& b) {
                return a.name.localeAwareCompare(b.name) < 0;
            });
            QStringList ids;
            for (const ContactItem& item : std::as_const(items)) ids << item.id;
            return ids;
        };
        const auto shown = [&model]() {
            QStringList ids;
            for (int row = 0; row < model.rowCount(); ++row) ids << model.idAtRow(row);
            return ids;
        };
        const QString composed = QStringLiteral("\u00C9n");
        const QString decomposed = composed.normalized(QString::NormalizationForm_D);

        QVector<ContactItem> items{contact("c1", "Đào"), contact("c2", "An"), contact("c3", composed),
                                   contact("c4", "bình"), contact("c5", "An"), contact("c6", QString()),
                                   contact("c7", decomposed)};
        model.setContacts(items);
        QCOMPARE(shown(), expected(items));

        items[0].name = "Cường";
        model.setContacts(items);
        QCOMPARE(shown(), expected(items));

        items.insert(2, contact("c8", "Bảo"));
        items.append(contact("c9", "An"));
        items.prepend(contact("c10", decomposed));
        model.setContacts(items);
        QCOMPARE(shown(), expected(items));

        items.removeIf([](const ContactItem& item) { return item.id == "c2" || item.id == "c10"; });
        std::reverse(items.begin(), items.end());
        items.append(contact("c11", composed));
        model.setContacts(items);
        QCOMPARE(shown(), expected(items));

        model.setSearchFilter("cuong");
        QCOMPARE(shown(), QStringList{"c1"});
        model.setSearchFilter("dao");
        QVERIFY(shown().isEmpty());
        model.setSearchFilter("");

        model.clearAll();
        model.setContacts(items);
        QCOMPARE(shown(), expected(items));
    }

    void testPollMessageAndVoting() {
        MessageModel model;
        MessageItem pollItem;
        pollItem.id = "poll1";
        pollItem.setMessageType(MessageType::Poll);
        pollItem.text = "Trưa nay ăn gì?";
        pollItem.ts = 1000;

        QVariantMap pData;
        pData["poll_id"] = 12345LL;
        pData["question"] = "Trưa nay ăn gì?";
        pData["closed"] = false;
        pData["num_vote"] = 0;
        pData["allow_multi_choices"] = false;

        QVariantList optList;
        QVariantMap opt1{{"option_id", 1}, {"content", "Cơm tấm"}, {"votes", 0}, {"voted", false}};
        QVariantMap opt2{{"option_id", 2}, {"content", "Phở bò"}, {"votes", 0}, {"voted", false}};
        optList << opt1 << opt2;
        pData["options"] = optList;
        pollItem.setPollData(pData);

        model.mergeMessages("g1", {pollItem});
        model.loadConversation("g1");
        QCOMPARE(model.rowCount(), 1);

        QVariantMap dataBefore = model.data(model.index(0), MessageModel::PollDataRole).toMap();
        QCOMPARE(dataBefore.value("poll_id").toLongLong(), 12345LL);
        QCOMPARE(dataBefore.value("num_vote").toInt(), 0);
    }

    void testSingleBufferActiveConversation() {
        MessageModel model;
        MessageItem a1; a1.id = "101"; a1.text = "hello c1"; a1.ts = 10;
        MessageItem b1; b1.id = "201"; b1.text = "hello c2"; b1.ts = 20;
        model.mergeMessages("c1", {a1});
        model.mergeMessages("c2", {b1});
        QCOMPARE(model.threadSize("c1"), 1);
        QCOMPARE(model.threadSize("c2"), 1);

        model.loadConversation("c1");
        QVERIFY(!model.isActiveThreadDuplicatedForTesting());
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.threadSize("c1"), 1);

        MessageItem a2; a2.id = "102"; a2.text = "second c1"; a2.ts = 11;
        model.mergeMessages("c1", {a2});
        model.setReaction("c1", "101", "❤️ 1");
        model.setStatus("c1", "102", "seen");
        QVERIFY(!model.isActiveThreadDuplicatedForTesting());
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.threadSize("c1"), 2);

        model.loadConversation("c2");
        QVERIFY(!model.isActiveThreadDuplicatedForTesting());
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.threadSize("c1"), 2);
        QCOMPARE(model.threadSize("c2"), 1);
        QCOMPARE(model.message("c1", "101").reaction, QString("❤️ 1"));

        model.loadConversation("c1");
        QVERIFY(!model.isActiveThreadDuplicatedForTesting());
        QCOMPARE(model.rowCount(), 2);
    }

    void testEmojiCatalog() {
        QStandardPaths::setTestModeEnabled(true);
        auto stored = std::make_shared<QStringList>();
        const auto makeStore = [stored]() {
            EmojiCatalog::RecentStore store;
            store.load = [stored]() { return *stored; };
            store.save = [stored](const QStringList& recent) { *stored = recent; };
            return store;
        };
        EmojiCatalog catalog(makeStore());
        QCOMPARE(EmojiCatalog::categoryCount(), 11);
        QVERIFY(EmojiCatalog::totalCount() >= 600);
        QCOMPARE(emojiSections(catalog).size(), 10);
        QCOMPARE(emojiSections(catalog).first(), QStringLiteral("Zalo Emoji"));
        QVERIFY(emojiCells(catalog, QStringLiteral("Zalo Emoji")).size() >= 80);
        QVERIFY(emojiCells(catalog, QStringLiteral("Smileys & Emotion")).size() >= 100);
        QVERIFY(emojiCells(catalog, QStringLiteral("Flags")).size() >= 30);

        const QString results = QStringLiteral("Search results");
        const auto found = [&catalog, &results](const QString& query) {
            catalog.search(query);
            return emojiCells(catalog, results);
        };
        QVERIFY(!found(QStringLiteral("/-heart")).isEmpty());
        QCOMPARE(found(QStringLiteral("/-heart")).first().glyph, QStringLiteral("❤️"));
        QVERIFY(!found(QStringLiteral("cà phê")).isEmpty());

        const auto glyphsUnique = [](const QVector<EmojiCell>& cells) {
            QSet<QString> glyphs;
            for (const EmojiCell& cell : cells) {
                if (glyphs.contains(cell.glyph)) return false;
                glyphs.insert(cell.glyph);
            }
            return true;
        };
        catalog.search(QString());
        for (const QString& section : emojiSections(catalog))
            QVERIFY2(glyphsUnique(emojiCells(catalog, section)), qPrintable(section));
        QVERIFY(!found(QStringLiteral("cool")).isEmpty());
        QVERIFY(glyphsUnique(found(QStringLiteral("cool"))));
        QVERIFY(!found(QStringLiteral("b-)")).isEmpty());
        QCOMPARE(found(QStringLiteral("b-)")).first().glyph, QStringLiteral("😀"));
        QCOMPARE(found(QStringLiteral("b-)")).first().insert, QStringLiteral("b-)"));
        QVERIFY(!found(QStringLiteral(":))")).isEmpty());
        QCOMPARE(found(QStringLiteral(":))")).first().code, QStringLiteral(":))"));
        QCOMPARE(found(QStringLiteral(":))")).first().icon, QStringLiteral("cool-laugh"));
        QVERIFY(!found(QStringLiteral("rocket")).isEmpty());
        QCOMPARE(found(QStringLiteral("rocket")).first().insert, found(QStringLiteral("rocket")).first().glyph);

        catalog.search(QString());
        catalog.recordRecent(QStringLiteral("🚀"));
        catalog.recordRecent(QStringLiteral("🎉"));
        catalog.recordRecent(QStringLiteral("🚀"));
        const QString recent = QStringLiteral("Recent");
        const QVector<EmojiCell> rec = emojiCells(catalog, recent);
        QCOMPARE(rec.size(), 2);
        QCOMPARE(rec.at(0).glyph, QStringLiteral("🚀"));
        QCOMPARE(rec.at(1).glyph, QStringLiteral("🎉"));

        const QStringList allSections = emojiSections(catalog);
        QCOMPARE(allSections.size(), 11);
        QCOMPARE(allSections.first(), recent);
        QCOMPARE(allSections.at(1), QStringLiteral("Zalo Emoji"));

        catalog.search(QStringLiteral("cà phê"));
        QCOMPARE(emojiSections(catalog), QStringList{results});

        EmojiCatalog reloaded(makeStore());
        QCOMPARE(emojiSections(reloaded).first(), recent);
        QVERIFY(!emojiCells(reloaded, recent).isEmpty());
        QCOMPARE(emojiCells(reloaded, recent).first().glyph, QStringLiteral("🚀"));

        reloaded.recordRecent(QStringLiteral(":))"));
        QCOMPARE(emojiCells(reloaded, recent).first().insert, QStringLiteral(":))"));
        QCOMPARE(emojiCells(reloaded, recent).first().icon, QStringLiteral("cool-laugh"));

        EmojiRowModel rowModel;
        QVERIFY(rowModel.empty());
        QCOMPARE(rowModel.rowCount(), 0);
        QCOMPARE(rowModel.nextContentRow(0, 1), -1);
        QCOMPARE(rowModel.nextContentRow(0, 0), -1);

        rowModel.setColumns(8);
        rowModel.setCatalog(&reloaded);
        QVERIFY(!rowModel.empty());
        qsizetype expectedRows = 0;
        const QStringList rowSections = emojiSections(reloaded);
        for (const QString& section : rowSections)
            expectedRows += 1 + (emojiCells(reloaded, section).size() + 7) / 8;
        QCOMPARE(qsizetype(rowModel.rowCount()), expectedRows);
        QVERIFY(rowModel.rowCount() > rowSections.size());
        QCOMPARE(rowModel.data(rowModel.index(0), EmojiRowModel::IsHeaderRole).toBool(), true);
        QCOMPARE(rowModel.data(rowModel.index(0), EmojiRowModel::NameEnRole).toString(), QStringLiteral("Recent"));
        QCOMPARE(rowModel.cellCountAt(0), 0);
        QCOMPARE(rowModel.nextContentRow(0, 1), 1);
        QCOMPARE(rowModel.data(rowModel.index(1), EmojiRowModel::IsHeaderRole).toBool(), false);
        QCOMPARE(rowModel.codeAt(1, 0), QStringLiteral(":))"));
        QCOMPARE(rowModel.insertTextAt(1, 0), QStringLiteral(":))"));
        QCOMPARE(rowModel.iconAt(1, 0), QStringLiteral("cool-laugh"));
        QVERIFY(!rowModel.glyphAt(1, 0).isEmpty());
        QCOMPARE(rowModel.data(rowModel.index(1), EmojiRowModel::CellCountRole).toInt(), rowModel.cellCountAt(1));
        QVERIFY(rowModel.cellCountAt(1) >= 1 && rowModel.cellCountAt(1) <= 8);

        const int secondSectionHeader = rowModel.nextContentRow(1, 1) + 1;
        QCOMPARE(rowModel.nextContentRow(rowModel.rowCount() - 1, -1) >= 1, true);
        if (secondSectionHeader < rowModel.rowCount() && rowModel.data(rowModel.index(secondSectionHeader), EmojiRowModel::IsHeaderRole).toBool()) {
            QCOMPARE(rowModel.nextContentRow(secondSectionHeader - 1, -1), secondSectionHeader - 1);
            QCOMPARE(rowModel.nextContentRow(secondSectionHeader, -1), secondSectionHeader - 1);
        }

        reloaded.recordRecent(QStringLiteral("🌟"));
        QCOMPARE(rowModel.glyphAt(1, 0), QStringLiteral("🌟"));
        QCOMPARE(rowModel.insertTextAt(1, 0), QStringLiteral("🌟"));
        QCOMPARE(rowModel.codeAt(1, 0), QString());
        QCOMPARE(rowModel.iconAt(1, 0), QString());

        const int rowsAt8 = rowModel.rowCount();
        rowModel.setColumns(4);
        QCOMPARE(rowModel.columns(), 4);
        QVERIFY(rowModel.rowCount() > rowsAt8);
        QCOMPARE(rowModel.cellCountAt(1), 4);
        QCOMPARE(rowModel.glyphAt(1, 0), QStringLiteral("🌟"));

        reloaded.search(QStringLiteral(":))"));
        QCOMPARE(rowModel.empty(), false);
        QCOMPARE(rowModel.data(rowModel.index(0), EmojiRowModel::IsHeaderRole).toBool(), true);
        QCOMPARE(rowModel.data(rowModel.index(0), EmojiRowModel::NameEnRole).toString(), QStringLiteral("Search results"));
        QCOMPARE(rowModel.codeAt(1, 0), QStringLiteral(":))"));
        QCOMPARE(rowModel.iconAt(1, 0), QStringLiteral("cool-laugh"));

        reloaded.search(QStringLiteral("zzzz-no-such-emoji-xyz"));
        QVERIFY(rowModel.empty());
        QCOMPARE(rowModel.rowCount(), 0);
        QCOMPARE(rowModel.nextContentRow(0, 1), -1);

        rowModel.setCatalog(nullptr);
        QVERIFY(rowModel.empty());
        reloaded.search(QString());
        QVERIFY(rowModel.empty());
    }

    void testConversationTypeFilter() {
        ConversationModel model;
        ConversationItem direct;
        direct.id = QStringLiteral("u-1");
        direct.name = QStringLiteral("Fixture Direct");
        direct.isGroup = false;
        ConversationItem stranger;
        stranger.id = QStringLiteral("u-2");
        stranger.name = QStringLiteral("Fixture Stranger");
        stranger.isGroup = false;
        ConversationItem myDocs;
        myDocs.id = QStringLiteral("u-docs");
        myDocs.name = QStringLiteral("My Documents");
        myDocs.isGroup = false;
        ConversationItem group;
        group.id = QStringLiteral("g-1");
        group.name = QStringLiteral("Fixture Group");
        group.isGroup = true;
        model.setFriendContext({QStringLiteral("u-1")}, {}, QStringLiteral("u-me"), true);
        model.setConversations({direct, stranger, myDocs, group});

        QCOMPARE(model.typeFilter(), QStringLiteral("all"));
        QCOMPARE(model.rowCount(), 4);

        model.setTypeFilter(QStringLiteral("group"));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), ConversationModel::IdRole).toString(), QStringLiteral("g-1"));

        model.setTypeFilter(QStringLiteral("direct"));
        QCOMPARE(model.rowCount(), 3);

        model.setTypeFilter(QStringLiteral("friend"));
        QCOMPARE(model.typeFilter(), QStringLiteral("friend"));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), ConversationModel::IdRole).toString(), QStringLiteral("u-1"));

        model.setTypeFilter(QStringLiteral("stranger"));
        QCOMPARE(model.typeFilter(), QStringLiteral("stranger"));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), ConversationModel::IdRole).toString(), QStringLiteral("u-2"));

        model.setTypeFilter(QStringLiteral("all"));
        QCOMPARE(model.rowCount(), 4);
    }

    void testHideStrangersKeepsStrangersOutOfMainList() {
        ConversationModel model;
        ConversationItem direct;
        direct.id = QStringLiteral("u-1");
        direct.name = QStringLiteral("Fixture Direct");
        ConversationItem stranger;
        stranger.id = QStringLiteral("u-2");
        stranger.name = QStringLiteral("Fixture Stranger");
        ConversationItem myDocs;
        myDocs.id = QStringLiteral("u-docs");
        myDocs.name = QStringLiteral("My Documents");
        ConversationItem group;
        group.id = QStringLiteral("g-1");
        group.name = QStringLiteral("Fixture Group");
        group.isGroup = true;
        model.setFriendContext({QStringLiteral("u-1")}, {}, QStringLiteral("u-me"), true);
        model.setConversations({direct, stranger, myDocs, group});
        QCOMPARE(model.rowCount(), 4);

        model.setHideStrangers(true);
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.isStranger(QStringLiteral("u-2")), true);

        model.setTypeFilter(QStringLiteral("direct"));
        QCOMPARE(model.rowCount(), 2);
        model.setTypeFilter(QStringLiteral("stranger"));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), ConversationModel::IdRole).toString(), QStringLiteral("u-2"));
        model.setTypeFilter(QStringLiteral("all"));
        QCOMPARE(model.rowCount(), 3);

        model.setSearchFilter(QStringLiteral("stranger"));
        QCOMPARE(model.rowCount(), 1);
        model.setSearchFilter(QString());
        QCOMPARE(model.rowCount(), 3);

        model.setFriendContext({QStringLiteral("u-1"), QStringLiteral("u-2")}, {}, QStringLiteral("u-me"), true);
        QCOMPARE(model.rowCount(), 4);
        model.setFriendContext({QStringLiteral("u-1")}, {}, QStringLiteral("u-me"), true);
        QCOMPARE(model.rowCount(), 3);

        model.setHideStrangers(false);
        QCOMPARE(model.rowCount(), 4);
    }

    void testShowStatusAndEmoticonsAndStyledHtml() {
        MessageModel model;
        model.loadConversation("c1");
        MessageItem m1; m1.id = "m1"; m1.ts = 1; m1.isMine = true; m1.text = "first";
        MessageItem m2; m2.id = "m2"; m2.ts = 2; m2.isMine = false; m2.text = "peer";
        MessageItem m3; m3.id = "m3"; m3.ts = 3; m3.isMine = true; m3.text = "second";
        model.mergeMessages("c1", {m1, m2, m3});
        QVERIFY(!model.data(model.index(0), MessageModel::ShowStatusRole).toBool());
        QVERIFY(!model.data(model.index(1), MessageModel::ShowStatusRole).toBool());
        QVERIFY(model.data(model.index(2), MessageModel::ShowStatusRole).toBool());
        model.removeMessage("c1", "m3");
        QVERIFY(model.data(model.index(0), MessageModel::ShowStatusRole).toBool());
        model.clearAll();
        QCOMPARE(model.rowCount(), 0);

        QCOMPARE(MessageModel::linkify(QStringLiteral("plain text")), QStringLiteral("plain text"));
        QVERIFY(MessageModel::linkify(QStringLiteral("hi :) :v")).contains(QStringLiteral("🙂")));
        QVERIFY(MessageModel::linkify(QStringLiteral("hi :v")).contains(QStringLiteral("image://icon/pacman/19")));
        QCOMPARE(MessageModel::linkify(QStringLiteral("https://example.com/path?q=:)&x=1")),
                 QStringLiteral("<a href=\"https://example.com/path?q=:)&amp;x=1\">https://example.com/path?q=:)&amp;x=1</a>"));

        const QString xss = MessageModel::styledHtml(
            QStringLiteral("<script>alert(1)</script>"), {},
            QVariantList{QVariantMap{{"start", 0}, {"len", 5}, {"st", "c_ff\"'><"}}});
        QVERIFY(!xss.contains(QStringLiteral("<script>")));
        QVERIFY(!xss.contains(QStringLiteral("\"'><")));
    }

    void testStyledHtmlCapsConsecutiveNbsp() {
        const QString indented = MessageModel::styledHtml(
            QStringLiteral("hello"), {},
            QVariantList{QVariantMap{{"start", 0}, {"len", 5}, {"st", "ind_5"}}});
        QCOMPARE(indented, QString(8, QChar(0x00A0)) + QStringLiteral("hello"));
        QVERIFY(!indented.contains(QString(9, QChar(0x00A0))));

        const QString rawNbsp = MessageModel::styledHtml(
            QString(12, QChar(0x00A0)) + QStringLiteral("hi"), {}, {});
        QCOMPARE(rawNbsp, QString(8, QChar(0x00A0)) + QStringLiteral("hi"));
        QVERIFY(!rawNbsp.contains(QString(9, QChar(0x00A0))));
    }

    void testConversationModelMultiRowMoveNoResetAndOfficialCache() {
        ConversationModel model;
        ConversationItem c1; c1.id = "c1"; c1.name = QStringLiteral("Nguyễn Văn A"); c1.lastTs = 100;
        ConversationItem c2; c2.id = "c2"; c2.name = QStringLiteral("Trần B"); c2.lastTs = 90;
        ConversationItem c3; c3.id = "c3"; c3.name = QStringLiteral("ZaloPay"); c3.lastTs = 80;
        ConversationItem c4; c4.id = "c4"; c4.name = QStringLiteral("Cửa hàng"); c4.lastTs = 70;
        model.setConversations({c1, c2, c3, c4});

        QCOMPARE(model.data(model.index(2), ConversationModel::IsOfficialRole).toBool(), true);
        QCOMPARE(model.data(model.index(3), ConversationModel::IsOfficialRole).toBool(), false);

        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);
        QSignalSpy moveSpy(&model, &QAbstractItemModel::rowsMoved);
        QSignalSpy dataSpy(&model, &QAbstractItemModel::dataChanged);

        model.beginBatch();
        model.recordMessage("c4", "hi", "", 200, true);
        model.recordMessage("c3", "yo", "", 150, false);
        model.endBatch();

        QCOMPARE(resetSpy.count(), 0);
        QVERIFY(moveSpy.count() >= 1);
        QCOMPARE(dataSpy.isEmpty(), false);
        QCOMPARE(model.data(model.index(0), ConversationModel::IdRole).toString(), QStringLiteral("c4"));
        QCOMPARE(model.data(model.index(1), ConversationModel::IdRole).toString(), QStringLiteral("c3"));
        QCOMPARE(model.data(model.index(2), ConversationModel::IdRole).toString(), QStringLiteral("c1"));
        QCOMPARE(model.data(model.index(3), ConversationModel::IdRole).toString(), QStringLiteral("c2"));

        model.updateProfile("c4", QStringLiteral("ZBusiness"), QString());
        QCOMPARE(model.data(model.index(0), ConversationModel::IsOfficialRole).toBool(), true);
    }

    void testConversationBatchKeepsTheOrder() {
        ConversationModel model;
        int ts = 110;
        for (const char* id : {"c1", "c2", "c3", "c4"}) {
            model.addConversation({.id = QString::fromLatin1(id), .name = "Fixture"});
            model.recordMessage(id, "old", "", ts -= 10, false);
        }
        model.beginBatch();
        model.recordMessage("c4", "hi", "", 150, false);
        model.recordMessage("c3", "yo", "", 200, false);
        model.endBatch();
        QStringList ids;
        for (int i = 0; i < model.rowCount(); ++i) ids << model.data(model.index(i), ConversationModel::IdRole).toString();
        QCOMPARE(ids, (QStringList{"c3", "c4", "c1", "c2"}));
    }

    void testConversationBatchAnnouncesEveryRow_data() {
        QTest::addColumn<int>("chats");
        QTest::addColumn<bool>("filterMoves");
        QTest::newRow("one") << 1 << false;
        QTest::newRow("few") << 16 << false;
        QTest::newRow("many") << 17 << false;
        QTest::newRow("with a filter change") << 5 << true;
    }

    void testConversationBatchAnnouncesEveryRow() {
        QFETCH(int, chats);
        QFETCH(bool, filterMoves);
        ConversationModel model;
        for (int i = 0; i < 30; ++i) {
            model.addConversation({.id = QString::number(i), .name = "Fixture"});
            model.recordMessage(QString::number(i), "old", "", 1000 - i, false);
        }
        QSet<QString> told;
        connect(&model, &QAbstractItemModel::dataChanged, this, [&](const QModelIndex& a, const QModelIndex& b) {
            for (int r = a.row(); r <= b.row(); ++r) told.insert(model.data(model.index(r), ConversationModel::IdRole).toString());
        });
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        model.beginBatch();
        if (filterMoves) model.setTypeFilter(QStringLiteral("direct"));
        for (int i = 0; i < chats; ++i) model.recordMessage(QString::number(i), "new", "", 2000 - i, true);
        model.endBatch();
        QCOMPARE(resets.count(), 0);
        QCOMPARE(told.size(), chats);
    }

    void testRichTextCacheIsByteBounded() {
        MessageModel model;
        const QString convId = QStringLiteral("c-rich");
        model.loadConversation(convId);
        const QString longText = QStringLiteral("fixture paragraph ").repeated(2000);
        QVector<MessageItem> rows;
        for (int i = 0; i < 200; ++i) {
            MessageItem m;
            m.id = QStringLiteral("rich-%1").arg(i);
            m.ts = 1000 + i;
            m.senderId = QStringLiteral("u-new");
            m.text = longText + QStringLiteral("www.fixture-%1.test").arg(i);
            rows.append(m);
        }
        model.mergeMessages(convId, rows);
        QCOMPARE(model.rowCount(), 200);
        QHash<QString, QString> first;
        for (int row = 0; row < model.rowCount(); ++row) {
            const QModelIndex idx = model.index(row);
            first.insert(model.data(idx, MessageModel::IdRole).toString(), model.data(idx, MessageModel::RichTextRole).toString());
        }
        QVERIFY(model.richTextCacheCostForTesting() <= MessageModel::kRichTextCacheBytes);
        QVERIFY(model.richTextCacheCountForTesting() > 0);
        QVERIFY(model.richTextCacheCountForTesting() < 200);
        QVERIFY(!model.richTextCachedForTesting(QStringLiteral("rich-0")));
        QVERIFY(model.richTextCachedForTesting(QStringLiteral("rich-199")));
        for (int row = 0; row < model.rowCount(); ++row) {
            const QModelIndex idx = model.index(row);
            QCOMPARE(model.data(idx, MessageModel::RichTextRole).toString(), first.value(model.data(idx, MessageModel::IdRole).toString()));
        }
        QVERIFY(model.richTextCacheCostForTesting() <= MessageModel::kRichTextCacheBytes);

        MessageModel small;
        small.loadConversation(QStringLiteral("c-small"));
        QVector<MessageItem> shortRows;
        for (int i = 0; i < 1500; ++i) {
            MessageItem m;
            m.id = QStringLiteral("short-%1").arg(i);
            m.ts = 1000 + i;
            m.senderId = QStringLiteral("u-new");
            m.text = QStringLiteral("www.short-%1.test").arg(i);
            shortRows.append(m);
        }
        small.mergeMessages(QStringLiteral("c-small"), shortRows);
        for (int row = 0; row < small.rowCount(); ++row) small.data(small.index(row), MessageModel::RichTextRole);
        QCOMPARE(small.richTextCacheCountForTesting(), qsizetype(1500));
        const QString before = small.data(small.index(7), MessageModel::RichTextRole).toString();
        const QString seventh = small.data(small.index(7), MessageModel::IdRole).toString();
        small.setMessageExtra(QStringLiteral("c-small"), seventh, QStringLiteral("www.other-7.test"), {});
        QVERIFY(small.data(small.index(7), MessageModel::RichTextRole).toString().contains(QStringLiteral("www.other-7.test")));
        small.setMessageExtra(QStringLiteral("c-small"), seventh, QStringLiteral("www.short-7.test"), {});
        QCOMPARE(small.data(small.index(7), MessageModel::RichTextRole).toString(), before);
        const qsizetype linkCost = small.richTextCacheCostForTesting();
        small.setMessageExtra(QStringLiteral("c-small"), seventh, QStringLiteral("fixture plain text without a link").repeated(20), {});
        QCOMPARE(small.data(small.index(7), MessageModel::RichTextRole).toString(), QString());
        QVERIFY(small.richTextCacheCostForTesting() < linkCost);
    }

    void testMessageModelActiveIndexAndTargetedPollData() {
        MessageModel model;
        MessageItem p1; p1.id = "10"; p1.cliMsgId = "c10"; p1.setMessageType(MessageType::Poll); p1.text = QStringLiteral("Ăn gì?"); p1.ts = 100;
        p1.setPollData({{"poll_id", 77LL}, {"question", QStringLiteral("Ăn gì?")}});
        MessageItem m1; m1.id = "20"; m1.cliMsgId = "c20"; m1.text = "unread1"; m1.ts = 200;
        MessageItem m2; m2.id = "30"; m2.cliMsgId = "c30"; m2.text = "unread2"; m2.ts = 300;
        model.mergeMessages("g1", {p1, m1, m2});

        MessageItem p2; p2.id = "99"; p2.setMessageType(MessageType::Poll); p2.text = QStringLiteral("Uống gì?"); p2.ts = 100;
        p2.setPollData({{"poll_id", 77LL}, {"question", QStringLiteral("Uống gì?")}});
        model.mergeMessages("g2", {p2});

        model.loadConversation("g1");
        model.setPollData(77LL, {{"poll_id", 77LL}, {"question", QStringLiteral("Trưa nay ăn gì?")}, {"loaded", true}},
                          QStringLiteral("g1"));
        QCOMPARE(model.message("g1", "10").text, QStringLiteral("Trưa nay ăn gì?"));
        QCOMPARE(model.message("g2", "99").text, QStringLiteral("Uống gì?"));

        QCOMPARE(model.rowOfMessage("10"), 0);
        QCOMPARE(model.rowOfMessage("c20"), 1);
        QCOMPARE(model.getMessageById("30").value("text").toString(), QStringLiteral("unread2"));
        QVERIFY(model.contains("g1", "20"));

        model.setUnreadMarker("g1", 2);
        QCOMPARE(model.unreadMarkerRow(), 1);
        model.clearUnreadMarker();
        QCOMPARE(model.unreadMarkerRow(), -1);

        MessageItem temp;
        temp.id = "local-temp-1"; temp.cliMsgId = "cli-temp-1"; temp.senderId = "u-me"; temp.text = "temp";
        temp.isMine = true; temp.ts = 400;
        model.mergeMessages("g1", {temp});
        const QString localId = model.data(model.index(3), MessageModel::IdRole).toString();
        QCOMPARE(model.rowOfMessage(localId), 3);
        QCOMPARE(model.data(model.index(3), MessageModel::IsLocalRole).toBool(), true);
        QSignalSpy confirmSpy(&model, &QAbstractItemModel::dataChanged);
        model.confirmMessage("g1", localId, "40");
        QVERIFY(!confirmSpy.isEmpty());
        QVERIFY(confirmSpy.first().at(2).value<QList<int>>().contains(int(MessageModel::IsLocalRole)));
        QCOMPARE(model.data(model.index(3), MessageModel::IsLocalRole).toBool(), false);
        QCOMPARE(model.rowOfMessage(localId), -1);
        QCOMPARE(model.rowOfMessage("40"), 3);

        model.removeMessage("g1", "20");
        QCOMPARE(model.rowOfMessage("20"), -1);
        QCOMPARE(model.rowOfMessage("30"), 1);
        QCOMPARE(model.rowOfMessage("40"), 2);

        model.removeMessagesUpTo("g1", "10");
        QCOMPARE(model.rowOfMessage("10"), -1);
        QCOMPARE(model.rowOfMessage("30"), 0);

        model.loadConversation("g2");
        QCOMPARE(model.rowOfMessage("99"), 0);
        QCOMPARE(model.rowOfMessage("30"), -1);
        model.loadConversation("g1");
        QCOMPARE(model.rowOfMessage("30"), 0);
    }

    void testMessageItemPackingAndStringInterning() {
        const size_t expectedSize = 9 * sizeof(QString) + 2 * sizeof(qint64)
                                  + sizeof(QSharedDataPointer<MessageExtras>) + 16;
        QCOMPARE(sizeof(MessageItem), expectedSize);
        QVERIFY(sizeof(MessageItem) <= 272);
        const auto typeName = [](const QString& type) { return MessageItem::messageTypeName(MessageItem::parseMessageType(type)); };
        QCOMPARE(typeName(QStringLiteral("image")).constData(), typeName(QStringLiteral("image")).constData());
        QCOMPARE(typeName(QString()), QStringLiteral("text"));
        const auto statusName = [](const QString& status) { return MessageItem::statusName(MessageItem::parseStatus(status)); };
        QCOMPARE(statusName(QStringLiteral("seen")).constData(), statusName(QStringLiteral("seen")).constData());
        QVERIFY(statusName(QString()).isEmpty());
    }

    void testMessageModelMediaRunCap16() {
        MessageModel model;
        QVector<MessageItem> batch;
        batch.reserve(20);
        for (int i = 0; i < 20; ++i) {
            MessageItem m;
            m.id = QStringLiteral("img-%1").arg(i);
            m.senderId = QStringLiteral("u-1");
            m.setMessageType(MessageType::Image);
            m.setMediaUrl(QStringLiteral("https://cdn.example/%1.jpg").arg(i));
            m.ts = 1700000000000LL + i * 1000LL;
            batch.append(m);
        }
        model.mergeMessages(QStringLiteral("c-run"), batch);
        model.loadConversation(QStringLiteral("c-run"));
        QCOMPARE(model.rowCount(), 20);
        QCOMPARE(model.data(model.index(0), MessageModel::InMediaRunRole).toBool(), false);
        QCOMPARE(model.data(model.index(0), MessageModel::RunHeadRole).toBool(), true);
        QCOMPARE(model.data(model.index(0), MessageModel::MediaRunRole).toList().size(), 16);
        QCOMPARE(model.data(model.index(1), MessageModel::RunHeadRole).toBool(), false);
        QCOMPARE(model.data(model.index(15), MessageModel::InMediaRunRole).toBool(), true);
        QCOMPARE(model.data(model.index(15), MessageModel::RunHeadRole).toBool(), false);
        QCOMPARE(model.data(model.index(16), MessageModel::InMediaRunRole).toBool(), false);
        QCOMPARE(model.data(model.index(16), MessageModel::RunHeadRole).toBool(), true);
        QCOMPARE(model.data(model.index(16), MessageModel::MediaRunRole).toList().size(), 4);
        QCOMPARE(model.data(model.index(19), MessageModel::RunHeadRole).toBool(), false);
    }

    void testMediaRunPrependRefreshesWholeRun() {
        MessageModel model;
        auto image = [](int i) {
            MessageItem m;
            m.id = QStringLiteral("run-%1").arg(i);
            m.senderId = QStringLiteral("u-1");
            m.setMessageType(MessageType::Image);
            m.setMediaUrl(QStringLiteral("https://cdn.example/run-%1.jpg").arg(i));
            m.ts = 1700000000000LL + i * 1000LL;
            return m;
        };
        QVector<MessageItem> newer;
        for (int i = 10; i < 40; ++i) newer.append(image(i));
        model.mergeMessages(QStringLiteral("c-run2"), newer);
        model.loadConversation(QStringLiteral("c-run2"));
        QCOMPARE(model.rowCount(), 30);
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        QVector<MessageItem> older;
        for (int i = 0; i < 10; ++i) older.append(image(i));
        model.mergeMessages(QStringLiteral("c-run2"), older);
        QCOMPARE(model.rowCount(), 40);
        int maxRow = -1;
        for (const QList<QVariant>& args : std::as_const(changed)) {
            const QVector<int> roles = args.at(2).value<QVector<int>>();
            if (roles.contains(MessageModel::InMediaRunRole)) maxRow = qMax(maxRow, args.at(1).toModelIndex().row());
        }
        QCOMPARE(maxRow, 39);
        QCOMPARE(model.data(model.index(32), MessageModel::InMediaRunRole).toBool(), false);
        QCOMPARE(model.data(model.index(32), MessageModel::MediaRunRole).toList().size(), 8);
    }

    void testMediaRunFollowsCaptionInputs() {
        MessageModel model;
        const QString conv = QStringLiteral("c-caption");
        QVector<MessageItem> rows;
        for (int i = 0; i < 3; ++i) rows.append(runImage(i));
        rows[1].text = QStringLiteral("fixture-token");
        rows[1].setMediaUrl(QStringLiteral("fixture-token"));
        model.loadConversation(conv);
        model.mergeMessages(conv, rows);
        const QModelIndex mid = model.index(1);
        QCOMPARE(headRows(model), QStringLiteral("0"));
        QCOMPARE(model.data(mid, MessageModel::TextRole).toString(), QString());

        model.setMedia(conv, QStringLiteral("run-1"), QStringLiteral("https://cdn.example/run-1.jpg"));
        QCOMPARE(model.data(mid, MessageModel::TextRole).toString(), QStringLiteral("fixture-token"));
        QCOMPARE(headRows(model), QStringLiteral("0,1,2"));

        model.setAttachment(conv, QStringLiteral("run-1"), QString(), QStringLiteral("fixture-token"), 0);
        QCOMPARE(model.data(mid, MessageModel::TextRole).toString(), QString());
        QCOMPARE(headRows(model), QStringLiteral("0"));

        model.setMessageExtra(conv, QStringLiteral("run-1"), QStringLiteral("Fixture caption"), {});
        QCOMPARE(model.data(mid, MessageModel::TextRole).toString(), QStringLiteral("Fixture caption"));
        QCOMPARE(headRows(model), QStringLiteral("0,1,2"));

        MessageItem copy = model.message(conv, QStringLiteral("run-1"));
        copy.id = QStringLiteral("srv-run-1");
        copy.text.clear();
        model.mergeMessages(conv, {copy});
        QCOMPARE(model.rowOfMessage(QStringLiteral("srv-run-1")), 1);
        QCOMPARE(model.data(mid, MessageModel::TextRole).toString(), QString());
        QCOMPARE(headRows(model), QStringLiteral("0"));

        model.markRecalled(conv, QStringLiteral("srv-run-1"), QStringLiteral("Fixture recalled"));
        QCOMPARE(model.data(mid, MessageModel::TextRole).toString(), QStringLiteral("Fixture recalled"));
        QCOMPARE(headRows(model), QStringLiteral("0,1,2"));
    }

    void testMediaItemsIncludesPlayableVideoFiles() {
        MessageModel model;
        MessageItem vidFile;
        vidFile.id = QStringLiteral("f-mp4");
        vidFile.senderId = QStringLiteral("u-1");
        vidFile.setMessageType(MessageType::File);
        vidFile.text = QStringLiteral("clip.mp4");
        vidFile.setHref(QStringLiteral("https://cdn.example/clip.mp4"));
        vidFile.ts = 1700000001000LL;

        MessageItem movFile;
        movFile.id = QStringLiteral("f-mov");
        movFile.senderId = QStringLiteral("u-1");
        movFile.setMessageType(MessageType::File);
        movFile.text = QStringLiteral("attachment-1");
        movFile.setHref(QStringLiteral("https://cdn.example/video/sample.MOV?token=123"));
        movFile.ts = 1700000002000LL;

        MessageItem docFile;
        docFile.id = QStringLiteral("f-pdf");
        docFile.senderId = QStringLiteral("u-1");
        docFile.setMessageType(MessageType::File);
        docFile.text = QStringLiteral("notes.pdf");
        docFile.setHref(QStringLiteral("https://cdn.example/notes.pdf"));
        docFile.ts = 1700000003000LL;

        model.mergeMessages(QStringLiteral("c-vid"), {vidFile, movFile, docFile});
        model.loadConversation(QStringLiteral("c-vid"));
        const QVariantList items = model.mediaItems();
        QCOMPARE(items.size(), 2);
        QCOMPARE(items.at(0).toMap().value(QStringLiteral("msgId")).toString(), QStringLiteral("f-mp4"));
        QCOMPARE(items.at(0).toMap().value(QStringLiteral("isVideo")).toBool(), true);
        QCOMPARE(items.at(1).toMap().value(QStringLiteral("msgId")).toString(), QStringLiteral("f-mov"));
        QCOMPARE(items.at(1).toMap().value(QStringLiteral("isVideo")).toBool(), true);
    }

    void serverCallLogReplacesNearbyLocalPlaceholder() {
        MessageModel model;
        const qint64 t0 = 1795515000000LL;
        MessageItem oldLocal;
        oldLocal.id = QStringLiteral("local-call-%1").arg(t0 - 300000);
        oldLocal.senderId = QStringLiteral("me");
        oldLocal.isMine = true;
        oldLocal.setMessageType(MessageType::Call);
        oldLocal.text = QStringLiteral("Cuộc gọi thoại đi");
        oldLocal.ts = t0 - 300000;

        MessageItem recentLocal;
        recentLocal.id = QStringLiteral("local-call-%1").arg(t0);
        recentLocal.senderId = QStringLiteral("me");
        recentLocal.isMine = true;
        recentLocal.setMessageType(MessageType::Call);
        recentLocal.text = QStringLiteral("Cuộc gọi video đi đã hủy");
        recentLocal.ts = t0;

        model.mergeMessages(QStringLiteral("c-call"), {oldLocal, recentLocal});
        model.loadConversation(QStringLiteral("c-call"));
        QCOMPARE(model.rowCount(), 2);

        MessageItem serverCall;
        serverCall.id = QStringLiteral("8524449999001");
        serverCall.cliMsgId = QStringLiteral("1795515002000");
        serverCall.senderId = QStringLiteral("me");
        serverCall.isMine = true;
        serverCall.setMessageType(MessageType::Call);
        serverCall.text = QStringLiteral("Cuộc gọi video đi");
        serverCall.ts = t0 + 2000;
        serverCall.setExtra({{QStringLiteral("video"), true}, {QStringLiteral("outgoing"), true}, {QStringLiteral("seconds"), 5}});

        model.mergeMessages(QStringLiteral("c-call"), {serverCall});
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0), MessageModel::IdRole).toString(), oldLocal.id);
        QCOMPARE(model.data(model.index(1), MessageModel::IdRole).toString(), serverCall.id);
        QCOMPARE(model.data(model.index(1), MessageModel::TextRole).toString(), serverCall.text);
        QVERIFY(model.contains(QStringLiteral("c-call"), serverCall.id));
        QVERIFY(!model.contains(QStringLiteral("c-call"), recentLocal.id));

        MessageItem groupStart;
        groupStart.id = QStringLiteral("gcall-start-%1-abcd").arg(t0 + 10000);
        groupStart.senderId = QStringLiteral("me");
        groupStart.isMine = true;
        groupStart.setMessageType(MessageType::Call);
        groupStart.text = QStringLiteral("Cuộc gọi nhóm đi");
        groupStart.ts = t0 + 10000;
        groupStart.setExtra({{QStringLiteral("video"), true}, {QStringLiteral("outgoing"), true}, {QStringLiteral("group"), true}});

        model.mergeMessages(QStringLiteral("g-call"), {groupStart});
        model.loadConversation(QStringLiteral("g-call"));
        QCOMPARE(model.rowCount(), 1);

        MessageItem serverGroupCall;
        serverGroupCall.id = QStringLiteral("8524449999002");
        serverGroupCall.cliMsgId = QStringLiteral("1795515012000");
        serverGroupCall.senderId = QStringLiteral("me");
        serverGroupCall.isMine = true;
        serverGroupCall.setMessageType(MessageType::Call);
        serverGroupCall.text = QStringLiteral("Cuộc gọi nhóm đi");
        serverGroupCall.ts = t0 + 12000;
        serverGroupCall.setExtra({{QStringLiteral("video"), false}, {QStringLiteral("outgoing"), true}, {QStringLiteral("group"), true}});

        model.mergeMessages(QStringLiteral("g-call"), {serverGroupCall});
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), MessageModel::IdRole).toString(), serverGroupCall.id);
        QVERIFY(!model.contains(QStringLiteral("g-call"), groupStart.id));
    }

    void testUpdateProfileReportsRealChanges() {
        ConversationModel model;
        ConversationItem item;
        item.id = QStringLiteral("c-new");
        item.name = QStringLiteral("Fixture New");
        model.setConversations({item});

        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        QVERIFY(!model.updateProfile(QStringLiteral("c-new"), QStringLiteral("Fixture New"), QString()));
        QCOMPARE(changed.count(), 0);

        QVERIFY(!model.updateProfile(QStringLiteral("c-missing"), QStringLiteral("Fixture Missing"), QString()));
        QCOMPARE(changed.count(), 0);

        QVERIFY(model.updateProfile(QStringLiteral("c-new"), QStringLiteral("Fixture Renamed"), QString()));
        QCOMPARE(changed.count(), 1);
        QVERIFY(changed.first().at(2).value<QList<int>>().contains(ConversationModel::NameRole));
        QCOMPARE(model.data(model.index(0), ConversationModel::NameRole).toString(), QStringLiteral("Fixture Renamed"));
    }

    void testSetMutedTouchesOnlyMuteRole() {
        ConversationModel model;
        ConversationItem pinned;
        pinned.id = QStringLiteral("c-pin");
        pinned.name = QStringLiteral("Fixture Pinned");
        pinned.isPinned = true;
        pinned.lastTs = 100;
        ConversationItem recent;
        recent.id = QStringLiteral("c-a");
        recent.name = QStringLiteral("Fixture Recent");
        recent.lastTs = 300;
        ConversationItem older;
        older.id = QStringLiteral("c-b");
        older.name = QStringLiteral("Fixture Older");
        older.lastTs = 200;
        model.setConversations({pinned, recent, older});
        QCOMPARE(convIdAt(model, 0), QStringLiteral("c-pin"));
        QCOMPARE(convIdAt(model, 1), QStringLiteral("c-a"));
        QCOMPARE(convIdAt(model, 2), QStringLiteral("c-b"));

        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        model.setMuted(QStringLiteral("c-pin"), true);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(resets.count(), 0);
        const QList<int> roles = changed.first().at(2).value<QList<int>>();
        QCOMPARE(roles, (QList<int>{ConversationModel::IsMutedRole, ConversationModel::RowDataRole}));
        QCOMPARE(convIdAt(model, 0), QStringLiteral("c-pin"));
        QCOMPARE(convIdAt(model, 1), QStringLiteral("c-a"));
        QCOMPARE(convIdAt(model, 2), QStringLiteral("c-b"));
        QVERIFY(model.data(model.index(0), ConversationModel::IsMutedRole).toBool());

        model.setMuted(QStringLiteral("c-pin"), true);
        QCOMPARE(changed.count(), 1);
    }

    void testConversationIdLookupAcrossUpdatesAndFilter() {
        ConversationModel model;
        const QStringList names{QStringLiteral("Fixture Chat A"), QStringLiteral("Fixture Chat B"),
                                QStringLiteral("Fixture Chat C"), QStringLiteral("Fixture Chat D")};
        QVector<ConversationItem> items;
        for (int i = 0; i < names.size(); ++i) {
            ConversationItem item;
            item.id = QStringLiteral("c-%1").arg(i + 1);
            item.name = names.at(i);
            item.lastTs = 400 - i * 100;
            items.append(item);
        }
        model.setConversations(items);
        QCOMPARE(model.rowCount(), 4);
        QCOMPARE(convIdAt(model, 0), QStringLiteral("c-1"));
        QCOMPARE(convIdAt(model, 3), QStringLiteral("c-4"));

        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
        QSignalSpy moved(&model, &QAbstractItemModel::rowsMoved);

        QVERIFY(model.updateProfile(QStringLiteral("c-2"), QStringLiteral("Fixture Renamed B"), QString()));
        model.setMuted(QStringLiteral("c-2"), true);
        model.setDraft(QStringLiteral("c-2"), QStringLiteral("Fixture draft"));
        model.setTyping(QStringLiteral("c-4"), true);
        model.setSenderPrefix(QStringLiteral("c-4"), QStringLiteral("Fixture Sender"));
        QVERIFY(model.updateProfile(QStringLiteral("c-4"), QString(), QStringLiteral("fixture://avatar/c-4"), 3));

        QCOMPARE(model.rowCount(), 4);
        QCOMPARE(resets.count(), 0);
        QCOMPARE(inserted.count(), 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(moved.count(), 0);
        QList<int> changedRows;
        for (int i = 0; i < changed.count(); ++i) changedRows.append(changed.at(i).at(0).value<QModelIndex>().row());
        QCOMPARE(changedRows, (QList<int>{1, 1, 1, 3, 3, 3}));

        QCOMPARE(model.data(model.index(0), ConversationModel::NameRole).toString(), QStringLiteral("Fixture Chat A"));
        QCOMPARE(model.data(model.index(1), ConversationModel::NameRole).toString(), QStringLiteral("Fixture Renamed B"));
        QVERIFY(model.data(model.index(1), ConversationModel::IsMutedRole).toBool());
        QCOMPARE(model.data(model.index(1), ConversationModel::DraftRole).toString(), QStringLiteral("Fixture draft"));
        QVERIFY(!model.data(model.index(2), ConversationModel::IsMutedRole).toBool());
        QVERIFY(model.data(model.index(3), ConversationModel::IsTypingRole).toBool());
        QCOMPARE(model.data(model.index(3), ConversationModel::SenderPrefixRole).toString(), QStringLiteral("Fixture Sender"));
        QCOMPARE(model.data(model.index(3), ConversationModel::AvatarUrlRole).toString(), QStringLiteral("fixture://avatar/c-4"));
        QCOMPARE(model.data(model.index(3), ConversationModel::MemberCountRole).toInt(), 3);

        changed.clear();
        model.setSearchFilter(QStringLiteral("renamed"));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(convIdAt(model, 0), QStringLiteral("c-2"));
        QCOMPARE(resets.count(), 0);

        model.setMuted(QStringLiteral("c-1"), false);
        model.setTyping(QStringLiteral("c-2"), true);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.first().at(0).value<QModelIndex>().row(), 0);
        QVERIFY(model.data(model.index(0), ConversationModel::IsTypingRole).toBool());
        QCOMPARE(model.data(model.index(0), ConversationModel::TypingNameRole).toString(), QString());

        changed.clear();
        model.setTyping(QStringLiteral("c-2"), true, QStringLiteral("Fixture Member"));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(model.data(model.index(0), ConversationModel::TypingNameRole).toString(), QStringLiteral("Fixture Member"));
        model.setTyping(QStringLiteral("c-2"), true, QStringLiteral("Fixture Member"));
        QCOMPARE(changed.count(), 1);
        model.setTyping(QStringLiteral("c-2"), false, QStringLiteral("Fixture Member"));
        QCOMPARE(changed.count(), 2);
        QVERIFY(!model.data(model.index(0), ConversationModel::IsTypingRole).toBool());
        QCOMPARE(model.data(model.index(0), ConversationModel::TypingNameRole).toString(), QString());

        changed.clear();
        model.setSearchFilter(QString());
        QCOMPARE(model.rowCount(), 4);
        QCOMPARE(convIdAt(model, 0), QStringLiteral("c-1"));
        QCOMPARE(convIdAt(model, 1), QStringLiteral("c-2"));
        QCOMPARE(convIdAt(model, 2), QStringLiteral("c-3"));
        QCOMPARE(convIdAt(model, 3), QStringLiteral("c-4"));

        model.recordMessage(QStringLiteral("c-4"), QStringLiteral("Fixture preview"), QString(), 500, false);
        QCOMPARE(moved.count(), 1);
        QCOMPARE(model.rowCount(), 4);
        QCOMPARE(convIdAt(model, 0), QStringLiteral("c-4"));
        QCOMPARE(convIdAt(model, 1), QStringLiteral("c-1"));
        QCOMPARE(convIdAt(model, 2), QStringLiteral("c-2"));
        QCOMPARE(convIdAt(model, 3), QStringLiteral("c-3"));

        changed.clear();
        inserted.clear();
        removed.clear();
        model.setMuted(QStringLiteral("c-2"), false);
        model.setDraft(QStringLiteral("c-3"), QStringLiteral("Fixture draft 3"));
        model.setTyping(QStringLiteral("c-4"), false);
        QCOMPARE(changed.count(), 3);
        QCOMPARE(changed.at(0).at(0).value<QModelIndex>().row(), 2);
        QCOMPARE(changed.at(1).at(0).value<QModelIndex>().row(), 3);
        QCOMPARE(changed.at(2).at(0).value<QModelIndex>().row(), 0);
        QVERIFY(!model.data(model.index(0), ConversationModel::IsTypingRole).toBool());
        QCOMPARE(model.data(model.index(3), ConversationModel::DraftRole).toString(), QStringLiteral("Fixture draft 3"));
        QCOMPARE(resets.count(), 0);
        QCOMPARE(inserted.count(), 0);
        QCOMPARE(removed.count(), 0);
    }

    void testMediaRunCacheSurvivesTextInsert() {
        MessageModel model;
        const QString conv = QStringLiteral("c-run-cache");
        loadImageRun(model, conv, 40);
        QCOMPARE(model.rowCount(), 40);
        QCOMPARE(headRows(model), QStringLiteral("0,16,32"));
        QCOMPARE(model.data(model.index(0), MessageModel::MediaRunRole).toList().size(), 16);
        QCOMPARE(model.data(model.index(32), MessageModel::MediaRunRole).toList().size(), 8);

        MessageItem caption;
        caption.id = QStringLiteral("run-text");
        caption.senderId = QStringLiteral("u-new");
        caption.setMessageType(MessageType::Text);
        caption.text = QStringLiteral("Fixture caption");
        caption.ts = runBaseMs() + 19500;
        model.mergeMessages(conv, {caption});
        QCOMPARE(model.rowCount(), 41);
        QCOMPARE(model.data(model.index(20), MessageModel::IdRole).toString(), QStringLiteral("run-text"));
        QCOMPARE(headRows(model), QStringLiteral("0,16,20,21,37"));
        QCOMPARE(model.data(model.index(16), MessageModel::MediaRunRole).toList().size(), 4);
        QCOMPARE(model.data(model.index(21), MessageModel::MediaRunRole).toList().size(), 16);

        MessageModel fresh;
        loadFreshCopy(model, conv, 0, fresh);
        compareRows(model, fresh);
    }

    void testMediaRunCacheSurvivesRemoveInsideRun() {
        MessageModel model;
        const QString conv = QStringLiteral("c-run-cache");
        loadImageRun(model, conv, 40);
        QCOMPARE(headRows(model), QStringLiteral("0,16,32"));

        model.removeMessage(conv, QStringLiteral("run-5"));
        QCOMPARE(model.rowCount(), 39);
        QCOMPARE(headRows(model), QStringLiteral("0,16,32"));
        QCOMPARE(model.data(model.index(0), MessageModel::MediaRunRole).toList().size(), 16);

        MessageModel fresh;
        loadFreshCopy(model, conv, 0, fresh);
        compareRows(model, fresh);
    }

    void testMediaRunCacheSplitsOnRecall() {
        MessageModel model;
        const QString conv = QStringLiteral("c-run-cache");
        loadImageRun(model, conv, 40);

        model.markRecalled(conv, QStringLiteral("run-5"), QStringLiteral("Fixture recalled"));
        QCOMPARE(headRows(model), QStringLiteral("0,5,6,22,38"));
        QCOMPARE(model.data(model.index(4), MessageModel::InMediaRunRole).toBool(), true);
        QCOMPARE(model.data(model.index(0), MessageModel::MediaRunRole).toList().size(), 5);
        QCOMPARE(model.data(model.index(5), MessageModel::MediaRunRole).toList().size(), 0);
        QCOMPARE(model.data(model.index(6), MessageModel::MediaRunRole).toList().size(), 16);

        MessageModel fresh;
        loadFreshCopy(model, conv, 0, fresh);
        compareRows(model, fresh);
    }

    void testUnreadMarkerInvalidatesRunCache() {
        MessageModel model;
        const QString conv = QStringLiteral("c-run-cache");
        loadImageRun(model, conv, 40);

        model.setUnreadMarker(conv, 5);
        QCOMPARE(model.unreadMarkerRow(), 35);
        QCOMPARE(headRows(model), QStringLiteral("0,16,32,35,36"));
        MessageModel marked;
        loadFreshCopy(model, conv, 5, marked);
        compareRows(model, marked);

        model.clearUnreadMarker();
        QCOMPARE(model.unreadMarkerRow(), -1);
        QCOMPARE(headRows(model), QStringLiteral("0,16,32"));
        MessageModel cleared;
        loadFreshCopy(model, conv, 0, cleared);
        compareRows(model, cleared);
    }

    void testQuoteChangeInvalidatesRunCache() {
        MessageModel model;
        const QString conv = QStringLiteral("c-run-cache");
        loadImageRun(model, conv, 40);

        MessageItem quoted;
        quoted.id = QStringLiteral("srv-run-10");
        quoted.cliMsgId = QStringLiteral("cli-run-10");
        quoted.senderId = QStringLiteral("u-new");
        quoted.setMessageType(MessageType::Image);
        quoted.setMediaUrl(QStringLiteral("https://cdn.example/run-10.jpg"));
        quoted.setQuoteMsgId(QStringLiteral("run-3"));
        quoted.setQuoteSender(QStringLiteral("Fixture Sender"));
        quoted.setQuoteText(QStringLiteral("Fixture quoted"));
        quoted.ts = runBaseMs() + 10000;
        model.mergeMessages(conv, {quoted});
        QCOMPARE(model.rowCount(), 40);
        QCOMPARE(model.data(model.index(10), MessageModel::IdRole).toString(), QStringLiteral("srv-run-10"));
        QCOMPARE(headRows(model), QStringLiteral("0,10,11,27"));

        MessageModel fresh;
        loadFreshCopy(model, conv, 0, fresh);
        compareRows(model, fresh);
    }

    void testPollUpdateKeepsRunCacheConsistent() {
        MessageModel model;
        const QString conv = QStringLiteral("c-run-cache");
        loadImageRun(model, conv, 40);

        MessageItem poll;
        poll.id = QStringLiteral("run-poll");
        poll.senderId = QStringLiteral("u-new");
        poll.setMessageType(MessageType::Poll);
        poll.text = QStringLiteral("Fixture question");
        poll.setPollData({{"poll_id", 77LL}, {"question", QStringLiteral("Fixture question")}});
        poll.ts = runBaseMs() + 20500;
        model.mergeMessages(conv, {poll});
        QCOMPARE(model.rowCount(), 41);
        QCOMPARE(headRows(model), QStringLiteral("0,16,21,22,38"));

        model.setPollData(77LL, {{"poll_id", 77LL}, {"question", QStringLiteral("Fixture updated question")}}, conv);
        QCOMPARE(model.data(model.index(21), MessageModel::TextRole).toString(), QStringLiteral("Fixture updated question"));
        QCOMPARE(headRows(model), QStringLiteral("0,16,21,22,38"));

        MessageModel fresh;
        loadFreshCopy(model, conv, 0, fresh);
        compareRows(model, fresh);
    }

    void testCloudItemsFilterSortGroupAndCounts() {
        const qint64 base = QDateTime(QDate(2026, 11, 2), QTime(9, 0)).toMSecsSinceEpoch();
        const QVector<SharedItem> items{
            cloudRow("m1", SharedKind::Media, "alpha photo", "https://img.test/a.jpg", base, 300),
            cloudRow("m2", SharedKind::File, "gamma.pdf", "https://files.test/g", base - 86400000LL, 5000),
            cloudRow("m3", SharedKind::Link, "beta note", "https://example.test/beta", base + 1000, 0),
            cloudRow("m4", SharedKind::File, "delta.txt", "https://files.test/d", base - 2000, 100),
        };
        CloudItemsModel model([&items](const QString& kind) { return cloudRowsOf(items, kind); });
        auto rowIds = [&model]() {
            QStringList ids;
            for (int row = 0; row < model.rowCount(); ++row) {
                ids.append(model.data(model.index(row), CloudItemsModel::MsgIdRole).toString());
            }
            return ids.join(QLatin1Char(','));
        };

        model.refresh();
        QCOMPARE(rowIds(), QStringLiteral("m3,m1,m4,m2"));
        QCOMPARE(model.tabCounts(), (QList<int>{4, 1, 0, 2, 1, 0, 0, 0}));
        QVERIFY(model.groupedByDay());
        QCOMPARE(model.data(model.index(0), CloudItemsModel::DayKeyRole).toString(), QStringLiteral("2026-11-02"));
        QCOMPARE(model.data(model.index(3), CloudItemsModel::DayKeyRole).toString(), QStringLiteral("2026-11-01"));
        QCOMPARE(model.data(model.index(0), CloudItemsModel::ItemTypeRole).toString(), QStringLiteral("link"));
        QCOMPARE(model.data(model.index(1), CloudItemsModel::TimeTextRole).toString(), QStringLiteral("02/11/2026 09:00"));

        model.setSearchText(QStringLiteral("  BETA "));
        QCOMPARE(rowIds(), QStringLiteral("m3"));
        model.setSearchText(QStringLiteral("files.test"));
        QCOMPARE(rowIds(), QStringLiteral("m4,m2"));
        model.setSearchText(QStringLiteral("PHÓTO"));
        QCOMPARE(rowIds(), QStringLiteral("m1"));
        model.setSearchText(QString());

        model.setSortMode(1);
        QCOMPARE(rowIds(), QStringLiteral("m2,m4,m1,m3"));
        model.setSortMode(2);
        QCOMPARE(rowIds(), QStringLiteral("m1,m3,m4,m2"));
        QVERIFY(!model.groupedByDay());
        QCOMPARE(model.data(model.index(0), CloudItemsModel::DayKeyRole).toString(), QString());
        model.setSortMode(3);
        QCOMPARE(rowIds(), QStringLiteral("m2,m1,m4,m3"));

        model.setSortMode(0);
        model.setActiveTab(1);
        QCOMPARE(rowIds(), QStringLiteral("m1"));
        QCOMPARE(model.sourceCount(), 1);
        QCOMPARE(model.tabCounts(), (QList<int>{4, 1, 0, 2, 1, 0, 0, 0}));
        model.setActiveTab(0);

        model.toggleSelected(QStringLiteral("m1"));
        model.toggleSelected(QStringLiteral("m2"));
        QCOMPARE(model.selectedIds(), (QStringList{QStringLiteral("m1"), QStringLiteral("m2")}));
        QVERIFY(model.data(model.index(1), CloudItemsModel::PickedRole).toBool());
        model.prepareMenu(QStringLiteral("m1"));
        QCOMPARE(model.menuTargets(), (QStringList{QStringLiteral("m1"), QStringLiteral("m2")}));
        model.prepareMenu(QStringLiteral("m3"));
        QCOMPARE(model.menuTargets(), (QStringList{QStringLiteral("m3")}));

        model.setActiveTab(1);
        QCOMPARE(model.selectedIds(), (QStringList{QStringLiteral("m1")}));
        model.toggleSelected(QStringLiteral("m1"));
        QCOMPARE(model.selectedCount(), 0);
    }

    void testCloudItemsOpenAndClick() {
        const QVector<SharedItem> items{
            cloudRow("l1", SharedKind::Link, "page", "https://example.test/page", 7000, 0),
            cloudRow("l2", SharedKind::Link, "empty", "", 6000, 0),
            cloudRow("b1", SharedKind::Bank, "card", "", 5000, 0),
            cloudRow("f1", SharedKind::File, "report.pdf", "https://example.test/report", 4000, 70),
        };
        CloudItemsModel model([&items](const QString& kind) { return cloudRowsOf(items, kind); });
        QSignalSpy links(&model, &CloudItemsModel::linkPicked);
        QSignalSpy files(&model, &CloudItemsModel::filePicked);
        QSignalSpy messages(&model, &CloudItemsModel::messagePicked);
        model.refresh();
        for (int row = -1; row <= model.rowCount(); ++row) model.open(row);
        QCOMPARE(links.count(), 1);
        QCOMPARE(links.at(0), (QVariantList{QStringLiteral("https://example.test/page"), QStringLiteral("page")}));
        QCOMPARE(messages.count(), 1);
        QCOMPARE(messages.at(0).at(0).toString(), QStringLiteral("b1"));
        QCOMPARE(files.count(), 1);
        QCOMPARE(files.at(0), (QVariantList{QStringLiteral("https://example.test/report"), QStringLiteral("report.pdf")}));

        model.click(3);
        QCOMPARE(files.count(), 2);
        QCOMPARE(model.selectedCount(), 0);
        model.toggleSelected(QStringLiteral("l1"));
        model.click(3);
        QCOMPARE(files.count(), 2);
        QCOMPARE(model.selectedIds(), (QStringList{QStringLiteral("l1"), QStringLiteral("f1")}));
    }

    void testCloudItemsVideoVoiceFiltersAndDrop() {
        QVector<SharedItem> items{
            cloudRow("p1", SharedKind::Media, "photo one", "https://media.test/p1", 5000, 10),
            cloudRow("v1", SharedKind::Video, "clip một", "https://media.test/v1", 4000, 900),
            cloudRow("v2", SharedKind::Video, "clip two", "https://media.test/v2", 3000, 300),
            cloudRow("a1", SharedKind::Voice, "Tin nhắn thoại", "https://media.test/a1", 2000, 40),
            cloudRow("f1", SharedKind::File, "report.pdf", "https://media.test/f1", 1000, 70),
        };
        CloudItemsModel model([&items](const QString& kind) { return cloudRowsOf(items, kind); });
        auto rowIds = [&model]() {
            QStringList ids;
            for (int row = 0; row < model.rowCount(); ++row) {
                ids.append(model.data(model.index(row), CloudItemsModel::MsgIdRole).toString());
            }
            return ids.join(QLatin1Char(','));
        };

        model.refresh();
        QCOMPARE(model.tabCounts(), (QList<int>{5, 1, 2, 1, 0, 1, 0, 0}));
        model.setActiveTab(2);
        QCOMPARE(rowIds(), QStringLiteral("v1,v2"));
        model.setSearchText(QStringLiteral("MOT"));
        QCOMPARE(rowIds(), QStringLiteral("v1"));
        model.setSearchText(QString());
        model.setActiveTab(5);
        QCOMPARE(rowIds(), QStringLiteral("a1"));
        model.setSearchText(QStringLiteral("nhan thoai"));
        QCOMPARE(rowIds(), QStringLiteral("a1"));
        model.setSearchText(QString());

        model.setActiveTab(0);
        model.setSortMode(4);
        QCOMPARE(rowIds(), QStringLiteral("p1,a1,f1,v2,v1"));
        model.setSortMode(3);
        QCOMPARE(rowIds(), QStringLiteral("v1,v2,f1,a1,p1"));
        model.setSortMode(0);

        model.toggleSelected(QStringLiteral("v1"));
        model.toggleSelected(QStringLiteral("a1"));
        model.prepareMenu(QStringLiteral("v1"));
        QCOMPARE(model.menuCount(), 2);
        items.removeIf([](const SharedItem& row) { return row.id == QLatin1String("v1") || row.id == QLatin1String("a1"); });
        model.dropItems({QStringLiteral("v1"), QStringLiteral("a1")});
        QCOMPARE(rowIds(), QStringLiteral("p1,v2,f1"));
        QCOMPARE(model.sourceCount(), 3);
        QCOMPARE(model.tabCounts(), (QList<int>{3, 1, 1, 1, 0, 0, 0, 0}));
        QCOMPARE(model.selectedCount(), 0);
        QCOMPARE(model.menuCount(), 0);

        model.setActiveTab(2);
        QCOMPARE(rowIds(), QStringLiteral("v2"));
        items.removeIf([](const SharedItem& row) { return row.id == QLatin1String("v2"); });
        model.dropItems({QStringLiteral("v2")});
        QCOMPARE(model.count(), 0);
        QCOMPARE(model.tabCounts(), (QList<int>{2, 1, 0, 1, 0, 0, 0, 0}));
        model.refresh();
        QCOMPARE(model.tabCounts(), (QList<int>{2, 1, 0, 1, 0, 0, 0, 0}));

        model.setActiveTab(0);
        model.toggleSelected(QStringLiteral("p1"));
        model.dropItems({QStringLiteral("missing")});
        QCOMPARE(model.selectedCount(), 1);
        model.clearSelection();
        QCOMPARE(model.selectedCount(), 0);
        QCOMPARE(rowIds(), QStringLiteral("p1,f1"));
    }

    void testDenseHashMapAndSet() {
        StringMap<int> map;
        QCOMPARE(denseValue(map, QStringLiteral("missing"), -1), -1);
        map.insert_or_assign(QStringLiteral("alpha"), 1);
        map.insert_or_assign(QStringLiteral("beta"), 2);
        QCOMPARE(denseValue(map, QStringLiteral("alpha"), -1), 1);
        QCOMPARE(denseValue(map, QStringLiteral("beta"), -1), 2);
        QVERIFY(map.contains(QStringView(QStringLiteral("alpha"))));
        map.insert_or_assign(QStringLiteral("alpha"), 42);
        QCOMPARE(denseValue(map, QStringLiteral("alpha"), -1), 42);
        QCOMPARE(map.erase(QStringLiteral("alpha")), size_t(1));
        QCOMPARE(denseValue(map, QStringLiteral("alpha"), -1), -1);

        for (int i = 0; i < 500; ++i) {
            map.insert_or_assign(QStringLiteral("k-%1").arg(i), i * 3);
        }
        map.rehash(1024);
        QCOMPARE(denseValue(map, QStringLiteral("beta"), -1), 2);
        for (int i = 0; i < 500; ++i) {
            QCOMPARE(denseValue(map, QStringLiteral("k-%1").arg(i), -1), i * 3);
        }

        StringSet set;
        for (int i = 0; i < 500; ++i) {
            set.insert(QStringLiteral("s-%1").arg(i));
        }
        set.rehash(1024);
        for (int i = 0; i < 500; ++i) {
            const QString key = QStringLiteral("s-%1").arg(i);
            QVERIFY(set.contains(key));
            QVERIFY(set.contains(QStringView(key)));
        }
        for (int i = 0; i < 250; ++i) {
            QCOMPARE(set.erase(QStringLiteral("s-%1").arg(i)), size_t(1));
        }
        QCOMPARE(int(set.size()), 250);
        for (int i = 0; i < 250; ++i) {
            QVERIFY(!set.contains(QStringLiteral("s-%1").arg(i)));
            QVERIFY(set.contains(QStringLiteral("s-%1").arg(i + 250)));
        }
    }

    void testMessageSplitterMeasuresUtf8Bytes() {
        QCOMPARE(MessageSplitter::utf8Length(u"a"), 1);
        QCOMPARE(MessageSplitter::utf8Length(QStringLiteral("é")), 2);
        QCOMPARE(MessageSplitter::utf8Length(QStringLiteral("ế")), 3);
        QCOMPARE(MessageSplitter::utf8Length(QStringLiteral("😀")), 4);
        const QJsonArray styles{QJsonObject{{"start", 0}, {"len", 1}, {"st", "b"}}};
        QVERIFY(MessageSplitter::wireSize(QStringLiteral("a"), styles) > 1);
        QVERIFY(MessageSplitter::fitsOneMessage(QString(3000, QLatin1Char('a')), {}));
        QVERIFY(!MessageSplitter::fitsOneMessage(QString(3001, QLatin1Char('a')), {}));
    }

    void testMessageSplitterKeepsShortTextWhole() {
        const QJsonArray mentions{QJsonObject{{"uid", "u1"}, {"pos", 0}, {"len", 3}}};
        const QJsonArray styles{QJsonObject{{"start", 4}, {"len", 4}, {"st", "i"}}};
        const auto pieces = MessageSplitter::split(QStringLiteral("@An chào bạn"), mentions, styles);
        QCOMPARE(pieces.size(), 1);
        QCOMPARE(pieces.at(0).text, QStringLiteral("@An chào bạn"));
        QCOMPARE(pieces.at(0).mentions, mentions);
        QCOMPARE(pieces.at(0).styles, styles);
    }

    void testMessageSplitterPrefersWholeLines() {
        QStringList lines;
        for (int i = 0; i < 120; ++i) lines << QStringLiteral("dòng %1 ").arg(i) + QString(40, QLatin1Char('x'));
        const QString text = lines.join(QLatin1Char('\n'));
        const auto pieces = MessageSplitter::split(text, {}, {});
        QVERIFY(pieces.size() > 1);
        QStringList rejoined;
        for (const auto& piece : pieces) {
            QVERIFY(MessageSplitter::utf8Length(piece.text) <= MessageSplitter::kMaxWireBytes);
            QVERIFY(piece.text.startsWith(QStringLiteral("dòng ")));
            QVERIFY(piece.text.endsWith(QString(40, QLatin1Char('x'))));
            rejoined << piece.text;
        }
        QCOMPARE(rejoined.join(QLatin1Char('\n')), text);
    }

    void testMessageSplitterCutsLongLineBetweenWords() {
        QStringList words;
        for (int i = 0; i < 900; ++i) words << QStringLiteral("tiếng%1").arg(i % 10);
        const QString text = words.join(QLatin1Char(' '));
        const auto pieces = MessageSplitter::split(text, {}, {});
        QVERIFY(pieces.size() > 1);
        QStringList rejoined;
        for (const auto& piece : pieces) {
            QVERIFY(MessageSplitter::utf8Length(piece.text) <= MessageSplitter::kMaxWireBytes);
            QVERIFY(piece.text.startsWith(QStringLiteral("tiếng")));
            QVERIFY(piece.text.back().isDigit());
            rejoined << piece.text;
        }
        QCOMPARE(rejoined.join(QLatin1Char(' ')), text);
    }

    void testMessageSplitterKeepsMentionsAndGraphemesWhole() {
        const QString family = QStringLiteral("👨‍👩‍👧");
        QString emojis;
        for (int i = 0; i < 400; ++i) emojis += family;
        const auto emojiPieces = MessageSplitter::split(emojis, {}, {});
        QVERIFY(emojiPieces.size() > 1);
        for (const auto& piece : emojiPieces) {
            QCOMPARE(piece.text.size() % family.size(), 0);
            QVERIFY(piece.text.startsWith(family));
        }

        const QString name = QStringLiteral("@Người Dùng");
        const int pos = 2960;
        const QString text = QString(pos, QLatin1Char('a')) + name + QString(200, QLatin1Char('b'));
        const QJsonArray mentions{QJsonObject{{"uid", "u1"}, {"pos", pos}, {"len", int(name.size())}}};
        const QJsonArray styles{QJsonObject{{"start", 0}, {"len", int(text.size())}, {"st", "b"}}};
        const auto pieces = MessageSplitter::split(text, mentions, styles);
        QCOMPARE(pieces.size(), 2);
        QVERIFY(pieces.at(0).mentions.isEmpty());
        QCOMPARE(pieces.at(1).mentions.size(), 1);
        const QJsonObject moved = pieces.at(1).mentions.at(0).toObject();
        QCOMPARE(pieces.at(1).text.mid(moved.value("pos").toInt(), moved.value("len").toInt()), name);
        for (const auto& piece : pieces) {
            QVERIFY(MessageSplitter::wireSize(piece.text, piece.styles) <= MessageSplitter::kMaxWireBytes);
            QCOMPARE(piece.styles.size(), 1);
            const QJsonObject st = piece.styles.at(0).toObject();
            QCOMPARE(st.value("start").toInt(), 0);
            QCOMPARE(st.value("len").toInt(), int(piece.text.size()));
        }
    }

    void testStyledHtmlSplitsCommaJoinedStyles() {
        const QString text = QStringLiteral("Xin chào\nmục một");
        const QVariantList styles{
            QVariantMap{{"start", 0}, {"len", 8}, {"st", "b,i,c_db342e,f_18"}},
            QVariantMap{{"start", 9}, {"len", 7}, {"st", "lst_1,u"}},
        };
        const QString html = MessageModel::styledHtml(text, {}, styles);
        QVERIFY(html.contains(QStringLiteral("<b>")));
        QVERIFY(html.contains(QStringLiteral("<i>")));
        QVERIFY(html.contains(QStringLiteral("color:#db342e")));
        QVERIFY(html.contains(QStringLiteral("font-size:")));
        QVERIFY(html.contains(QStringLiteral("<u>")));
        QVERIFY(html.contains(QStringLiteral("• ")));
    }

    void testLatestOwnMessageIdAtOrBeforeInMessageModel() {
        MessageModel model;
        const QString convId = QStringLiteral("conv-1");
        auto makeMsg = [](const QString& id, qint64 ts, bool isMine) {
            MessageItem m;
            m.id = id;
            m.cliMsgId = QStringLiteral("cli-") + id;
            m.senderId = isMine ? QStringLiteral("u-me") : QStringLiteral("u-peer");
            m.isMine = isMine;
            m.setMessageType(MessageType::Text);
            m.text = QStringLiteral("msg ") + id;
            m.ts = ts;
            return m;
        };
        model.mergeMessages(convId, {
            makeMsg(QStringLiteral("100"), 1000, true),
            makeMsg(QStringLiteral("101"), 1500, false),
            makeMsg(QStringLiteral("102"), 2000, true),
            makeMsg(QStringLiteral("103"), 2500, false),
            makeMsg(QStringLiteral("local-1"), 3000, true),
            makeMsg(QStringLiteral("nonnum-1"), 3500, true),
        });
        QCOMPARE(model.latestOwnMessageIdAtOrBefore(convId, 0), QString());
        QCOMPARE(model.latestOwnMessageIdAtOrBefore(convId, 999), QString());
        QCOMPARE(model.latestOwnMessageIdAtOrBefore(convId, 1000), QStringLiteral("100"));
        QCOMPARE(model.latestOwnMessageIdAtOrBefore(convId, 1500), QStringLiteral("100"));
        QCOMPARE(model.latestOwnMessageIdAtOrBefore(convId, 2000), QStringLiteral("102"));
        QCOMPARE(model.latestOwnMessageIdAtOrBefore(convId, 4000), QStringLiteral("102"));
        QCOMPARE(model.latestOwnMessageIdAtOrBefore(QStringLiteral("missing"), 4000), QString());
    }

    void testMessageKindRolesForPlainAndSystemRows() {
        MessageItem plain;
        plain.id = QStringLiteral("fx-kind-text");
        plain.cliMsgId = QStringLiteral("cli-fx-kind-text");
        plain.senderId = QStringLiteral("u-fx-a");
        plain.text = QStringLiteral("Fixture plain line");
        plain.ts = 1000;
        MessageItem notice;
        notice.id = QStringLiteral("fx-kind-system");
        notice.cliMsgId = QStringLiteral("cli-fx-kind-system");
        notice.senderId = QStringLiteral("system");
        notice.setMessageType(MessageType::System);
        notice.text = QStringLiteral("Fixture notice");
        notice.ts = 2000;
        MessageModel model;
        model.loadConversation(QStringLiteral("fx-kind"));
        model.mergeMessages(QStringLiteral("fx-kind"), {plain, notice});
        QCOMPARE(model.rowCount(), 2);

        const QModelIndex textIdx = model.index(0);
        QCOMPARE(model.data(textIdx, MessageModel::RowKindRole).toInt(), int(MessageKinds::RowBubble));
        QCOMPARE(model.data(textIdx, MessageModel::CardKindRole).toInt(), int(MessageKinds::CardNone));
        QCOMPARE(model.data(textIdx, MessageModel::LayoutFlagsRole).toInt(), 0);
        QVERIFY(model.data(textIdx, MessageModel::LinkifiedTextRole).toString().isEmpty());
        QCOMPARE(model.data(textIdx, MessageModel::HasUnreadReactionRole).toBool(), false);

        const QModelIndex noticeIdx = model.index(1);
        QCOMPARE(model.data(noticeIdx, MessageModel::RowKindRole).toInt(), int(MessageKinds::RowSystem));
        QCOMPARE(model.data(noticeIdx, MessageModel::CardKindRole).toInt(), int(MessageKinds::CardNone));
        QCOMPARE(model.data(noticeIdx, MessageModel::LinkifiedTextRole).toString(), QStringLiteral("Fixture notice"));
    }

    void testBackgroundTrimDropsDerivedCache() {
        MessageItem item;
        item.id = QStringLiteral("fx-trim-derived");
        item.senderId = QStringLiteral("u-fx-t");
        item.text = QStringLiteral("Fixture trimmed");
        item.ts = 1000;
        MessageModel model;
        model.loadConversation(QStringLiteral("fx-trim"));
        model.mergeMessages(QStringLiteral("fx-trim"), {item});
        model.data(model.index(0), MessageModel::RowKindRole);
        QVERIFY(model.derivedCacheCountForTesting() > 0);
        model.clearRichTextCache();
        QCOMPARE(model.derivedCacheCountForTesting(), qsizetype(0));
    }

    void testSearchFoldCacheReleasedWithFilter() {
        ConversationModel convs;
        ConversationItem a; a.id = "c-fold"; a.name = QStringLiteral("Fixture Fold"); a.lastMessage = QStringLiteral("Message Token");
        convs.setConversations({a});
        convs.setSearchFilter(QStringLiteral("fold"));
        QCOMPARE(convs.rowCount(), 1);
        QCOMPARE(convs.foldCacheCountForTesting(), qsizetype(0));
        convs.setSearchFilter(QStringLiteral("token"));
        QCOMPARE(convs.rowCount(), 1);
        QVERIFY(convs.foldCacheCountForTesting() > 0);
        convs.setSearchFilter(QString());
        QCOMPARE(convs.foldCacheCountForTesting(), qsizetype(0));
        QCOMPARE(convs.rowCount(), 1);
    }

    void testMessageKindRolesForLinkCards() {
        MessageItem bare;
        bare.id = QStringLiteral("fx-kind-link");
        bare.cliMsgId = QStringLiteral("cli-fx-kind-link");
        bare.senderId = QStringLiteral("u-fx-b");
        bare.setMessageType(MessageType::Link);
        bare.text = QStringLiteral("Fixture guide https://example.com/a");
        bare.insertExtra(QStringLiteral("desc"), QStringLiteral("Fixture see example.com/x"));
        bare.ts = 1000;
        MessageItem hrefCard;
        hrefCard.id = QStringLiteral("fx-kind-link-href");
        hrefCard.cliMsgId = QStringLiteral("cli-fx-kind-link-href");
        hrefCard.senderId = QStringLiteral("u-fx-b");
        hrefCard.setMessageType(MessageType::Link);
        hrefCard.text = QStringLiteral("Fixture <b>title</b>");
        hrefCard.setHref(QStringLiteral("https://example.com/b"));
        hrefCard.insertExtra(QStringLiteral("desc"), QStringLiteral("Fixture <i>desc</i>"));
        hrefCard.ts = 2000;
        MessageModel model;
        model.loadConversation(QStringLiteral("fx-link"));
        model.mergeMessages(QStringLiteral("fx-link"), {bare, hrefCard});
        QCOMPARE(model.rowCount(), 2);

        const QModelIndex bareIdx = model.index(0);
        QCOMPARE(model.data(bareIdx, MessageModel::RowKindRole).toInt(), int(MessageKinds::RowBubble));
        QCOMPARE(model.data(bareIdx, MessageModel::CardKindRole).toInt(), int(MessageKinds::CardLink));
        QCOMPARE(model.data(bareIdx, MessageModel::LayoutFlagsRole).toInt(), int(MessageKinds::FlagHasCard));
        QVERIFY(model.data(bareIdx, MessageModel::LinkifiedTextRole).toString()
                    .contains(QStringLiteral("<a href=\"https://example.com/a\">")));
        QVERIFY(model.data(bareIdx, MessageModel::LinkifiedDescRole).toString()
                    .contains(QStringLiteral("<a href=\"https://example.com/x\">")));

        const QModelIndex hrefIdx = model.index(1);
        QCOMPARE(model.data(hrefIdx, MessageModel::CardKindRole).toInt(), int(MessageKinds::CardLink));
        QCOMPARE(model.data(hrefIdx, MessageModel::LinkifiedTextRole).toString(),
                 QStringLiteral("Fixture &lt;b&gt;title&lt;/b&gt;"));
        QCOMPARE(model.data(hrefIdx, MessageModel::LinkifiedDescRole).toString(),
                 QStringLiteral("Fixture &lt;i&gt;desc&lt;/i&gt;"));
    }

    void testMessageKindRolesForPhotos() {
        MessageItem bare;
        bare.id = QStringLiteral("fx-kind-photo");
        bare.cliMsgId = QStringLiteral("cli-fx-kind-photo");
        bare.senderId = QStringLiteral("u-fx-c");
        bare.setMessageType(MessageType::Image);
        bare.setMediaUrl(QStringLiteral("https://cdn.example/fx-photo.jpg"));
        bare.ts = 1000;
        MessageItem captioned;
        captioned.id = QStringLiteral("fx-kind-photo-cap");
        captioned.cliMsgId = QStringLiteral("cli-fx-kind-photo-cap");
        captioned.senderId = QStringLiteral("u-fx-c");
        captioned.setMessageType(MessageType::Image);
        captioned.setMediaUrl(QStringLiteral("https://cdn.example/fx-photo-cap.jpg"));
        captioned.text = QStringLiteral("Fixture caption");
        captioned.ts = 2000;
        MessageModel model;
        model.loadConversation(QStringLiteral("fx-photo"));
        model.mergeMessages(QStringLiteral("fx-photo"), {bare, captioned});
        QCOMPARE(model.rowCount(), 2);

        const int photoFlag = int(MessageKinds::FlagPhoto);
        const int bubblelessFlag = int(MessageKinds::FlagBubbleless);
        QCOMPARE(model.data(model.index(0), MessageModel::RowKindRole).toInt(), int(MessageKinds::RowBubble));
        QCOMPARE(model.data(model.index(0), MessageModel::CardKindRole).toInt(), int(MessageKinds::CardNone));
        QCOMPARE(model.data(model.index(0), MessageModel::LayoutFlagsRole).toInt(), photoFlag | bubblelessFlag);
        QCOMPARE(model.data(model.index(1), MessageModel::LayoutFlagsRole).toInt(), photoFlag);
    }

    void testBankNoteFlagIsTestedOncePerIncomingMessage() {
        const QString body = QStringLiteral("Fixture bank text");
        const auto make = [&body](const QString& id, const QString& type, bool mine, bool recalled) {
            MessageItem item;
            item.id = id;
            item.setMessageType(type);
            item.text = body;
            item.isMine = mine;
            item.isRecalled = recalled;
            item.ts = 1000 + id.right(1).toInt();
            return item;
        };
        int calls = 0;
        MessageModel model;
        model.setBankTextTest([&calls, &body](const QString& text) {
            ++calls;
            return text == body;
        });
        model.loadConversation(QStringLiteral("fx-bank"));
        model.mergeMessages(QStringLiteral("fx-bank"), {make(QStringLiteral("fx-bank-1"), QStringLiteral("text"), false, false),
                                                        make(QStringLiteral("fx-bank-2"), QStringLiteral("text"), true, false),
                                                        make(QStringLiteral("fx-bank-3"), QStringLiteral("text"), false, true),
                                                        make(QStringLiteral("fx-bank-4"), QStringLiteral("file"), false, false)});
        QCOMPARE(model.rowCount(), 4);
        calls = 0;
        QStringList noted;
        for (int round = 0; round < 3; ++round) {
            for (int row = 0; row < model.rowCount(); ++row) {
                if (round == 0 && (model.data(model.index(row), MessageModel::LayoutFlagsRole).toInt() & MessageKinds::FlagBankNote))
                    noted << model.data(model.index(row), MessageModel::IdRole).toString();
                model.data(model.index(row), MessageModel::RowKindRole);
                model.data(model.index(row), MessageModel::LayoutFlagsRole);
            }
        }
        QCOMPARE(noted, QStringList{QStringLiteral("fx-bank-1")});
        QVERIFY(calls <= 1);
    }

    void testExtendedLayoutFlagsAndRunHeadRole() {
        MessageModel model;
        QCOMPARE(model.roleNames().value(MessageModel::RunHeadRole), QByteArray("runHead"));

        MessageItem urgent;
        urgent.id = QStringLiteral("fx-flag-urgent");
        urgent.senderId = QStringLiteral("u-fx-f");
        urgent.text = QStringLiteral("Fixture urgent");
        urgent.insertExtra(QStringLiteral("urgency"), 2);
        urgent.ts = 1000;

        MessageItem shared;
        shared.id = QStringLiteral("fx-flag-shared");
        shared.senderId = QStringLiteral("u-fx-f");
        shared.text = QStringLiteral("Fixture shared");
        shared.ts = 2000;

        MessageItem animated;
        animated.id = QStringLiteral("fx-flag-anim");
        animated.senderId = QStringLiteral("u-fx-f");
        animated.setMessageType(MessageType::Image);
        animated.setMediaUrl(QStringLiteral("https://cdn.example/anim-thumb.jpg"));
        animated.insertExtra(QStringLiteral("animatedUrl"), QStringLiteral("https://cdn.example/anim.webp"));
        animated.ts = 3000;

        MessageItem recalledDelete;
        recalledDelete.id = QStringLiteral("fx-flag-del");
        recalledDelete.senderId = QStringLiteral("u-fx-f");
        recalledDelete.text = QStringLiteral("Fixture deleted");
        recalledDelete.isRecalled = true;
        recalledDelete.insertExtra(QStringLiteral("recall"), QStringLiteral("delete"));
        recalledDelete.ts = 4000;

        MessageItem recalledUndo;
        recalledUndo.id = QStringLiteral("fx-flag-undo");
        recalledUndo.senderId = QStringLiteral("u-fx-f");
        recalledUndo.text = QStringLiteral("Fixture recalled");
        recalledUndo.isRecalled = true;
        recalledUndo.insertExtra(QStringLiteral("recall"), QStringLiteral("undo"));
        recalledUndo.ts = 5000;

        model.loadConversation(QStringLiteral("fx-flags"));
        model.mergeMessages(QStringLiteral("fx-flags"), {urgent, shared, animated, recalledDelete, recalledUndo});

        QCOMPARE(model.data(model.index(0), MessageModel::LayoutFlagsRole).toInt(), int(MessageKinds::FlagUrgency));
        QCOMPARE(model.data(model.index(1), MessageModel::LayoutFlagsRole).toInt(), 0);
        model.setSharedOrigin(QStringLiteral("fx-flag-shared"), QVariantMap{{QStringLiteral("sharedMsgId"), QStringLiteral("orig-1")}});
        QCOMPARE(model.data(model.index(1), MessageModel::LayoutFlagsRole).toInt(), int(MessageKinds::FlagSharedHeader));
        QCOMPARE(model.data(model.index(2), MessageModel::LayoutFlagsRole).toInt(),
                 int(MessageKinds::FlagPhoto | MessageKinds::FlagBubbleless | MessageKinds::FlagAnimatedMedia));
        QCOMPARE(model.data(model.index(2), MessageModel::RunHeadRole).toBool(), false);
        QCOMPARE(model.data(model.index(3), MessageModel::LayoutFlagsRole).toInt(), int(MessageKinds::FlagRecallDelete));
        QCOMPARE(model.data(model.index(4), MessageModel::LayoutFlagsRole).toInt(), int(MessageKinds::FlagRecallUndo));
    }

    void testHasUnreadReactionRoleFollowsResolver() {
        MessageItem reacted;
        reacted.id = QStringLiteral("fx-react-a");
        reacted.cliMsgId = QStringLiteral("cli-fx-react-a");
        reacted.senderId = QStringLiteral("u-fx-me");
        reacted.isMine = true;
        reacted.text = QStringLiteral("Fixture reacted");
        reacted.ts = 1000;
        MessageItem quiet;
        quiet.id = QStringLiteral("fx-react-b");
        quiet.cliMsgId = QStringLiteral("cli-fx-react-b");
        quiet.senderId = QStringLiteral("u-fx-d");
        quiet.text = QStringLiteral("Fixture quiet");
        quiet.ts = 2000;
        MessageModel model;
        model.loadConversation(QStringLiteral("fx-react"));
        model.mergeMessages(QStringLiteral("fx-react"), {reacted, quiet});
        model.setUnreadReactionResolver([](const QString& msgId) { return msgId == QStringLiteral("fx-react-a"); });
        QCOMPARE(model.data(model.index(0), MessageModel::HasUnreadReactionRole).toBool(), true);
        QCOMPARE(model.data(model.index(1), MessageModel::HasUnreadReactionRole).toBool(), false);

        QSignalSpy spy(&model, &QAbstractItemModel::dataChanged);
        model.refreshUnreadReactions();
        QCOMPARE(spy.count(), 1);
        QVERIFY(spy.first().at(2).value<QList<int>>().contains(MessageModel::HasUnreadReactionRole));
    }

    void testDerivedRolesFollowItemAndSharedOriginChanges() {
        MessageItem card;
        card.id = QStringLiteral("fx-derive-link");
        card.cliMsgId = QStringLiteral("cli-fx-derive-link");
        card.senderId = QStringLiteral("u-fx-e");
        card.setMessageType(MessageType::Link);
        card.text = QStringLiteral("Fixture card");
        card.insertExtra(QStringLiteral("desc"), QStringLiteral("Fixture plain desc"));
        card.ts = 1000;
        MessageModel model;
        model.loadConversation(QStringLiteral("fx-derive"));
        model.mergeMessages(QStringLiteral("fx-derive"), {card});
        const QModelIndex idx = model.index(0);
        QCOMPARE(model.data(idx, MessageModel::LinkifiedDescRole).toString(), QStringLiteral("Fixture plain desc"));
        QCOMPARE(model.data(idx, MessageModel::ExtraRole).toMap().value(QStringLiteral("desc")).toString(),
                 QStringLiteral("Fixture plain desc"));

        model.setMessageExtra(QStringLiteral("fx-derive"), QStringLiteral("fx-derive-link"), QString(),
                              QVariantMap{{QStringLiteral("desc"), QStringLiteral("Fixture edited desc")}});
        QCOMPARE(model.data(idx, MessageModel::LinkifiedDescRole).toString(), QStringLiteral("Fixture edited desc"));

        model.setSharedOrigin(QStringLiteral("fx-derive-link"),
                              QVariantMap{{QStringLiteral("desc"), QStringLiteral("Fixture shared desc")}});
        QCOMPARE(model.data(idx, MessageModel::LinkifiedDescRole).toString(), QStringLiteral("Fixture shared desc"));
        QCOMPARE(model.data(idx, MessageModel::ExtraRole).toMap().value(QStringLiteral("desc")).toString(),
                 QStringLiteral("Fixture shared desc"));

        model.setSharedOrigin(QStringLiteral("fx-derive-link"), QVariantMap{});
        QCOMPARE(model.data(idx, MessageModel::LinkifiedDescRole).toString(), QStringLiteral("Fixture edited desc"));
    }

    void testRecallAndExtraUpdatesEmitDerivedRoles() {
        MessageItem photo;
        photo.id = QStringLiteral("fx-recall-photo");
        photo.cliMsgId = QStringLiteral("cli-fx-recall-photo");
        photo.senderId = QStringLiteral("u-fx-r");
        photo.setMessageType(MessageType::Image);
        photo.ts = 1000;
        MessageModel model;
        model.loadConversation(QStringLiteral("fx-recall"));
        model.mergeMessages(QStringLiteral("fx-recall"), {photo});
        const QModelIndex idx = model.index(0);
        QVERIFY(model.data(idx, MessageModel::LayoutFlagsRole).toInt() & MessageKinds::FlagBubbleless);

        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        auto rowRoles = [&changed]() {
            QList<int> roles;
            for (const QList<QVariant>& args : changed) {
                if (args.at(0).value<QModelIndex>().row() == 0) roles += args.at(2).value<QList<int>>();
            }
            return roles;
        };
        model.markRecalled(QStringLiteral("fx-recall"), QStringLiteral("fx-recall-photo"),
                           QStringLiteral("Fixture recalled"), QStringLiteral("undo"));
        QVERIFY(!(model.data(idx, MessageModel::LayoutFlagsRole).toInt() & MessageKinds::FlagBubbleless));
        QCOMPARE(model.data(idx, MessageModel::RowKindRole).toInt(), int(MessageKinds::RowBubble));
        const QList<int> recallRoles = rowRoles();
        QVERIFY(!recallRoles.isEmpty());
        for (int role : {MessageModel::RowKindRole, MessageModel::CardKindRole, MessageModel::LayoutFlagsRole,
                         MessageModel::LinkifiedTextRole, MessageModel::LinkifiedDescRole}) {
            QVERIFY(recallRoles.contains(role));
        }

        changed.clear();
        model.setMessageExtra(QStringLiteral("fx-recall"), QStringLiteral("fx-recall-photo"), QString(),
                              QVariantMap{{QStringLiteral("desc"), QStringLiteral("Fixture extra desc")}});
        QVERIFY(rowRoles().contains(MessageModel::LinkifiedDescRole));

        changed.clear();
        model.setSharedOrigin(QStringLiteral("fx-recall-photo"),
                              QVariantMap{{QStringLiteral("sharedName"), QStringLiteral("Fixture origin")}});
        QVERIFY(rowRoles().contains(MessageModel::LayoutFlagsRole));
    }

    void testImageViewerStateShowIndexAndClose() {
        Zalos::Core::Views::ImageViewerState viewer;
        const QVariantList gallery{
            QVariantMap{{QStringLiteral("url"), QStringLiteral("file:///tmp/fixture-a.png")},
                        {QStringLiteral("senderName"), QStringLiteral("Fixture One")}, {QStringLiteral("ts"), 1000}},
            QVariantMap{{QStringLiteral("url"), QStringLiteral("file:///tmp/fixture-b.mp4")},
                        {QStringLiteral("isVideo"), true}, {QStringLiteral("isMine"), true}, {QStringLiteral("ts"), 2000}},
            QVariantMap{{QStringLiteral("url"), QStringLiteral("file:///tmp/fixture-c.gif")},
                        {QStringLiteral("senderName"), QStringLiteral("Fixture Two")}, {QStringLiteral("ts"), 3000}}};

        QSignalSpy opened(&viewer, &Zalos::Core::Views::ImageViewerState::openChanged);
        viewer.show(gallery, 7);
        QCOMPARE(opened.count(), 1);
        QVERIFY(viewer.isOpen());
        QCOMPARE(viewer.count(), 3);
        QCOMPARE(viewer.items().size(), qsizetype(3));
        QCOMPARE(viewer.index(), 2);
        QVERIFY(viewer.currentIsAnimated());
        QCOMPARE(viewer.currentSenderName(), QStringLiteral("Fixture Two"));
        QCOMPARE(viewer.currentTs(), 3000.0);

        QStringList urls;
        connect(&viewer, &Zalos::Core::Views::ImageViewerState::currentUrlChanged, this,
                [&viewer, &urls]() { urls.append(viewer.currentUrl()); });
        viewer.setIndex(1);
        QVERIFY(viewer.currentIsVideo());
        QVERIFY(viewer.currentIsMine());
        QCOMPARE(urls, (QStringList{QString(), QStringLiteral("file:///tmp/fixture-b.mp4")}));
        urls.clear();
        viewer.setIndex(0);
        QVERIFY(!viewer.currentIsVideo());
        QCOMPARE(urls, (QStringList{QString(), QStringLiteral("file:///tmp/fixture-a.png")}));

        const int still = Qt::NoScrollPhase;
        QCOMPARE(viewer.wheelStep(120, 0, still), 0);
        QCOMPARE(viewer.wheelStep(-120, 0, still), 1);
        QCOMPARE(viewer.wheelStep(-120, 0, still), 1);
        QCOMPARE(viewer.wheelStep(-60, 0, still), 0);
        QCOMPARE(viewer.wheelStep(60, 0, still), 0);
        viewer.setIndex(1);
        QCOMPARE(viewer.wheelStep(120, 0, still), -1);
        QCOMPARE(viewer.wheelStep(0, 0, Qt::ScrollBegin), 0);
        QCOMPARE(viewer.wheelStep(-150, -60, Qt::ScrollUpdate), 1);
        QCOMPARE(viewer.wheelStep(-150, -60, Qt::ScrollUpdate), 0);
        QCOMPARE(viewer.wheelStep(-150, -60, Qt::ScrollMomentum), 0);
        QTest::qWait(Zalos::Core::Views::ImageViewerState::kSwipeStepMs + 25);
        QCOMPARE(viewer.wheelStep(-150, -60, Qt::ScrollMomentum), 0);
        QCOMPARE(viewer.wheelStep(-150, -60, Qt::ScrollUpdate), 1);
        viewer.setIndex(2);
        QCOMPARE(viewer.wheelStep(-120, 0, still), 0);
        viewer.setIndex(0);

        viewer.setSelectionMode(true);
        viewer.toggleSelected(1);
        viewer.toggleSelected(5);
        viewer.toggleSelected(-1);
        QCOMPARE(viewer.selectedIndexes(), QList<int>{1});
        QVERIFY(viewer.isSelected(1));
        QVERIFY(!viewer.isSelected(0));
        viewer.toggleSelected(1);
        QCOMPARE(viewer.selectedCount(), 0);
        viewer.selectAll();
        QCOMPARE(viewer.selectedIndexes(), (QList<int>{0, 1, 2}));
        viewer.setSelectionMode(false);
        QCOMPARE(viewer.selectedCount(), 0);

        viewer.setSelectionMode(true);
        viewer.toggleSelected(2);
        viewer.show(gallery, 1);
        QVERIFY(!viewer.selectionMode());
        QCOMPARE(viewer.selectedCount(), 0);

        viewer.close();
        QVERIFY(!viewer.isOpen());
        QCOMPARE(viewer.count(), 0);
        QVERIFY(viewer.items().isEmpty());
        QVERIFY(viewer.currentUrl().isEmpty());
        QVERIFY(viewer.currentSenderName().isEmpty());
        QVERIFY(!viewer.currentIsVideo());

        viewer.show(QVariantList{}, 0);
        QVERIFY(!viewer.isOpen());
        QCOMPARE(viewer.index(), 0);

        viewer.setComposingBackground(QStringLiteral("file:///tmp/ignored.png"));
        QCOMPARE(viewer.count(), 0);
        viewer.openDrawing(QStringLiteral("file:///tmp/blank.png"));
        QVERIFY(viewer.isOpen());
        QVERIFY(viewer.composing());
        QVERIFY(viewer.currentIsMine());
        viewer.setComposingBackground(QStringLiteral("file:///tmp/background.png"));
        QCOMPARE(viewer.currentUrl(), QStringLiteral("file:///tmp/background.png"));
        viewer.close();
        QVERIFY(!viewer.composing());
    }

    void testContactModelIndexOnlineAndDiff() {
        ContactModel model;
        ContactItem a{"u-a", "An", "", false, false, 0, "friends"};
        ContactItem b{"u-b", "Binh", "", false, false, 0, "friends"};
        ContactItem c{"u-c", "Chi", "", false, false, 0, "friends"};
        model.setContacts({c, a, b});
        QCOMPARE(model.idAtRow(0), QStringLiteral("u-a"));
        QCOMPARE(model.idAtRow(1), QStringLiteral("u-b"));
        QCOMPARE(model.idAtRow(2), QStringLiteral("u-c"));

        QSignalSpy spy(&model, &QAbstractItemModel::dataChanged);
        model.setOnline(QStringLiteral("u-b"), true);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(model.data(model.index(1), ContactModel::IsOnlineRole).toBool(), true);
        model.setOnline(QStringLiteral("u-b"), true);
        QCOMPARE(spy.count(), 1);

        model.setOnlineIds({QStringLiteral("u-a"), QStringLiteral("u-c")});
        QCOMPARE(model.data(model.index(0), ContactModel::IsOnlineRole).toBool(), true);
        QCOMPARE(model.data(model.index(1), ContactModel::IsOnlineRole).toBool(), false);
        QCOMPARE(model.data(model.index(2), ContactModel::IsOnlineRole).toBool(), true);

        model.clearAll();
        QCOMPARE(model.rowCount(), 0);
    }

    void testShortcutLayoutRebuildDeletesOldChildren() {
        Zalos::Core::Views::ShortcutLayout layout;
        layout.rebuildForTesting();
        const int firstCount = layout.groupCount();
        QVERIFY(firstCount > 0);
        const int childGroupsFirst = layout.findChildren<Zalos::Core::Views::ShortcutGroupView*>(
            QString(), Qt::FindDirectChildrenOnly).size();
        QCOMPARE(childGroupsFirst, firstCount);

        layout.rebuildForTesting();
        const int childGroupsSecond = layout.findChildren<Zalos::Core::Views::ShortcutGroupView*>(
            QString(), Qt::FindDirectChildrenOnly).size();
        QCOMPARE(childGroupsSecond, layout.groupCount());
        const auto* group = layout.groupAt(0);
        QVERIFY(group != nullptr);
        QVERIFY(!group->findChildren<Zalos::Core::Views::ShortcutCommandView*>(
            QString(), Qt::FindDirectChildrenOnly).isEmpty());
    }

    void testViewGridModelsRoundtripAndNoOp() {
        Zalos::Core::Views::GifGridModel gifs;
        const QVariantList gifRows{QVariantMap{{"id", "g1"}, {"preview", "p1"}, {"url", "u1"}, {"width", 10}, {"height", 20}}};
        QSignalSpy gifSpy(&gifs, &Zalos::Core::Views::GifGridModel::sourceChanged);
        gifs.setSource(gifRows);
        QCOMPARE(gifSpy.count(), 1);
        QCOMPARE(gifs.source().size(), 1);
        gifs.setSource(gifRows);
        QCOMPARE(gifSpy.count(), 1);

        Zalos::Core::Views::ProfileGroupModel groups;
        const QVariantList groupRows{QVariantMap{{"id", "gr1"}, {"name", "Team"}, {"avatar", "a"}, {"memberCount", 4}}};
        QSignalSpy groupSpy(&groups, &Zalos::Core::Views::ProfileGroupModel::rowsChanged);
        groups.setRows(groupRows);
        QCOMPARE(groupSpy.count(), 1);
        QCOMPARE(groups.rows().size(), 1);
        groups.setRows(groupRows);
        QCOMPARE(groupSpy.count(), 1);

        Zalos::Core::Views::AvatarHistoryModel history;
        const QVariantList histRows{QVariantMap{{"photoId", "ph1"}, {"thumb", "t1"}, {"url", "u1"}}};
        QSignalSpy histSpy(&history, &Zalos::Core::Views::AvatarHistoryModel::rowsChanged);
        history.setRows(histRows);
        QCOMPARE(histSpy.count(), 1);
        QCOMPARE(history.rows().size(), 1);
        history.setRows(histRows);
        QCOMPARE(histSpy.count(), 1);
    }

    void testEmojiCatalogAsciiSearchAndCompactRecent() {
        QStringList stored;
        EmojiCatalog catalog(EmojiCatalog::RecentStore{[&stored]() { return stored; },
                                                       [&stored](const QStringList& next) { stored = next; }});
        catalog.recordRecent(QStringLiteral("🔥"));
        EmojiRowModel rowModel;
        rowModel.setCatalog(&catalog);
        QVERIFY(rowModel.rowCount() > 1);
        const int recentRow = rowModel.nextContentRow(0, 1);
        QVERIFY(recentRow >= 0);
        QCOMPARE(rowModel.glyphAt(recentRow, 0), QStringLiteral("🔥"));
        QCOMPARE(rowModel.insertTextAt(recentRow, 0), QStringLiteral("🔥"));

        catalog.search(QStringLiteral("SMILE"));
        QVERIFY(!emojiCells(catalog, QStringLiteral("Search results")).isEmpty());
        catalog.search(QStringLiteral("🔥"));
        QVERIFY(!emojiCells(catalog, QStringLiteral("Search results")).isEmpty());
    }

    void testSharedOriginsEvictedOnClearAndTrim() {
        MessageModel model;
        auto makeMsg = [](const QString& id, qint64 ts) {
            MessageItem m;
            m.id = id;
            m.ts = ts;
            m.text = QStringLiteral("msg ") + id;
            return m;
        };

        model.loadConversation(QStringLiteral("c-active"));
        model.mergeMessages(QStringLiteral("c-active"), {makeMsg("a1", 1000), makeMsg("a2", 2000)});
        model.mergeMessages(QStringLiteral("c-bg"), {makeMsg("b1", 1000), makeMsg("b2", 2000), makeMsg("b3", 3000)});
        model.setSharedOrigin(QStringLiteral("a1"), QVariantMap{{"sharedMsgId", "sa1"}});
        model.setSharedOrigin(QStringLiteral("b1"), QVariantMap{{"sharedMsgId", "sb1"}});
        model.setSharedOrigin(QStringLiteral("b2"), QVariantMap{{"sharedMsgId", "sb2"}});
        model.setSharedOrigin(QStringLiteral("b3"), QVariantMap{{"sharedMsgId", "sb3"}});
        QCOMPARE(model.sharedOriginCountForTesting(), 4);

        model.trimThreadWindow(QStringLiteral("c-bg"), 2);
        QCOMPARE(model.threadSize(QStringLiteral("c-bg")), 2);
        QCOMPARE(model.sharedOriginCountForTesting(), 3);

        model.clearThread(QStringLiteral("c-bg"));
        QCOMPARE(model.sharedOriginCountForTesting(), 1);

        model.clearThread(QStringLiteral("c-active"));
        QCOMPARE(model.sharedOriginCountForTesting(), 0);
    }

    void testMarkOwnUpToActiveAndInactive() {
        MessageModel model;
        auto makeMine = [](const QString& id, qint64 ts, const QString& status) {
            MessageItem m;
            m.id = id;
            m.ts = ts;
            m.isMine = true;
            m.setStatus(status);
            return m;
        };
        MessageItem incoming;
        incoming.id = QStringLiteral("in1");
        incoming.ts = 1500;
        incoming.isMine = false;

        model.loadConversation(QStringLiteral("c-read"));
        model.mergeMessages(QStringLiteral("c-read"), {
            makeMine("m1", 1000, "sent"),
            incoming,
            makeMine("local-1", 1800, "sending"),
            makeMine("m2", 2000, "sent"),
            makeMine("m3", 3000, "sent")
        });

        model.markDeliveredUpTo(QStringLiteral("c-read"), QStringLiteral("m2"));
        QCOMPARE(model.message(QStringLiteral("c-read"), QStringLiteral("m1")).status(), QStringLiteral("delivered"));
        QCOMPARE(model.message(QStringLiteral("c-read"), QStringLiteral("local-1")).status(), QStringLiteral("sending"));
        QCOMPARE(model.message(QStringLiteral("c-read"), QStringLiteral("m2")).status(), QStringLiteral("delivered"));
        QCOMPARE(model.message(QStringLiteral("c-read"), QStringLiteral("m3")).status(), QStringLiteral("sent"));

        model.markSeenUpTo(QStringLiteral("c-read"), QStringLiteral("m1"));
        QCOMPARE(model.message(QStringLiteral("c-read"), QStringLiteral("m1")).status(), QStringLiteral("seen"));
        model.markDeliveredUpTo(QStringLiteral("c-read"), QStringLiteral("m2"));
        QCOMPARE(model.message(QStringLiteral("c-read"), QStringLiteral("m1")).status(), QStringLiteral("seen"));

        model.loadConversation(QStringLiteral("c-other"));
        model.markSeenUpTo(QStringLiteral("c-read"), QStringLiteral("m3"));
        QCOMPARE(model.message(QStringLiteral("c-read"), QStringLiteral("m2")).status(), QStringLiteral("seen"));
        QCOMPARE(model.message(QStringLiteral("c-read"), QStringLiteral("m3")).status(), QStringLiteral("seen"));
    }

    void testMergeMessagesSingleFastPath() {
        MessageModel model;
        model.loadConversation(QStringLiteral("c-fast"));
        QSignalSpy incoming(&model, &MessageModel::incomingAppended);

        MessageItem first;
        first.id = QStringLiteral("100");
        first.ts = 1000;
        first.text = QStringLiteral("hello");
        first.setExtra({{"urgency", 1}});
        model.mergeMessages(QStringLiteral("c-fast"), {first});
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.rowOfMessage(QStringLiteral("100")), 0);
        QCOMPARE(incoming.count(), 1);
        QCOMPARE(model.data(model.index(0), MessageModel::ExtraRole).toMap().value("urgency").toInt(), 1);

        MessageItem dup = first;
        dup.insertExtra(QStringLiteral("animatedUrl"), QStringLiteral("https://cdn.example/a.gif"));
        model.mergeMessages(QStringLiteral("c-fast"), {dup});
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), MessageModel::ExtraRole).toMap().value("animatedUrl").toString(),
                 QStringLiteral("https://cdn.example/a.gif"));

        MessageItem bg1; bg1.id = QStringLiteral("200"); bg1.ts = 2000;
        MessageItem bg0; bg0.id = QStringLiteral("150"); bg0.ts = 1500;
        model.mergeMessages(QStringLiteral("c-bg"), {bg1});
        model.mergeMessages(QStringLiteral("c-bg"), {bg0});
        QCOMPARE(model.threadSize(QStringLiteral("c-bg")), 2);
        QCOMPARE(model.threadOf(QStringLiteral("c-bg")).at(0).id, QStringLiteral("150"));
        QCOMPARE(model.threadOf(QStringLiteral("c-bg")).at(1).id, QStringLiteral("200"));
    }

    void testSharedModelCompactRolesAndAliases() {
        ConversationSharedModel shared;
        const double ts = double(QDateTime(QDate(2025, 1, 15), QTime(9, 30)).toMSecsSinceEpoch());
        shared.setCategoryItems(QStringLiteral("members"), {
            QVariantMap{{"id", "u1"}, {"name", "Alice"}, {"avatar", "https://cdn.example/a.png"}, {"isMe", true}}
        });
        QCOMPARE(shared.count(), 1);

        const QModelIndex mem = shared.index(0);
        QCOMPARE(shared.data(mem, ConversationSharedModel::IdRole).toString(), QStringLiteral("u1"));
        QCOMPARE(shared.data(mem, ConversationSharedModel::MsgIdRole).toString(), QStringLiteral("u1"));
        QCOMPARE(shared.data(mem, ConversationSharedModel::TitleRole).toString(), QStringLiteral("Alice"));
        QCOMPARE(shared.data(mem, ConversationSharedModel::NameRole).toString(), QStringLiteral("Alice"));
        QCOMPARE(shared.data(mem, ConversationSharedModel::AvatarRole).toString(), QStringLiteral("https://cdn.example/a.png"));
        QVERIFY(shared.data(mem, ConversationSharedModel::ThumbRole).toString().isEmpty());
        QCOMPARE(shared.data(mem, ConversationSharedModel::CategoryRole).toString(), QStringLiteral("members"));
        QCOMPARE(shared.data(mem, ConversationSharedModel::MessageTypeRole).toString(), QStringLiteral("member"));
        QCOMPARE(shared.data(mem, ConversationSharedModel::RoleRole).toString(), QStringLiteral("member"));
        QCOMPARE(shared.data(mem, ConversationSharedModel::IsMeRole).toBool(), true);

        shared.setCategoryItems(QStringLiteral("files"), {
            QVariantMap{{"msgId", "f1"}, {"title", "spec.docx"}, {"url", "https://cdn.example/spec.docx"},
                        {"fileSize", 4096}, {"timeText", "09:30"}, {"timestamp", ts}}
        });
        QCOMPARE(shared.count(), 1);
        const QModelIndex file = shared.index(0);
        QCOMPARE(shared.data(file, ConversationSharedModel::TimeTextRole).toString(), QStringLiteral("09:30"));
        QCOMPARE(shared.data(file, ConversationSharedModel::ExtRole).toString(), QStringLiteral("docx"));
        QVERIFY(!shared.data(file, ConversationSharedModel::FileSizeTextRole).toString().isEmpty());

        ConversationSharedFilterModel filter;
        filter.setSource(&shared);
        filter.setCategory(QStringLiteral("files"));
        QCOMPARE(filter.count(), 1);
        QCOMPARE(filter.sourceCount(), 1);
        filter.setSearchQuery(QStringLiteral("docx"));
        QCOMPARE(filter.count(), 1);
        filter.setSearchQuery(QStringLiteral("nonexistent"));
        QCOMPARE(filter.count(), 0);
        filter.setSearchQuery(QString());
        QCOMPARE(filter.count(), 1);

        QSignalSpy sources(&filter, &ConversationSharedFilterModel::sourceCountChanged);
        shared.setCategoryItems(QStringLiteral("links"), {
            QVariantMap{{"msgId", "l1"}, {"title", "Docs"}, {"url", "https://example.org"},
                        {"thumb", "https://cdn.example/t.jpg"}, {"timestamp", ts}}
        });
        QCOMPARE(shared.count(), 1);
        QVERIFY(shared.hasLinkPreviews());
        QCOMPARE(filter.count(), 0);
        QCOMPARE(filter.sourceCount(), 0);
        QCOMPARE(sources.count(), 1);
        const QModelIndex link = shared.index(0);
        QCOMPARE(shared.data(link, ConversationSharedModel::ThumbRole).toString(), QStringLiteral("https://cdn.example/t.jpg"));
        QVERIFY(shared.data(link, ConversationSharedModel::AvatarRole).toString().isEmpty());
    }

    void testRepeatGateStaysQuietUntilThePause()
    {
        RepeatGate gate(10000);
        QVERIFY(gate.pass(QStringLiteral("a"), 1000));
        QVERIFY(!gate.pass(QStringLiteral("a"), 2000));
        QVERIFY(gate.pass(QStringLiteral("b"), 2000));
        QVERIFY(!gate.pass(QStringLiteral("a"), 11500));
        QVERIFY(!gate.pass(QStringLiteral("a"), 21499));
        QCOMPARE(gate.size(), 1);
        QVERIFY(gate.pass(QStringLiteral("a"), 31499));
    }
    void testMessageItemCompactionAndLazyExtras()
    {
        static_assert(sizeof(MessageItem) <= 272);
        QVERIFY(sizeof(MessageItem) <= 272);

        MessageItem plain;
        plain.id = QStringLiteral("m-1");
        plain.text = QStringLiteral("Fixture plain text");
        plain.setMessageType(MessageType::Text);
        plain.setStatus(MessageStatus::Sent);
        QVERIFY(!plain.hasExtras());
        QCOMPARE(plain.type(), MessageType::Text);
        QCOMPARE(plain.messageType(), QStringLiteral("text"));
        QCOMPARE(plain.statusKind(), MessageStatus::Sent);
        QCOMPARE(plain.status(), QStringLiteral("sent"));

        plain.setMediaUrl(QString());
        plain.setHref(QString());
        plain.setQuoteMsgId(QString());
        plain.setQuoteSender(QString());
        plain.setQuoteText(QString());
        plain.setFileSize(0);
        plain.setExpireOn(0);
        plain.setMentions({});
        plain.setSeenUids({});
        plain.setExtra({});
        plain.setPollData({});
        QVERIFY(!plain.hasExtras());

        plain.setMessageType(u"webchat");
        QVERIFY(plain.hasExtras());
        QCOMPARE(plain.type(), MessageType::Custom);
        QCOMPARE(plain.messageType(), QStringLiteral("webchat"));

        plain.setMessageType(MessageType::Poll);
        QCOMPARE(plain.type(), MessageType::Poll);
        QCOMPARE(plain.messageType(), QStringLiteral("poll"));

        MessageItem customStatus;
        customStatus.setStatus(u"queued");
        QVERIFY(customStatus.hasExtras());
        QCOMPARE(customStatus.statusKind(), MessageStatus::Custom);
        QCOMPARE(customStatus.status(), QStringLiteral("queued"));

        MessageItem a;
        a.setMessageType(MessageType::Image);
        a.setMediaUrl(QStringLiteral("https://cdn.example/a.jpg"));
        a.insertExtra(QStringLiteral("w"), 100);
        a.setFileSize(2048);
        QVERIFY(a.hasExtras());

        MessageItem b = a;
        b.setMediaUrl(QStringLiteral("https://cdn.example/b.jpg"));
        b.insertExtra(QStringLiteral("w"), 200);
        b.setFileSize(4096);
        QCOMPARE(a.mediaUrl(), QStringLiteral("https://cdn.example/a.jpg"));
        QCOMPARE(a.extra().value(QStringLiteral("w")).toInt(), 100);
        QCOMPARE(a.fileSize(), 2048);
        QCOMPARE(b.mediaUrl(), QStringLiteral("https://cdn.example/b.jpg"));
        QCOMPARE(b.extra().value(QStringLiteral("w")).toInt(), 200);
        QCOMPARE(b.fileSize(), 4096);

        b.clearExtras();
        b.setStatus(MessageStatus::Delivered);
        QVERIFY(!b.hasExtras());
        QCOMPARE(b.statusKind(), MessageStatus::Delivered);
        QCOMPARE(a.mediaUrl(), QStringLiteral("https://cdn.example/a.jpg"));
    }

    void testPreviewPrefixAndQuoteSenderId()
    {
        ConversationModel convs;
        ConversationItem group;
        group.id = QStringLiteral("g-prefix");
        group.name = QStringLiteral("Fixture Group");
        group.isGroup = true;
        group.senderPrefix = QStringLiteral("An: ");
        group.lastMessage = QStringLiteral("Hello");
        group.lastTs = 1000;
        convs.setConversations({group});
        const auto rowGroup = convs.data(convs.index(0), ConversationModel::RowDataRole).value<ConversationRowData>();
        QCOMPARE(rowGroup.previewPrefix, QStringLiteral("An: "));
        QCOMPARE(rowGroup.previewText, QStringLiteral("An: Hello"));

        convs.setDraft(group.id, QStringLiteral("Unsent"));
        const auto rowDraft = convs.data(convs.index(0), ConversationModel::RowDataRole).value<ConversationRowData>();
        QCOMPARE(rowDraft.previewPrefix, QString());
        convs.setDraft(group.id, QString());

        convs.setSenderPrefix(group.id, QStringLiteral("Bạn: "));
        convs.setEnglish(false);
        QCOMPARE(convs.data(convs.index(0), ConversationModel::RowDataRole).value<ConversationRowData>().previewPrefix,
                 QStringLiteral("Bạn: "));
        convs.setEnglish(true);
        QCOMPARE(convs.data(convs.index(0), ConversationModel::RowDataRole).value<ConversationRowData>().previewPrefix,
                 QStringLiteral("You: "));

        MessageModel msgs;
        MessageItem orig;
        orig.id = QStringLiteral("m-orig");
        orig.cliMsgId = QStringLiteral("c-orig");
        orig.senderId = QStringLiteral("u-peer");
        orig.text = QStringLiteral("First");
        orig.ts = 1000;

        MessageItem replyExplicit;
        replyExplicit.id = QStringLiteral("m-r1");
        replyExplicit.cliMsgId = QStringLiteral("c-r1");
        replyExplicit.senderId = QStringLiteral("u-me");
        replyExplicit.isMine = true;
        replyExplicit.text = QStringLiteral("Reply 1");
        replyExplicit.setQuoteMsgId(QStringLiteral("m-orig"));
        replyExplicit.setQuoteSenderId(QStringLiteral("u-explicit"));
        replyExplicit.setQuoteSender(QStringLiteral("Explicit"));
        replyExplicit.setQuoteText(QStringLiteral("First"));
        replyExplicit.ts = 2000;

        MessageItem replyFallback;
        replyFallback.id = QStringLiteral("m-r2");
        replyFallback.cliMsgId = QStringLiteral("c-r2");
        replyFallback.senderId = QStringLiteral("u-me");
        replyFallback.isMine = true;
        replyFallback.text = QStringLiteral("Reply 2");
        replyFallback.setQuoteMsgId(QStringLiteral("m-orig"));
        replyFallback.setQuoteSender(QStringLiteral("Peer"));
        replyFallback.setQuoteText(QStringLiteral("First"));
        replyFallback.ts = 3000;

        msgs.mergeMessages(QStringLiteral("g-prefix"), {orig, replyExplicit, replyFallback});
        msgs.loadConversation(QStringLiteral("g-prefix"));
        QCOMPARE(msgs.rowData(1).quoteSenderId, QStringLiteral("u-explicit"));
        QCOMPARE(msgs.rowData(2).quoteSenderId, QStringLiteral("u-peer"));
    }

    void testHtmlPasteInlineStyles_data() {
        QTest::addColumn<QString>("html");
        QTest::addColumn<QString>("text");
        QTest::addColumn<QStringList>("styles");
        const auto row = [](const char* name, const QString& html, const QString& text, const QStringList& styles) {
            QTest::newRow(name) << html << text << styles;
        };
        row("tags", QStringLiteral("<b>one</b> <em>two</em> <u>three</u> <del>four</del>"), QStringLiteral("one two three four"),
            {QStringLiteral("b:one"), QStringLiteral("i:two"), QStringLiteral("u:three"), QStringLiteral("s:four")});
        row("css", QStringLiteral("<span style=\"font-weight:700;font-style:italic\">one</span>"
                                  "<span style='text-decoration:underline line-through'> two</span>"),
            QStringLiteral("one two"), {QStringLiteral("b:one"), QStringLiteral("i:one"), QStringLiteral("s: two"), QStringLiteral("u: two")});
        row("nested", QStringLiteral("<strong>one <i>two</i></strong>"), QStringLiteral("one two"),
            {QStringLiteral("b:one two"), QStringLiteral("i:two")});
        row("docs wrapper", QStringLiteral("<meta charset='utf-8'><b style=\"font-weight:normal;\" id=\"docs-internal-guid-fixture\">"
                                           "<p dir=\"ltr\" style=\"margin-top:0pt;margin-bottom:0pt;\"><span style=\"font-weight:400;white-space:pre-wrap;\">plain </span>"
                                           "<span style=\"font-weight:700;white-space:pre-wrap;\">heavy</span></p>"
                                           "<p dir=\"ltr\" style=\"margin-top:0pt;margin-bottom:0pt;\"><span style=\"font-weight:400\">next</span></p></b>"),
            QStringLiteral("plain heavy\nnext"), {QStringLiteral("b:heavy")});
        row("link underline", QStringLiteral("<a href=\"https://example.invalid/\"><span style=\"text-decoration:underline\">link</span></a> <b>x</b>"),
            QStringLiteral("link x"), {QStringLiteral("b:x")});
        row("heading", QStringLiteral("<h2>Title</h2><p>Body</p>"), QStringLiteral("Title\n\nBody"), {QStringLiteral("b:Title")});
        row("light heading", QStringLiteral("<h2><span style=\"font-weight:400\">Title</span></h2><p>Body</p>"), QStringLiteral("Title\n\nBody"), {});
        row("colour size font", QStringLiteral("<span style=\"color:#ff0000;font-size:24px;font-family:Fixture\">one</span>"), QStringLiteral("one"), {});
        row("entities", QString::fromUtf8("<b>t&ocirc;i &amp; b&#7841;n&nbsp;&lt;x&gt;</b> &unknown; a&b"), QString::fromUtf8("tôi & bạn <x> &unknown; a&b"),
            {QString::fromUtf8("b:tôi & bạn <x>")});
        row("whitespace", QStringLiteral("<div>\n  <b>one</b>\n  two  \n</div>\n\n<div> three </div>"), QStringLiteral("one two\nthree"), {QStringLiteral("b:one")});
        row("hidden", QStringLiteral("<head><title>t</title><style>b{color:red}</style></head><script>x()</script><p style=\"display:none\">no</p><b>yes</b>"),
            QStringLiteral("yes"), {QStringLiteral("b:yes")});
        row("indent", QStringLiteral("<p style=\"margin:0 0 0 36pt\">one</p><p style=\"margin-left:1in;margin-bottom:0\">two</p>"),
            QStringLiteral("one\ntwo"), {QStringLiteral("ind_10:one"), QStringLiteral("ind_20:two")});
        row("quote", QStringLiteral("<blockquote>said</blockquote>"), QStringLiteral("said"), {QStringLiteral("ind_10:said")});
    }

    void testHtmlPasteInlineStyles() {
        QFETCH(QString, html);
        QFETCH(QString, text);
        QFETCH(QStringList, styles);
        const HtmlPaste paste = HtmlPaste::fromHtml(html);
        QCOMPARE(paste.text, text);
        QCOMPARE(pasteStyles(paste), styles);
    }

    void testHtmlPasteLists() {
        const HtmlPaste simple = HtmlPaste::fromHtml(QStringLiteral(
            "<p>Intro:</p>\n<ul>\n<li><p>one</p></li>\n<li><strong>two</strong> more</li>\n</ul>\n<ol><li>a</li><li>b</li></ol>"));
        QCOMPARE(simple.text, QStringLiteral("Intro:\n\none\ntwo more\na\nb"));
        QCOMPARE(pasteStyles(simple), (QStringList{QStringLiteral("lst_1:one"), QStringLiteral("b:two"), QStringLiteral("lst_1:two more"),
                                                   QStringLiteral("lst_2:a"), QStringLiteral("lst_2:b")}));

        const HtmlPaste nested = HtmlPaste::fromHtml(QStringLiteral(
            "<ol><li>first<ul><li>detail</li></ul></li><li>second</li></ol><p>end</p><ol><li>again</li></ol>"));
        QCOMPARE(nested.text, QStringLiteral("1. first\n- detail\n2. second\n\nend\n\nagain"));
        QCOMPARE(pasteStyles(nested), (QStringList{QStringLiteral("ind_10:1. first"), QStringLiteral("ind_20:- detail"),
                                                   QStringLiteral("ind_10:2. second"), QStringLiteral("lst_2:again")}));

        const HtmlPaste docs = HtmlPaste::fromHtml(QStringLiteral(
            "<ul><li style=\"list-style-type:disc\" aria-level=\"1\">a</li><ul><li style=\"list-style-type:circle\" aria-level=\"2\">b</li></ul>"
            "<li style=\"list-style-type:disc\">c</li></ul>"));
        QCOMPARE(docs.text, QStringLiteral("a\n- b\nc"));
        QCOMPARE(pasteStyles(docs), (QStringList{QStringLiteral("lst_1:a"), QStringLiteral("ind_20:- b"), QStringLiteral("lst_1:c")}));

        const HtmlPaste later = HtmlPaste::fromHtml(QStringLiteral("<ol start=\"3\"><li>c<li>d</ol>"));
        QCOMPARE(later.text, QStringLiteral("3. c\n4. d"));
        const HtmlPaste split = HtmlPaste::fromHtml(QStringLiteral(
            "<div><ol start=\"1\"><li>a</li></ol></div><div><ol start=\"2\"><li>b</li></ol></div>"));
        QCOMPARE(pasteStyles(split), (QStringList{QStringLiteral("lst_2:a"), QStringLiteral("lst_2:b")}));
        const HtmlPaste letters = HtmlPaste::fromHtml(QStringLiteral("<ol type=\"a\"><li>x</li><li>y</li></ol>"));
        QCOMPARE(letters.text, QStringLiteral("a. x\nb. y"));
        const HtmlPaste menu = HtmlPaste::fromHtml(QStringLiteral("<ul style=\"list-style:none\"><li>x</li><li>y</li></ul>"));
        QCOMPARE(menu.text, QStringLiteral("x\ny"));
        QVERIFY(menu.styles.isEmpty());
    }

    void testHtmlPasteWordMarkup() {
        const QString html = QString::fromUtf8(
            "<html xmlns:o=\"urn:schemas-microsoft-com:office:office\">\r\n<head>\r\n<!--[if gte mso 9]><xml><o:x>noise</o:x></xml><![endif]-->\r\n"
            "<style>\r\n<!-- p.MsoNormal {margin:0cm;} -->\r\n</style>\r\n</head>\r\n<body lang=VI>\r\n<!--StartFragment-->\r\n"
            "<p class=MsoNormal><b style='mso-bidi-font-weight:normal'>Đầu\r\nmục</b><o:p></o:p></p>\r\n"
            "<p class=MsoNormal><o:p>&nbsp;</o:p></p>\r\n"
            "<p class=MsoListParagraphCxSpFirst style='margin-left:36.0pt;text-indent:-18.0pt;mso-list:l0 level1 lfo1'><![if !supportLists]>"
            "<span style='font-family:Symbol'><span style='mso-list:Ignore'>\u00B7<span style='font:7.0pt \"Times New Roman\"'>&nbsp;&nbsp;&nbsp; </span></span></span>"
            "<![endif]>gạch một<o:p></o:p></p>\r\n"
            "<p class=MsoListParagraphCxSpLast style='margin-left:36.0pt;text-indent:-18.0pt;mso-list:l1 level1 lfo2'><!--[if !supportLists]-->"
            "<span style='mso-list:Ignore'>1.<span>&nbsp;&nbsp; </span></span><!--[endif]--><i>số một</i><o:p></o:p></p>\r\n"
            "<p class=MsoListParagraphCxSpLast style='mso-list:l1 level1 lfo2'><![if !supportLists]>"
            "<span style='mso-list:Ignore'>2.<span>&nbsp;&nbsp; </span></span><![endif]>số hai<o:p></o:p></p>\r\n"
            "<p class=MsoNormal style='margin-left:36.0pt'>thụt</p>\r\n<!--EndFragment-->\r\n</body>\r\n</html>");
        const HtmlPaste paste = HtmlPaste::fromHtml(html);
        QCOMPARE(paste.text, QString::fromUtf8("Đầu mục\n\ngạch một\nsố một\nsố hai\nthụt"));
        QCOMPARE(pasteStyles(paste), (QStringList{QString::fromUtf8("b:Đầu mục"), QString::fromUtf8("lst_1:gạch một"), QString::fromUtf8("i:số một"),
                                                  QString::fromUtf8("lst_2:số một"), QString::fromUtf8("lst_2:số hai"), QString::fromUtf8("ind_10:thụt")}));
    }

    void testHtmlPasteTablesCodeAndPictures() {
        const HtmlPaste table = HtmlPaste::fromHtml(QStringLiteral(
            "<table><thead><tr><th>A</th><th>B</th></tr></thead><tbody>\n<tr><td><p>1</p></td><td><p>2</p></td></tr>\n<tr><td></td><td></td></tr>"
            "<tr><td></td><td>3</td></tr></tbody></table>"));
        QCOMPARE(table.text, QStringLiteral("A\tB\n1\t2\n\t3"));
        QCOMPARE(pasteStyles(table), (QStringList{QStringLiteral("b:A"), QStringLiteral("b:B")}));

        const HtmlPaste code = HtmlPaste::fromHtml(QStringLiteral(
            "<p>Run <code>x</code>:</p><pre><code>\nif a:\n    <b>b</b>()\n\nend\n</code></pre><p><em>done</em></p>"));
        QCOMPARE(code.text, QStringLiteral("Run x:\n\nif a:\n    b()\n\nend\n\ndone"));
        QCOMPARE(pasteStyles(code), QStringList{QStringLiteral("i:done")});

        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("secret.png"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("fixture");
        file.close();
        const HtmlPaste picture = HtmlPaste::fromHtml(
            QStringLiteral("<b>before</b><img src=\"file://%1\" alt=\"alt\"><object data=\"file://%1\">in</object> after").arg(path));
        QCOMPARE(picture.text, QStringLiteral("before after"));
        QVERIFY(!picture.text.contains(QChar::ObjectReplacementCharacter));
    }

    void testHtmlPasteBlankLines() {
        QCOMPARE(HtmlPaste::fromHtml(QStringLiteral("<br><div>a<br></div><div><br></div><div><br></div><div>b</div><br><br>")).text, QStringLiteral("a\n\nb"));
        QCOMPARE(HtmlPaste::fromHtml(QStringLiteral("a<br>b<br><br>c")).text, QStringLiteral("a\nb\n\nc"));
        QCOMPARE(HtmlPaste::fromHtml(QStringLiteral("<div><div><p>a</p></div></div>\n<section><p>b</p></section>")).text, QStringLiteral("a\n\nb"));
        QCOMPARE(HtmlPaste::fromHtml(QStringLiteral("<div style=\"white-space:pre\"><div>a</div>\n<div>  b</div></div>")).text, QStringLiteral("a\n  b"));
    }

    void testHtmlPasteKeepsSpacesFromTextEditors() {
        QTextDocument source;
        QTextCursor cursor(&source);
        QTextCharFormat bold;
        bold.setFontWeight(QFont::Bold);
        cursor.insertText(QStringLiteral("a  b\tc "), QTextCharFormat());
        cursor.insertText(QStringLiteral("  d"), bold);
        cursor.insertBlock();
        cursor.insertBlock();
        cursor.insertText(QStringLiteral("   e"), QTextCharFormat());
        const HtmlPaste paste = HtmlPaste::fromHtml(source.toHtml());
        QCOMPARE(paste.text, source.toPlainText());
        QCOMPARE(pasteStyles(paste), QStringList{QStringLiteral("b:  d")});
    }

    void testHtmlPasteStaysFastOnWideTables() {
        QElapsedTimer spent;
        spent.start();
        const HtmlPaste paste = HtmlPaste::fromHtml(QStringLiteral("<table><tr>") + QStringLiteral("<td>").repeated(200000) + QStringLiteral("<p>").repeated(300000));
        QVERIFY(paste.text.isEmpty());
        QVERIFY2(spent.elapsed() < 5000, qPrintable(QString::number(spent.elapsed())));
        QVERIFY(HtmlPaste::fromHtml(QStringLiteral("<p style=\"margin-left:80px;-qt-block-indent:2147483647\">x</p>")).text == QLatin1String("x"));
    }

    void testHtmlPasteSurvivesBrokenMarkup() {
        QCOMPARE(HtmlPaste::fromHtml(QStringLiteral("<b>one <i>two</b> three")).text, QStringLiteral("one two three"));
        QCOMPARE(HtmlPaste::fromHtml(QStringLiteral("</p></b>1 < 2 <b>x")).text, QStringLiteral("1 < 2 x"));
        QCOMPARE(HtmlPaste::fromHtml(QStringLiteral("<p class=it's>a</p> b")).text, QStringLiteral("a\n\nb"));
        for (const char* html : {"", "<", "<b", "</", "<!--", "<!", "<b style=\"", "&", "&#;", "&#xD800;", "&#x110000;", "<style>", "<li>", "<td>",
                                 "<ol start=\"999999999999\"><li value=\"-5\">", "<span style=\"mso-list:Ignore\">", "<p style=\"mso-list:level\">"}) {
            const HtmlPaste paste = HtmlPaste::fromHtml(QString::fromLatin1(html));
            QVERIFY2(paste.styles.isEmpty() && paste.text.size() <= qsizetype(qstrlen(html)), html);
        }
        const HtmlPaste deep = HtmlPaste::fromHtml(QStringLiteral("<div><b>").repeated(20000) + QStringLiteral("x") + QStringLiteral("</b></div>").repeated(20000));
        QCOMPARE(deep.text, QStringLiteral("x"));
        QVERIFY(HtmlPaste::fromHtml(QString(HtmlPaste::kMaxChars + 1, QLatin1Char('a'))).text.isEmpty());

        const QString seed = QStringLiteral("<ul><li style='mso-list:l0 level2'><b>a</b>&nbsp;<table><tr><td>x</ul><pre>\n q</pre></p><ol><li>z");
        for (qsizetype cut = 0; cut <= seed.size(); ++cut) {
            const HtmlPaste paste = HtmlPaste::fromHtml(seed.first(cut) + seed.sliced(cut / 2));
            for (const QVariant& v : paste.styles) {
                const QVariantMap m = v.toMap();
                const int start = m.value(QStringLiteral("start")).toInt();
                const int len = m.value(QStringLiteral("len")).toInt();
                QVERIFY(start >= 0 && len > 0 && start + len <= paste.text.size());
            }
        }
    }
};

QTEST_MAIN(TestModels)
#include "test_models.moc"

