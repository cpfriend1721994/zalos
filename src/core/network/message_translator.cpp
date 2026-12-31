#include "message_translator.h"

#include "safe_network_access_manager.h"
#include "base/timeouts.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QUrlQuery>

#include <algorithm>
#include <array>
#include <utility>

namespace Zalos::Core::Network {

namespace {

constexpr qint64 kMaxReplyBytes = 1024 * 1024;
constexpr int kMaxWebChars = 5000;

struct LanguageName {
    const char* code;
    const char* vi;
    const char* en;
};

constexpr std::array kLanguageNames{
    LanguageName{"ar", "tiếng Ả Rập", "Arabic"},
    LanguageName{"de", "tiếng Đức", "German"},
    LanguageName{"en", "tiếng Anh", "English"},
    LanguageName{"es", "tiếng Tây Ban Nha", "Spanish"},
    LanguageName{"fr", "tiếng Pháp", "French"},
    LanguageName{"hi", "tiếng Hindi", "Hindi"},
    LanguageName{"id", "tiếng Indonesia", "Indonesian"},
    LanguageName{"it", "tiếng Ý", "Italian"},
    LanguageName{"ja", "tiếng Nhật", "Japanese"},
    LanguageName{"km", "tiếng Khmer", "Khmer"},
    LanguageName{"ko", "tiếng Hàn", "Korean"},
    LanguageName{"lo", "tiếng Lào", "Lao"},
    LanguageName{"ms", "tiếng Mã Lai", "Malay"},
    LanguageName{"pt", "tiếng Bồ Đào Nha", "Portuguese"},
    LanguageName{"ru", "tiếng Nga", "Russian"},
    LanguageName{"th", "tiếng Thái", "Thai"},
    LanguageName{"vi", "tiếng Việt", "Vietnamese"},
    LanguageName{"zh", "tiếng Trung", "Chinese"},
    LanguageName{"zh-CN", "tiếng Trung (giản thể)", "Chinese (Simplified)"},
    LanguageName{"zh-TW", "tiếng Trung (phồn thể)", "Chinese (Traditional)"},
};

constexpr std::array kTargetLanguages{"vi", "en", "zh-CN", "zh-TW", "ja", "ko", "th", "lo", "km", "fr", "de", "ru"};

QString knownTarget(const QString& code) {
    for (const char* target : kTargetLanguages) {
        if (code == QLatin1String(target)) return code;
    }
    return QStringLiteral("vi");
}

bool hasLatinLetter(const QString& text) {
    return std::any_of(text.cbegin(), text.cend(), [](QChar c) { return c.isLetter() && c.script() == QChar::Script_Latin; });
}

QString baseLanguage(const QString& code) {
    return code.section(QLatin1Char('-'), 0, 0).toLower();
}

bool writesInLatin(const QString& target) {
    static const QSet<QString> kLatinTargets{QStringLiteral("vi"), QStringLiteral("en"), QStringLiteral("fr"),
                                             QStringLiteral("de")};
    return kLatinTargets.contains(baseLanguage(target));
}

QUrl withTarget(const QUrl& endpoint, const QString& target) {
    QUrl url = endpoint;
    QUrlQuery query(url);
    query.addQueryItem(QStringLiteral("sl"), QStringLiteral("auto"));
    query.addQueryItem(QStringLiteral("tl"), target);
    url.setQuery(query);
    return url;
}

}

MessageTranslator::MessageTranslator(SaveFn save, QObject* parent)
    : QObject(parent), m_save(std::move(save)),
      m_primaryUrl(QStringLiteral("https://translate.googleapis.com/translate_a/single?client=gtx&dt=t&dj=1")),
      m_fallbackUrl(QStringLiteral("https://clients5.google.com/translate_a/t?client=dict-chrome-ex")) {}

void MessageTranslator::restore(const QString& mode, const QString& target) {
    m_mode = mode == QLatin1String("on") || mode == QLatin1String("off") ? mode : QStringLiteral("ask");
    m_target = knownTarget(target);
    emit settingsChanged();
}

void MessageTranslator::setMode(const QString& mode) {
    if (m_mode == mode) return;
    m_mode = mode;
    if (m_save) m_save(QStringLiteral("settings/messageTranslation"), m_mode);
    if (!enabled()) reset();
    emit settingsChanged();
}

void MessageTranslator::setEnabled(bool enabled) {
    if (enabled == this->enabled()) return;
    setMode(enabled ? QStringLiteral("ask") : QStringLiteral("off"));
}

void MessageTranslator::acceptConsent() {
    if (m_mode == QLatin1String("ask")) setMode(QStringLiteral("on"));
}

void MessageTranslator::setTargetLanguage(const QString& language) {
    const QString normalized = knownTarget(language);
    if (m_target == normalized) return;
    m_target = normalized;
    if (m_save) m_save(QStringLiteral("settings/messageTranslationTarget"), m_target);
    reset();
    emit settingsChanged();
}

void MessageTranslator::setChoice(const QString& choice) {
    const bool wanted = choice != QLatin1String("off");
    if (wanted) setTargetLanguage(choice);
    setEnabled(wanted);
}

QStringList MessageTranslator::targetLanguages() {
    QStringList codes;
    codes.reserve(qsizetype(kTargetLanguages.size()));
    for (const char* target : kTargetLanguages) codes.append(QLatin1String(target));
    return codes;
}

void MessageTranslator::reset() {
    const bool hadEntries = !m_entries.isEmpty();
    m_entries.clear();
    if (m_network) {
        const QList<QNetworkReply*> replies = m_network->findChildren<QNetworkReply*>();
        for (QNetworkReply* reply : replies) reply->abort();
    }
    if (hadEntries) touch();
}

void MessageTranslator::touch() {
    ++m_revision;
    emit changed();
}

void MessageTranslator::translate(const QString& msgId, const QString& text) {
    if (m_mode != QLatin1String("on") || msgId.isEmpty() || text.trimmed().isEmpty()) return;
    const QString state = stateOf(msgId);
    if (state == QLatin1String("loading") || state == QLatin1String("done")) return;
    Entry entry;
    entry.token = ++m_nextToken;
    const bool tooLong = text.size() > kMaxChars;
    entry.state = tooLong ? QStringLiteral("toolong") : QStringLiteral("loading");
    m_entries.remove(msgId);
    m_entries.insert(msgId, entry);
    touch();
    if (!tooLong) request(msgId, entry.token, text, m_preferred);
}

void MessageTranslator::hide(const QString& msgId) {
    if (m_entries.remove(msgId) > 0) touch();
}

QString MessageTranslator::stateOf(const QString& msgId) const {
    return m_entries.value(msgId).state;
}

QString MessageTranslator::textOf(const QString& msgId) const {
    return m_entries.value(msgId).text;
}

QString MessageTranslator::sourceOf(const QString& msgId) const {
    return m_entries.value(msgId).source;
}

QString MessageTranslator::languageName(const QString& code, bool english) const {
    for (const QString& wanted : {code, baseLanguage(code)}) {
        for (const LanguageName& name : kLanguageNames) {
            if (wanted == QLatin1String(name.code)) return QString::fromUtf8(english ? name.en : name.vi);
        }
    }
    return {};
}

QString MessageTranslator::noteText(const QString& state, const QString& sourceName, const QString& targetName,
                                    bool english) const {
    const auto pick = [english](const QString& vi, const QString& en) { return english ? en : vi; };
    if (state == QLatin1String("loading")) return pick(QStringLiteral("Đang dịch…"), QStringLiteral("Translating…"));
    if (state == QLatin1String("done")) {
        if (sourceName.isEmpty()) return pick(QStringLiteral("Dịch bởi Google"), QStringLiteral("Translated by Google"));
        return pick(QStringLiteral("Dịch từ "), QStringLiteral("Translated from ")) + sourceName + QStringLiteral(" · Google");
    }
    if (state == QLatin1String("same"))
        return pick(QStringLiteral("Tin này đã là "), QStringLiteral("This message is already in ")) + targetName;
    if (state == QLatin1String("nothing"))
        return pick(QStringLiteral("Tin này không có gì để dịch"), QStringLiteral("Nothing to translate in this message"));
    if (state == QLatin1String("toolong"))
        return pick(QStringLiteral("Tin này quá dài để dịch"), QStringLiteral("This message is too long to translate"));
    if (state == QLatin1String("limited"))
        return pick(QStringLiteral("Google đang giới hạn lượt dịch, vui lòng thử lại sau"),
                    QStringLiteral("Google is limiting translations, please try again later"));
    if (state == QLatin1String("offline"))
        return pick(QStringLiteral("Chưa dịch được, vui lòng kiểm tra kết nối mạng"),
                    QStringLiteral("Couldn't translate, please check your connection"));
    return pick(QStringLiteral("Chưa dịch được"), QStringLiteral("Couldn't translate"));
}

QString MessageTranslator::webUrl(const QString& text) const {
    QString shortened = text.left(kMaxWebChars);
    if (!shortened.isEmpty() && shortened.back().isHighSurrogate()) shortened.chop(1);
    return QStringLiteral("https://translate.google.com/?sl=auto&tl=") + m_target + QStringLiteral("&op=translate&text=")
           + QString::fromLatin1(QUrl::toPercentEncoding(shortened));
}

std::optional<MessageTranslator::Translation> MessageTranslator::parsePrimary(const QByteArray& body) {
    const QJsonObject root = QJsonDocument::fromJson(body).object();
    Translation result;
    const QJsonArray sentences = root.value(QLatin1String("sentences")).toArray();
    for (const QJsonValue& sentence : sentences) {
        result.text += sentence.toObject().value(QLatin1String("trans")).toString();
    }
    if (result.text.trimmed().isEmpty()) return std::nullopt;
    result.source = root.value(QLatin1String("src")).toString();
    return result;
}

std::optional<MessageTranslator::Translation> MessageTranslator::parseFallback(const QByteArray& body) {
    const QJsonValue first = QJsonDocument::fromJson(body).array().at(0);
    Translation result;
    if (first.isArray()) {
        const QJsonArray pair = first.toArray();
        result.text = pair.at(0).toString();
        result.source = pair.at(1).toString();
    } else {
        result.text = first.toString();
    }
    if (result.text.trimmed().isEmpty()) return std::nullopt;
    return result;
}

int MessageTranslator::leftoverEnglish(const QString& source, const QString& translated, const QString& target) {
    if (baseLanguage(target) == QLatin1String("en")) return 0;
    static const QRegularExpression kLatinRun(
        QStringLiteral(R"re((?<![\p{L}\p{M}])[A-Za-z'’]+(?:[ ,;:()"-]+[A-Za-z'’]+){4,}(?![\p{L}\p{M}]))re"));
    static const QRegularExpression kWord(QStringLiteral("[a-z]+"));
    static const QSet<QString> kEnglishOnly{
        QStringLiteral("the"),  QStringLiteral("and"),   QStringLiteral("are"),  QStringLiteral("is"),
        QStringLiteral("of"),   QStringLiteral("to"),    QStringLiteral("with"), QStringLiteral("that"),
        QStringLiteral("this"), QStringLiteral("should"), QStringLiteral("have"), QStringLiteral("has"),
        QStringLiteral("you"),  QStringLiteral("your"),  QStringLiteral("from"), QStringLiteral("be"),
        QStringLiteral("it"),   QStringLiteral("we"),    QStringLiteral("for"),  QStringLiteral("they"),
        QStringLiteral("our"),  QStringLiteral("my"),    QStringLiteral("can")};
    static const QSet<QString> kSharedWithLatin{
        QStringLiteral("a"),  QStringLiteral("an"), QStringLiteral("i"),  QStringLiteral("am"),   QStringLiteral("in"),
        QStringLiteral("on"), QStringLiteral("at"), QStringLiteral("or"), QStringLiteral("will"), QStringLiteral("was"),
        QStringLiteral("he"), QStringLiteral("me"), QStringLiteral("not")};
    const bool latinTarget = writesInLatin(target);
    const QString original = source.simplified();
    int leftover = 0;
    for (auto runs = kLatinRun.globalMatch(translated); runs.hasNext();) {
        const QString run = runs.next().captured().simplified();
        if (original.contains(run, Qt::CaseInsensitive)) continue;
        int words = 0;
        int english = 0;
        const QString lowered = run.toLower();
        for (auto matches = kWord.globalMatch(lowered); matches.hasNext();) {
            const QString word = matches.next().captured();
            ++words;
            if (kEnglishOnly.contains(word) || (!latinTarget && kSharedWithLatin.contains(word))) ++english;
        }
        if (english >= 2) leftover += words;
    }
    return leftover;
}

void MessageTranslator::setEndpointsForTesting(const QUrl& primary, const QUrl& fallback) {
    m_primaryUrl = primary;
    m_fallbackUrl = fallback;
}

void MessageTranslator::request(const QString& msgId, quint64 token, const QString& text, Endpoint endpoint,
                                const std::optional<Translation>& draft) {
    if (!m_network) m_network = new SafeNetworkAccessManager(this);
    QNetworkRequest request(withTarget(endpoint == Endpoint::Primary ? m_primaryUrl : m_fallbackUrl, m_target));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded;charset=UTF-8"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(Timeouts::kRequestMs);
    QNetworkReply* reply = m_network->post(request, QByteArrayLiteral("q=") + QUrl::toPercentEncoding(text));
    connect(reply, &QNetworkReply::readyRead, reply, [reply]() {
        if (reply->bytesAvailable() > kMaxReplyBytes) reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, msgId, token, text, endpoint, draft]() {
        reply->deleteLater();
        handleReply(reply, msgId, token, text, endpoint, draft);
    });
}

void MessageTranslator::handleReply(QNetworkReply* reply, const QString& msgId, quint64 token, const QString& text,
                                    Endpoint endpoint, const std::optional<Translation>& draft) {
    if (m_entries.value(msgId).token != token) return;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    Entry result;
    if (!draft && (status == 429 || (status >= 300 && status < 400))) {
        if (endpoint == Endpoint::Primary) {
            request(msgId, token, text, Endpoint::Fallback);
            return;
        }
        m_preferred = Endpoint::Primary;
        result.state = QStringLiteral("limited");
        finish(msgId, token, result);
        return;
    }
    std::optional<Translation> parsed;
    if (reply->error() == QNetworkReply::NoError) {
        const QByteArray body = reply->readAll();
        parsed = endpoint == Endpoint::Primary ? parsePrimary(body) : parseFallback(body);
    }
    if (parsed && endpoint == Endpoint::Primary && leftoverEnglish(text, parsed->text, m_target) > 0) {
        request(msgId, token, text, Endpoint::Fallback, parsed);
        return;
    }
    const bool replyParsed = parsed.has_value();
    if (draft
        && (!parsed || leftoverEnglish(text, parsed->text, m_target) >= leftoverEnglish(text, draft->text, m_target))) {
        parsed = draft;
    }
    if (endpoint == Endpoint::Fallback) m_preferred = replyParsed ? Endpoint::Fallback : Endpoint::Primary;
    if (!parsed) {
        if (endpoint == Endpoint::Primary) {
            request(msgId, token, text, Endpoint::Fallback);
            return;
        }
        result.state = status > 0 ? QStringLiteral("failed") : QStringLiteral("offline");
        finish(msgId, token, result);
        return;
    }
    if (parsed->source == QLatin1String("en") && !hasLatinLetter(text)) parsed->source.clear();
    if (parsed->text.trimmed() == text.trimmed()) {
        result.state = baseLanguage(parsed->source) == baseLanguage(m_target) ? QStringLiteral("same") : QStringLiteral("nothing");
    } else {
        result.state = QStringLiteral("done");
        result.text = parsed->text.trimmed();
        result.source = parsed->source;
    }
    finish(msgId, token, result);
}

void MessageTranslator::finish(const QString& msgId, quint64 token, const Entry& result) {
    Entry entry = result;
    entry.token = token;
    m_entries.insert(msgId, entry);
    touch();
}

}
