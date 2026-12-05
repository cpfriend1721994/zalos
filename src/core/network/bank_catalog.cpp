#include "bank_catalog.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Network::BankCatalog {

namespace {

struct KnownBank {
    int bin;
    const char* shortName;
};

constexpr KnownBank kKnownBanks[] = {
    {970425, "ABBank"},          {970416, "ACB"},             {970405, "Agribank"},
    {970418, "BIDV"},            {963666, "BNP Paribas HCM"}, {963668, "BNP Paribas HN"},
    {970454, "BVBank"},          {970409, "Bac A Bank"},      {970438, "BaoViet Bank"},
    {546034, "CAKE"},            {168999, "Cathay United"},   {970444, "VCBNeo"},
    {422589, "CIMB"},            {970446, "Co-opBank"},       {796500, "DBS"},
    {970406, "DongA Bank"},      {970431, "Eximbank"},        {533948, "Citibank"},
    {970408, "GPBank"},          {970437, "HDBank"},          {458761, "HSBC"},
    {970442, "Hong Leong"},      {970456, "IBK HCM"},         {970455, "IBK HN"},
    {970434, "Indovina"},        {668888, "KBank"},           {970452, "KienlongBank"},
    {970463, "Kookmin HCM"},     {970462, "Kookmin HN"},      {963369, "Liobank"},
    {970449, "LPBank"},          {970422, "MB Bank"},         {970426, "MSB"},
    {971025, "MoMo"},            {970419, "NCB"},             {970428, "Nam A Bank"},
    {801011, "NongHyup"},        {970448, "OCB"},             {970414, "OceanBank"},
    {970430, "PGBank"},          {970412, "PVcomBank"},       {970439, "Public Bank"},
    {970429, "SCB"},             {970443, "SHB"},             {970403, "Sacombank"},
    {970400, "Saigonbank"},      {970440, "SeABank"},         {970424, "Shinhan Bank"},
    {970410, "Standard Chartered"}, {963326, "TNEX"},         {970423, "TPBank"},
    {970407, "Techcombank"},     {963388, "Timo"},            {546035, "UBank"},
    {970458, "UOB Vietnam"},     {970441, "VIB"},             {970432, "VPBank"},
    {970421, "VRB"},             {970427, "VietABank"},       {970433, "VietBank"},
    {970436, "Vietcombank"},     {970415, "VietinBank"},      {970457, "Woori Bank"},
    {970244, "CBBank"},
};

struct BankAlias {
    int bin;
    const char* aliases;
};

constexpr BankAlias kBankAliases[] = {
    {970436, "vcb,vietcom bank,vietcom,ngan hang ngoai thuong,ngoai thuong"},
    {970415, "ctg,viettin bank,vietinbank cn,ngan hang cong thuong,cong thuong"},
    {970405, "agr,agri bank,ngan hang nong nghiep,nong nghiep va phat trien nong thon"},
    {970418, "dau tu va phat trien,ngan hang dau tu"},
    {970407, "tcb,techcom bank,ngan hang ky thuong,ky thuong"},
    {970422, "mb,mb bank,mbbank,mbb,quan doi,ngan hang quan doi,military bank"},
    {970416, "acb bank,a chau,ngan hang a chau"},
    {970432, "vpb,vp bank,viet nam thinh vuong"},
    {970423, "tpb,tien phong bank,ngan hang tien phong"},
    {970403, "stb,sacom bank,sai gon thuong tin,ngan hang sai gon thuong tin"},
    {970437, "hdb,hd bank,phat trien tp ho chi minh"},
    {970441, "vib,quoc te,ngan hang quoc te"},
    {970443, "shb,sai gon ha noi,ngan hang sai gon ha noi"},
    {970448, "ocb,phuong dong,ngan hang phuong dong"},
    {970426, "msb,hang hai,ngan hang hang hai"},
    {970429, "scb,sai gon commercial bank,sai gon"},
    {970431, "exim,eximbank,xuat nhap khau,ngan hang xuat nhap khau"},
    {970440, "seab,sea bank,dong nam a,ngan hang dong nam a"},
    {970449, "lpb,lienvietpostbank,lien viet post bank,buu dien lien viet,lien viet"},
    {970428, "nab,namabank,nam a bank,ngan hang nam a"},
    {970412, "pvcb,pvcom bank,pvcombank,dai chung,ngan hang dai chung"},
    {970409, "bab,bacabank,bac a bank,ngan hang bac a"},
    {970414, "oceanbank,ocean bank,dai duong,ngan hang dai duong"},
    {970425, "abb,an binh,ngan hang an binh"},
    {970454, "bvb,bvbank,viet capital,viet capital bank,ban viet,ngan hang ban viet"},
    {970438, "baovietbank,bao viet,bao viet bank,ngan hang bao viet"},
    {970430, "pgb,pgbank,petrolimex,xang dau,ngan hang xang dau"},
    {970439, "public bank,publicbank"},
    {970424, "shinhan,shinhan bank"},
    {970410, "standard chartered,stanchart"},
    {970458, "uob,united overseas bank"},
    {668888, "kbank,k bank,kasikorn,kasikornbank"},
    {546034, "cake,cake by vpbank"},
    {546035, "ubank,u bank"},
    {963388, "timo,timo bank"},
    {970452, "kienlongbank,kienlong,kien long,ngan hang kien long"},
    {970408, "gpb,gpbank,gp bank,dau khi toan cau"},
    {970406, "dab,dong a bank,dongabank,ngan hang dong a"},
    {970400, "sgb,saigonbank,sai gon cong thuong,saigon bank,ngan hang sai gon cong thuong"},
    {970421, "vrb,lien doanh viet nga,vietnam russia bank"},
    {970427, "vab,vietabank,viet a bank,ngan hang viet a"},
    {970433, "vietbank,viet bank,viet nam thuong tin,ngan hang viet nam thuong tin"},
    {970457, "woori,woori bank,ngan hang woori"},
    {970419, "ncb,quoc dan,ngan hang quoc dan"},
    {970446, "coopbank,co-op bank,co op bank,hop tac xa,ngan hang hop tac xa"},
    {970434, "indovina,ivb,indovina bank"},
    {970442, "hong leong,hongleong,hong leong bank"},
    {970455, "ibk hn,ibk ha noi"},
    {970456, "ibk hcm,ibk ho chi minh"},
    {970463, "kookmin hcm,kb hcm"},
    {970462, "kookmin hn,kb hn,kookmin ha noi"},
    {422589, "cimb,cimb bank"},
    {796500, "dbs,dbs bank"},
    {533948, "citi,citibank"},
    {458761, "hsbc,hsbc bank"},
    {168999, "cathay,cathay united bank"},
    {963369, "liobank,lio bank"},
    {801011, "nonghyup,nong hyup"},
    {970244, "cbbank,cb bank,xay dung,ngan hang xay dung"},
};

QString shortNameOf(const QVariantMap& bank) {
    const QString shortName = bank.value(QStringLiteral("shortName")).toString();
    return shortName.isEmpty() ? bank.value(QStringLiteral("name")).toString() : shortName;
}

struct MatchKey {
    int bin = 0;
    QString displayName;
    QString key;
};

struct Mention {
    MatchKey key;
    qsizetype start = 0;
    qsizetype end = 0;
};

QList<MatchKey> buildMatchKeys(const QVariantList& serverBanks) {
    QList<MatchKey> keys;
    QHash<int, bool> serverBins;
    for (const QVariant& value : serverBanks) {
        const QVariantMap bank = value.toMap();
        const int bin = bank.value(QStringLiteral("bin")).toInt();
        if (bin <= 0) continue;
        serverBins.insert(bin, true);
        const QString display = shortNameOf(bank);
        QStringList names{display,
                          bank.value(QStringLiteral("name")).toString(),
                          bank.value(QStringLiteral("nameEng")).toString()};
        names += bank.value(QStringLiteral("keywords")).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (const QString& name : std::as_const(names)) {
            const QString key = normalizeKey(name);
            if (key.size() >= 2) keys.append({bin, display, key});
        }
    }
    for (const KnownBank& known : kKnownBanks) {
        if (serverBins.contains(known.bin)) continue;
        const QString display = QString::fromLatin1(known.shortName);
        const QString key = normalizeKey(display);
        if (key.size() >= 2) keys.append({known.bin, display, key});
    }
    for (const BankAlias& alias : kBankAliases) {
        const QString display = shortNameForBin(alias.bin);
        for (const QString& part : QString::fromLatin1(alias.aliases).split(QLatin1Char(','))) {
            const QString key = normalizeKey(part);
            if (key.size() >= 2) keys.append({alias.bin, display, key});
        }
    }
    return keys;
}

QList<Mention> findMentions(const QString& normalized, const QList<MatchKey>& keys) {
    const QString padded = QLatin1Char(' ') + normalized + QLatin1Char(' ');
    QList<Mention> found;
    for (const MatchKey& key : keys) {
        const QString needle = QLatin1Char(' ') + key.key + QLatin1Char(' ');
        qsizetype from = 0;
        for (;;) {
            const qsizetype at = padded.indexOf(needle, from);
            if (at < 0) break;
            found.append(Mention{key, at, at + key.key.size()});
            from = at + 1;
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const Mention& a, const Mention& b) {
        return a.key.key.size() > b.key.key.size();
    });
    QList<Mention> kept;
    for (const Mention& m : std::as_const(found)) {
        bool overlaps = false;
        for (const Mention& k : std::as_const(kept)) {
            if (m.start < k.end && k.start < m.end) {
                overlaps = true;
                break;
            }
        }
        if (!overlaps) kept.append(m);
    }
    return kept;
}

Mention nearestMention(const QList<Mention>& mentions, qsizetype position) {
    Mention best;
    qsizetype bestDistance = -1;
    for (const Mention& m : mentions) {
        qsizetype distance = 0;
        if (position < m.start) distance = m.start - position;
        else if (position > m.end) distance = position - m.end;
        const bool preferred = bestDistance < 0 || distance < bestDistance
                               || (distance == bestDistance && m.end <= position);
        if (preferred) {
            best = m;
            bestDistance = distance;
        }
    }
    return best;
}

bool hasAccountKeyword(const QString& normalizedPrefix) {
    const QString padded = QLatin1Char(' ') + normalizedPrefix + QLatin1Char(' ');
    for (const char* word : {" stk ", " tk ", " tai khoan ", " account ", " acc ", " so tk ", " so tai khoan "}) {
        if (padded.contains(QLatin1String(word))) return true;
    }
    return false;
}

bool hasPhoneKeyword(const QString& normalizedPrefix) {
    const QString padded = QLatin1Char(' ') + normalizedPrefix + QLatin1Char(' ');
    for (const char* word : {" sdt ", " dt ", " tel ", " phone ", " hotline ", " zalo ", " mobile ", " di dong ",
                             " dien thoai ", " lien he "}) {
        if (padded.contains(QLatin1String(word))) return true;
    }
    return false;
}

bool startsWithAmountUnit(const QString& normalizedSuffix) {
    const QString padded = QLatin1Char(' ') + normalizedSuffix + QLatin1Char(' ');
    for (const char* unit : {"vnd", "dong", "d", "k", "trieu", "tr", "usd"}) {
        const QString word = QLatin1Char(' ') + QLatin1String(unit) + QLatin1Char(' ');
        if (padded.startsWith(word)) return true;
    }
    return false;
}

bool looksLikePhone(const QString& digits) {
    if (digits.size() == 10 && digits.at(0) == QLatin1Char('0')) {
        const QChar second = digits.at(1);
        return second == QLatin1Char('3') || second == QLatin1Char('5') || second == QLatin1Char('7')
               || second == QLatin1Char('8') || second == QLatin1Char('9') || second == QLatin1Char('2');
    }
    if (digits.size() >= 11 && digits.size() <= 12 && digits.startsWith(QLatin1String("84"))) return true;
    return false;
}

const QRegularExpression& accountPattern() {
    static const QRegularExpression pattern(QStringLiteral(R"((?<!\d)\d(?:[ .\-]?\d){6,18}(?!\d))"));
    return pattern;
}

const QRegularExpression& groupedAmountPattern() {
    static const QRegularExpression pattern(QStringLiteral(R"(^\d{1,3}(?:[.,]\d{3})+$)"));
    return pattern;
}

const QRegularExpression& holderPattern() {
    static const QRegularExpression pattern(
        QStringLiteral(R"(^[\s\-:,|/]*((?:\p{Lu}+)(?:\s+\p{Lu}+){1,5})(?!\p{L}))"),
        QRegularExpression::UseUnicodePropertiesOption);
    return pattern;
}

const QRegularExpression& uppercaseLinePattern() {
    static const QRegularExpression pattern(
        QStringLiteral(R"(^\s*((?:\p{Lu}+)(?:\s+\p{Lu}+){1,5})\s*$)"),
        QRegularExpression::UseUnicodePropertiesOption);
    return pattern;
}

const QRegularExpression& labelledHolderPattern() {
    static const QRegularExpression pattern(
        QStringLiteral(R"(:\s*((?:\p{Lu}+)(?:\s+\p{Lu}+){1,5})\s*$)"),
        QRegularExpression::UseUnicodePropertiesOption);
    return pattern;
}

bool isHolderLabel(const QString& normalizedLine) {
    const QString padded = QLatin1Char(' ') + normalizedLine + QLatin1Char(' ');
    for (const char* word : {" chu ", " tk ", " ten ", " holder ", " account name ", " chu tk "}) {
        if (padded.contains(QLatin1String(word))) return true;
    }
    return false;
}

QString digitsOnly(const QString& raw) {
    QString out;
    out.reserve(raw.size());
    for (const QChar ch : raw) {
        if (ch.isDigit()) out.append(ch);
    }
    return out;
}

QString holderWithoutBankWords(const QString& raw, const QString& bankKey) {
    static const QStringList kBankWords{QStringLiteral("bank"), QStringLiteral("ngan"), QStringLiteral("hang"),
                                        QStringLiteral("tmcp"), QStringLiteral("chi"), QStringLiteral("nhanh"),
                                        QStringLiteral("pgd"), QStringLiteral("cn")};
    const QStringList bankTokens = bankKey.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QStringList tokens = raw.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    while (!tokens.isEmpty()) {
        const QString normalized = normalizeKey(tokens.first());
        if (kBankWords.contains(normalized) || bankTokens.contains(normalized)) {
            tokens.removeFirst();
        } else {
            break;
        }
    }
    if (tokens.size() < 2) return {};
    return tokens.join(QLatin1Char(' '));
}

}

QString normalizeKey(const QString& text) {
    const QString decomposed = text.normalized(QString::NormalizationForm_D).toLower();
    QString out;
    out.reserve(decomposed.size());
    for (const QChar ch : decomposed) {
        if (ch.category() == QChar::Mark_NonSpacing) continue;
        if (ch.unicode() == 0x0111) {
            out.append(QLatin1Char('d'));
            continue;
        }
        out.append(ch.isLetterOrNumber() ? ch : QLatin1Char(' '));
    }
    return out.simplified();
}

QString shortNameForBin(int bin) {
    for (const KnownBank& known : kKnownBanks) {
        if (known.bin == bin) return QString::fromLatin1(known.shortName);
    }
    return {};
}

QVariantList knownBanks() {
    QVariantList banks;
    for (const KnownBank& known : kKnownBanks) {
        banks.append(QVariantMap{{QStringLiteral("bin"), known.bin},
                                 {QStringLiteral("shortName"), QString::fromLatin1(known.shortName)},
                                 {QStringLiteral("name"), QString::fromLatin1(known.shortName)}});
    }
    return banks;
}

BankHint bankInText(const QString& text, const QVariantList& serverBanks) {
    BankHint hint;
    QList<MatchKey> longKeys;
    for (const MatchKey& key : buildMatchKeys(serverBanks)) {
        if (key.key.size() >= 3) longKeys.append(key);
    }
    const QList<Mention> mentions = findMentions(normalizeKey(text), longKeys);
    if (!mentions.isEmpty()) {
        hint.bin = mentions.first().key.bin;
        hint.bankName = mentions.first().key.displayName;
    }
    return hint;
}

QVariantList bundledBanks() {
    QFile file(QStringLiteral(":/Zalos/assets/banks/banks.json"));
    if (!file.open(QIODevice::ReadOnly)) return {};
    const QJsonArray rows = QJsonDocument::fromJson(file.readAll()).array();
    QVariantList banks;
    for (const QJsonValue& value : rows) {
        const QJsonObject row = value.toObject();
        const int bin = row.value(QStringLiteral("bin")).toString().toInt();
        if (bin <= 0) continue;
        banks.append(QVariantMap{{QStringLiteral("bin"), bin},
                                 {QStringLiteral("shortName"), row.value(QStringLiteral("shortName")).toString()},
                                 {QStringLiteral("name"), row.value(QStringLiteral("name")).toString()}});
    }
    return banks;
}

QList<BankHint> findHints(const QString& text, const QVariantList& serverBanks) {
    QList<BankHint> hints;
    if (text.size() < 7 || text.size() > 4000) return hints;
    const QList<MatchKey> keys = buildMatchKeys(serverBanks);
    const QList<Mention> textMentions = findMentions(normalizeKey(text), keys);
    const QStringList lines = text.split(QLatin1Char('\n'));
    QStringList seenNumbers;

    for (qsizetype index = 0; index < lines.size() && hints.size() < 4; ++index) {
        const QString& line = lines.at(index);
        const QList<Mention> lineMentions = findMentions(normalizeKey(line), keys);
        QRegularExpressionMatchIterator it = accountPattern().globalMatch(line);
        while (it.hasNext() && hints.size() < 4) {
            const QRegularExpressionMatch match = it.next();
            const QString raw = match.captured(0);
            const QString number = digitsOnly(raw);
            if (number.size() < 7 || number.size() > 19 || seenNumbers.contains(number)) continue;
            if (groupedAmountPattern().match(raw).hasMatch()) continue;

            const QString prefix = normalizeKey(line.left(match.capturedStart()));
            const QString suffix = normalizeKey(line.mid(match.capturedEnd()));
            const bool keyword = hasAccountKeyword(prefix);
            if (!keyword) {
                if (hasPhoneKeyword(prefix) || looksLikePhone(number)) continue;
                if (startsWithAmountUnit(suffix)) continue;
            }

            Mention bank;
            bool hasBank = false;
            if (!lineMentions.isEmpty()) {
                bank = nearestMention(lineMentions, prefix.size());
                hasBank = true;
            } else if (keyword && !textMentions.isEmpty()) {
                bank = textMentions.first();
                hasBank = true;
            } else if (!keyword) {
                continue;
            }

            QString holder;
            const QRegularExpressionMatch holderMatch = holderPattern().match(line.mid(match.capturedEnd()));
            if (holderMatch.hasMatch()) {
                holder = holderWithoutBankWords(holderMatch.captured(1), bank.key.key);
            } else if (index + 1 < lines.size()) {
                const QString nextLine = lines.at(index + 1);
                const QRegularExpressionMatch nextMatch = uppercaseLinePattern().match(nextLine);
                if (nextMatch.hasMatch()) {
                    holder = holderWithoutBankWords(nextMatch.captured(1), bank.key.key);
                } else if (isHolderLabel(normalizeKey(nextLine))) {
                    const QRegularExpressionMatch labelled = labelledHolderPattern().match(nextLine);
                    if (labelled.hasMatch()) holder = holderWithoutBankWords(labelled.captured(1), bank.key.key);
                }
            }

            seenNumbers.append(number);
            BankHint hint;
            hint.bin = hasBank ? bank.key.bin : 0;
            hint.bankName = hasBank ? bank.key.displayName : QString();
            hint.accountNumber = number;
            hint.holderName = holder;
            hints.append(hint);
        }
    }
    return hints;
}

}
