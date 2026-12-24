#include "phone_backup_reader.h"

#include "db/sqlite_db.h"

#include <QDir>

namespace Zalos::Core::Sync::PhoneBackup {

namespace {

constexpr int kScanPage = 500;

int columnIndexOf(const Db::Query& q, QLatin1String name) {
    for (int c = 0; c < q.columnCount(); ++c) {
        if (q.columnName(c).compare(name, Qt::CaseInsensitive) == 0) return c;
    }
    return -1;
}

bool hasChatContentTable(const Db::Database& db) {
    Db::Query q(db);
    return q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='ChatContent'")) && q.next();
}

QVector<int> resolveColumns(const Db::Query& q, std::initializer_list<const char*> names) {
    QVector<int> indexes;
    indexes.reserve(static_cast<qsizetype>(names.size()));
    for (const char* n : names) indexes.append(columnIndexOf(q, QLatin1String(n)));
    return indexes;
}

QString firstColumn(const Db::Query& q, const QVector<int>& indexes) {
    for (const int i : indexes) {
        if (i >= 0 && !q.isNullAt(i)) return q.textAt(i);
    }
    return {};
}

bool splitFileName(const QString& base, QString* id, bool* isGroup) {
    *id = base;
    *isGroup = false;
    if (base.startsWith(QLatin1String("group_"))) {
        *id = base.mid(6);
        *isGroup = true;
    } else if (base.startsWith(QLatin1Char('g')) && isDigits(base.mid(1))) {
        *id = base.mid(1);
        *isGroup = true;
    }
    return isDigits(*id);
}

QString nameShape(const QString& base) {
    const QChar first = base.isEmpty() ? QLatin1Char('_') : base.at(0);
    const QString kind = first.isDigit() ? QStringLiteral("d") : first.isLetter() ? QString(first.toLower()) : QStringLiteral("_");
    return kind + QString::number(base.size());
}

void collectUsers(const Row& row, QSet<QString>* users) {
    if (isDigits(row.senderId) && row.senderId != QLatin1String("0")) users->insert(row.senderId);
    if (row.parsedBin.quote.ownerId > 0) users->insert(QString::number(row.parsedBin.quote.ownerId));
    for (const auto& mention : row.parsedBin.mentions) {
        if (mention.uid > 0) users->insert(QString::number(mention.uid));
    }
}

}

bool isDigits(const QString& s) {
    if (s.isEmpty()) return false;
    for (const QChar c : s) {
        if (!c.isDigit()) return false;
    }
    return true;
}

struct Reader::Private {
    Db::Database db;
    std::unique_ptr<Db::Query> rows;
    int sourceRows{0};
    QVector<int> globalMsgId;
    QVector<int> cliMsgId;
    QVector<int> msgType;
    QVector<int> ts;
    QVector<int> sender;
    QVector<int> text;
    QVector<int> ttl;
    int bin{-1};
};

Reader::Reader(const QString& path) : d(std::make_unique<Private>()) {
    d->db = Db::Database::open(path, Db::OpenMode::ReadOnly);
    if (!d->db.isOpen() || !hasChatContentTable(d->db)) return;
    {
        Db::Query count(d->db);
        if (count.exec(QStringLiteral("SELECT COUNT(*) FROM ChatContent")) && count.next()) d->sourceRows = int(count.int64At(0));
    }
    d->rows = std::make_unique<Db::Query>(d->db);
    Db::Query& q = *d->rows;
    if (!q.exec(QStringLiteral("SELECT * FROM ChatContent WHERE MsgStatus > 0 AND CliMsgId NOT NULL ORDER BY TimeStamp ASC"))) {
        q.exec(QStringLiteral("SELECT * FROM ChatContent"));
    }
    d->globalMsgId = resolveColumns(q, {"GlbMsgId", "GlobalMsgId", "MsgId"});
    d->cliMsgId = resolveColumns(q, {"CliMsgId", "cliMsgId"});
    d->msgType = resolveColumns(q, {"MsgType"});
    d->ts = resolveColumns(q, {"TimeStamp", "Ts"});
    d->sender = resolveColumns(q, {"SenderId", "FromId", "FromUid"});
    d->text = resolveColumns(q, {"MsgContent", "Message"});
    d->ttl = resolveColumns(q, {"TTL"});
    d->bin = columnIndexOf(q, QLatin1String("BinNet"));
}

Reader::~Reader() { d->db.adoptCurrentThread(); }

bool Reader::isOpen() const { return d->db.isOpen(); }

QString Reader::error() const { return d->db.isOpen() ? QString() : d->db.lastErrorText(); }

int Reader::sourceRows() const { return d->sourceRows; }

QVector<Row> Reader::next(int maxRows) {
    QVector<Row> out;
    if (!d->rows) return out;
    d->db.adoptCurrentThread();
    Db::Query& q = *d->rows;
    while (out.size() < maxRows) {
        if (!q.next()) {
            d->rows.reset();
            break;
        }
        Row row;
        row.globalMsgId = firstColumn(q, d->globalMsgId);
        row.cliMsgId = firstColumn(q, d->cliMsgId);
        if (row.globalMsgId.isEmpty() && row.cliMsgId.isEmpty()) continue;
        row.msgType = firstColumn(q, d->msgType).toInt();
        row.ts = firstColumn(q, d->ts).toLongLong();
        row.senderId = firstColumn(q, d->sender);
        row.text = firstColumn(q, d->text);
        row.ttl = firstColumn(q, d->ttl).toLongLong();
        const QByteArray bin = d->bin >= 0 ? q.blobAt(d->bin) : QByteArray();
        if (!bin.isEmpty()) {
            row.parsedBin = Crypto::DbCross::parseBinNet(reinterpret_cast<const uint8_t*>(bin.constData()), size_t(bin.size()));
            row.hasParsedBin = true;
        }
        out.append(std::move(row));
    }
    return out;
}

Scan scan(const QString& dir, const QString& ownPlainUid) {
    Scan out;
    const QStringList files = QDir(dir).entryList({QStringLiteral("*.db")}, QDir::Files, QDir::Name);
    out.files = int(files.size());
    for (const QString& file : files) {
        const QString base = file.chopped(3);
        Conversation conv;
        if (!splitFileName(base, &conv.plainId, &conv.isGroup)) {
            ++out.badName;
            ++out.badNameShapes[nameShape(base)];
            continue;
        }
        conv.sourceFile = QDir(dir).filePath(file);
        Reader reader(conv.sourceFile);
        if (!reader.isOpen() && out.error.isEmpty()) out.error = reader.error();
        conv.sourceRows = reader.sourceRows();
        for (QVector<Row> page = reader.next(kScanPage); !page.isEmpty(); page = reader.next(kScanPage)) {
            conv.rowCount += int(page.size());
            for (const Row& row : std::as_const(page)) collectUsers(row, &out.users);
        }
        if (conv.rowCount == 0) {
            ++out.noRows;
            continue;
        }
        (conv.isGroup ? out.groups : out.users).insert(conv.plainId);
        out.conversations.append(std::move(conv));
    }
    out.users.remove(ownPlainUid);
    return out;
}

}
