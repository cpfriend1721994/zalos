#include "bank_catalog.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <array>
#include <span>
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
    QString needle;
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
            if (key.size() >= 2) keys.append({bin, display, key, {}});
        }
    }
    for (const KnownBank& known : kKnownBanks) {
        if (serverBins.contains(known.bin)) continue;
        const QString display = QString::fromLatin1(known.shortName);
        const QString key = normalizeKey(display);
        if (key.size() >= 2) keys.append({known.bin, display, key, {}});
    }
    for (const BankAlias& alias : kBankAliases) {
        const QString display = shortNameForBin(alias.bin);
        for (const QString& part : QString::fromLatin1(alias.aliases).split(QLatin1Char(','))) {
            const QString key = normalizeKey(part);
            if (key.size() >= 2) keys.append({alias.bin, display, key, {}});
        }
    }
    return keys;
}

QList<MatchKey> matchKeysFor(const QVariantList& serverBanks) {
    static QMutex mutex;
    static QVariantList cachedBanks;
    static QList<MatchKey> cachedKeys;
    const QMutexLocker locker(&mutex);
    if (cachedKeys.isEmpty() || !cachedBanks.isSharedWith(serverBanks)) {
        cachedBanks = serverBanks;
        cachedKeys = buildMatchKeys(serverBanks);
        for (MatchKey& key : cachedKeys) key.needle = QLatin1Char(' ') + key.key + QLatin1Char(' ');
    }
    return cachedKeys;
}

QList<Mention> findMentions(const QString& normalized, const QList<MatchKey>& keys) {
    const QString padded = QLatin1Char(' ') + normalized + QLatin1Char(' ');
    QList<Mention> found;
    for (const MatchKey& key : keys) {
        qsizetype from = 0;
        for (;;) {
            const qsizetype at = padded.indexOf(key.needle, from);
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

bool containsWord(const QString& normalized, std::span<const QLatin1String> words) {
    const QString padded = QLatin1Char(' ') + normalized + QLatin1Char(' ');
    return std::any_of(words.begin(), words.end(), [&padded](QLatin1String word) { return padded.contains(word); });
}

bool hasAccountKeyword(const QString& normalizedPrefix) {
    static constexpr std::array words{QLatin1String(" stk "), QLatin1String(" tk "), QLatin1String(" tai khoan "),
                                      QLatin1String(" account "), QLatin1String(" acc ")};
    return containsWord(normalizedPrefix, words);
}

bool hasOtherNumberKeyword(const QString& normalizedPrefix) {
    static constexpr std::array words{
        QLatin1String(" sdt "), QLatin1String(" dt "), QLatin1String(" tel "), QLatin1String(" phone "),
        QLatin1String(" hotline "), QLatin1String(" zalo "), QLatin1String(" mobile "), QLatin1String(" di dong "),
        QLatin1String(" dien thoai "), QLatin1String(" lien he "), QLatin1String(" cccd "), QLatin1String(" cmnd "),
        QLatin1String(" can cuoc "), QLatin1String(" mst "), QLatin1String(" ma so "), QLatin1String(" ma gd "),
        QLatin1String(" ma giao dich "), QLatin1String(" ma don "), QLatin1String(" ma van don "),
        QLatin1String(" don hang ")};
    return containsWord(normalizedPrefix, words);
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

bool looksLikeRoundAmount(const QString& digits) {
    return digits.size() <= 10 && !digits.startsWith(QLatin1Char('0')) && digits.endsWith(QLatin1String("000"));
}

bool mayHoldAccount(const QString& text) {
    int digits = 0;
    bool separated = false;
    for (const QChar ch : text) {
        if (ch.isDigit()) {
            if (++digits >= 7) return true;
            separated = false;
        } else if (digits > 0 && !separated
                   && (ch == QLatin1Char(' ') || ch == QLatin1Char('.') || ch == QLatin1Char('-'))) {
            separated = true;
        } else {
            digits = 0;
            separated = false;
        }
    }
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

struct NearBank {
    Mention mention;
    qsizetype line = -1;
    bool pure = false;
    bool transfer = false;
};

class NearbyLines {
public:
    NearbyLines(const QStringList& lines, const QList<MatchKey>& keys) : m_lines(lines), m_keys(keys) {
        qsizetype first = -1;
        qsizetype last = -1;
        for (qsizetype i = 0; i < lines.size(); ++i) {
            const bool account = isAccountLine(lines.at(i));
            m_accountLines.append(account);
            if (!account) continue;
            if (first < 0) first = i;
            last = i;
        }
        m_several = first != last;
        m_forward = !m_several || last + 1 < lines.size();
        m_backward = !m_several || first > 0;
    }

    NearBank bankAround(qsizetype index) {
        const NearBank before = m_backward ? bankTowards(index, -1) : NearBank{};
        const NearBank after = m_forward ? bankTowards(index, 1) : NearBank{};
        if (before.line < 0 || after.line < 0) return remember(before.line < 0 ? after : before, index);
        if (m_step != 0) return m_step > 0 ? after : before;
        return remember(after.line - index < index - before.line ? after : before, index);
    }

    QString holderAround(qsizetype index) {
        const QString after = m_forward ? holderTowards(index, 1) : QString();
        const QString before = m_backward ? holderTowards(index, -1) : QString();
        if (!after.isEmpty() && !before.isEmpty()) {
            if (!m_several || m_holderStep > 0) return after;
            return m_holderStep < 0 ? before : QString();
        }
        if (m_holderStep == 0 && after != before) m_holderStep = before.isEmpty() ? 1 : -1;
        return before.isEmpty() ? after : before;
    }

    bool followsOtherLabel(qsizetype index) const {
        return index > 0 && !m_accountLines.at(index - 1) && hasOtherNumberKeyword(normalizeKey(m_lines.at(index - 1)));
    }

private:
    static bool isAccountLine(const QString& line) {
        for (const QRegularExpressionMatch& match : accountPattern().globalMatch(line)) {
            const QString raw = match.captured(0);
            const QString digits = digitsOnly(raw);
            if (groupedAmountPattern().match(raw).hasMatch() || looksLikeRoundAmount(digits)) continue;
            if (!looksLikePhone(digits) || hasAccountKeyword(normalizeKey(line.left(match.capturedStart())))) return true;
        }
        return false;
    }

    NearBank remember(const NearBank& found, qsizetype index) {
        if (m_step == 0 && found.line >= 0) m_step = found.line > index ? 1 : -1;
        return found;
    }

    NearBank bankTowards(qsizetype index, int step) const {
        constexpr int kReach = 3;
        for (int distance = 1; distance <= kReach; ++distance) {
            const qsizetype at = index + distance * step;
            if (at < 0 || at >= m_lines.size() || m_accountLines.at(at)) break;
            const NearBank found = bankOnLine(at);
            if (found.line >= 0) return found;
        }
        return {};
    }

    NearBank bankOnLine(qsizetype at) const {
        static constexpr std::array transferWords{
            QLatin1String(" ck "), QLatin1String(" stk "), QLatin1String(" tk "), QLatin1String(" chuyen khoan "),
            QLatin1String(" tai khoan "), QLatin1String(" ngan hang "), QLatin1String(" bank ")};
        const QString normalized = normalizeKey(m_lines.at(at));
        for (const Mention& mention : findMentions(normalized, m_keys)) {
            const bool pure = withoutBank(normalized, mention).isEmpty();
            if (!pure && mention.key.key.size() < 3) continue;
            return {mention, at, pure, containsWord(normalized, transferWords)};
        }
        return {};
    }

    static QString withoutBank(const QString& normalized, const Mention& mention) {
        QString rest = QLatin1Char(' ') + normalized.left(mention.start) + QLatin1Char(' ') + normalized.mid(mention.end)
                       + QLatin1Char(' ');
        for (const char* filler : {" ngan hang ", " chi nhanh ", " bank ", " tmcp ", " nh ", " cn ", " pgd ", " vn "})
            rest.replace(QLatin1String(filler), QLatin1String(" "));
        return rest.simplified();
    }

    QString holderTowards(qsizetype index, int step) const {
        constexpr int kReach = 2;
        for (int distance = 1; distance <= kReach; ++distance) {
            const qsizetype at = index + distance * step;
            if (at < 0 || at >= m_lines.size() || m_accountLines.at(at)) break;
            const QString holder = holderOnLine(m_lines.at(at));
            if (!holder.isEmpty()) return holder;
        }
        return {};
    }

    QString holderOnLine(const QString& line) const {
        static constexpr std::array otherPhrases{
            QLatin1String(" chuyen khoan "), QLatin1String(" tai khoan "), QLatin1String(" noi dung "),
            QLatin1String(" thanh toan "), QLatin1String(" cam on "), QLatin1String(" so tien "),
            QLatin1String(" thong tin "), QLatin1String(" luu y "), QLatin1String(" chu y ")};
        const QString normalized = normalizeKey(line);
        if (isHolderLabel(normalized)) {
            const QRegularExpressionMatch labelled = labelledHolderPattern().match(line);
            if (labelled.hasMatch()) return labelled.captured(1).simplified();
        }
        if (containsWord(normalized, otherPhrases)) return {};
        const QList<Mention> mentions = findMentions(normalized, m_keys);
        if (mentions.isEmpty() || mentions.first().key.key.size() < 3) {
            const QRegularExpressionMatch match = uppercaseLinePattern().match(line);
            return match.hasMatch() ? match.captured(1).simplified() : QString();
        }
        return holderBesideBank(line, normalized, mentions.first());
    }

    static QString holderBesideBank(const QString& line, const QString& normalized, const Mention& mention) {
        static const QRegularExpression separators(QStringLiteral("[^\\p{L}\\p{N}]+"),
                                                   QRegularExpression::UseUnicodePropertiesOption);
        QStringList words = line.normalized(QString::NormalizationForm_C).split(separators, Qt::SkipEmptyParts);
        if (words.size() != normalized.count(QLatin1Char(' ')) + 1) return {};
        const qsizetype first = normalized.left(mention.start).count(QLatin1Char(' '));
        words.remove(first, mention.key.key.count(QLatin1Char(' ')) + 1);
        const QString rest = holderWithoutBankWords(words.join(QLatin1Char(' ')), mention.key.key);
        return uppercaseLinePattern().match(rest).hasMatch() ? rest : QString();
    }

    const QStringList& m_lines;
    const QList<MatchKey>& m_keys;
    QList<bool> m_accountLines;
    int m_step = 0;
    int m_holderStep = 0;
    bool m_several = false;
    bool m_forward = true;
    bool m_backward = true;
};

bool hasOnlyLabels(const QString& normalizedPrefix) {
    static const QStringList labels{QStringLiteral("bank"), QStringLiteral("banking"), QStringLiteral("so"),
                                    QStringLiteral("number"), QStringLiteral("no"), QStringLiteral("nh"),
                                    QStringLiteral("ngan"), QStringLiteral("hang"), QStringLiteral("ck"),
                                    QStringLiteral("chuyen"), QStringLiteral("khoan")};
    const QStringList words = normalizedPrefix.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return std::all_of(words.begin(), words.end(), [](const QString& word) { return labels.contains(word); });
}

QString holderAfterNumber(const QString& suffix) {
    const QRegularExpressionMatch match = holderPattern().match(suffix);
    return match.hasMatch() ? match.captured(1) : QString();
}

QString holderOnNextLine(const QString& line, const QString& bankKey) {
    const QRegularExpressionMatch match = uppercaseLinePattern().match(line);
    if (match.hasMatch()) return holderWithoutBankWords(match.captured(1), bankKey);
    if (!isHolderLabel(normalizeKey(line))) return {};
    const QRegularExpressionMatch labelled = labelledHolderPattern().match(line);
    return labelled.hasMatch() ? holderWithoutBankWords(labelled.captured(1), bankKey) : QString();
}

BankHint standaloneHint(NearbyLines& nearby, qsizetype index, const QString& number, const QString& suffix) {
    if (number.size() < 8 || nearby.followsOtherLabel(index)) return {};
    const QRegularExpressionMatch beside = holderPattern().match(suffix);
    if (!normalizeKey(beside.hasMatch() ? suffix.mid(beside.capturedEnd()) : suffix).isEmpty()) return {};
    const NearBank bank = nearby.bankAround(index);
    if (bank.line < 0) return {};
    const QString holder = beside.hasMatch() ? beside.captured(1).simplified() : nearby.holderAround(index);
    if (!bank.pure && !bank.transfer && holder.isEmpty()) return {};
    return {bank.mention.key.bin, bank.mention.key.displayName, number, holder};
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
    for (const MatchKey& key : matchKeysFor(serverBanks)) {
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

QList<BankHint> findPayableHints(const QString& text, const QVariantList& serverBanks) {
    QList<BankHint> hints = findHints(text, serverBanks);
    hints.removeIf([](const BankHint& hint) { return hint.bin <= 0; });
    return hints;
}

QList<BankHint> findHints(const QString& text, const QVariantList& serverBanks) {
    QList<BankHint> hints;
    if (text.size() < 7 || text.size() > 4000 || !mayHoldAccount(text)) return hints;
    const QList<MatchKey> keys = matchKeysFor(serverBanks);
    const QList<Mention> textMentions = findMentions(normalizeKey(text), keys);
    QStringList lines = text.split(QLatin1Char('\n'));
    lines.removeIf([](const QString& line) { return line.trimmed().isEmpty(); });
    NearbyLines nearby(lines, keys);
    QStringList seenNumbers;

    for (qsizetype index = 0; index < lines.size() && hints.size() < 4; ++index) {
        const QString& line = lines.at(index);
        QRegularExpressionMatchIterator it = accountPattern().globalMatch(line);
        if (!it.hasNext()) continue;
        const QList<Mention> lineMentions = findMentions(normalizeKey(line), keys);
        while (it.hasNext() && hints.size() < 4) {
            const QRegularExpressionMatch match = it.next();
            const QString raw = match.captured(0);
            const QString number = digitsOnly(raw);
            if (number.size() < 7 || number.size() > 19 || seenNumbers.contains(number)) continue;
            if (groupedAmountPattern().match(raw).hasMatch()) continue;

            const QString prefix = normalizeKey(line.left(match.capturedStart()));
            const QString suffix = line.mid(match.capturedEnd());
            const bool keyword = hasAccountKeyword(prefix);
            if (!keyword) {
                if (hasOtherNumberKeyword(prefix) || looksLikePhone(number) || looksLikeRoundAmount(number)) continue;
                if (startsWithAmountUnit(normalizeKey(suffix))) continue;
            }

            BankHint hint;
            if (lineMentions.isEmpty() && !keyword) {
                if (textMentions.isEmpty() || !hasOnlyLabels(prefix)) continue;
                hint = standaloneHint(nearby, index, number, suffix);
                if (hint.bin <= 0) continue;
            } else {
                Mention bank;
                if (!lineMentions.isEmpty()) bank = nearestMention(lineMentions, prefix.size());
                else if (const NearBank near = nearby.bankAround(index); near.line >= 0) bank = near.mention;
                else if (!textMentions.isEmpty()) bank = textMentions.first();
                const QString beside = holderAfterNumber(suffix);
                const QString holder = !beside.isEmpty() ? holderWithoutBankWords(beside, bank.key.key)
                                       : index + 1 < lines.size() ? holderOnNextLine(lines.at(index + 1), bank.key.key)
                                                                  : QString();
                hint = {bank.key.bin, bank.key.displayName, number, holder};
            }
            seenNumbers.append(number);
            hints.append(hint);
        }
    }
    return hints;
}

}
