#include "text_utils.h"

#include "../models/text_fold.h"

#include <QAbstractItemModel>
#include <QDate>
#include <QFontMetricsF>
#include <QHash>
#include <QJSValue>
#include <QDateTime>
#include <QRegularExpression>
#include <QSet>
#include <QSequentialIterable>
#include <QUrl>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <QTimeZone>

namespace Zalos::Core::Platform {

TextUtils::TextUtils(QObject* parent) : QObject(parent) {
    s_instance = this;
}

TextUtils::~TextUtils() {
    if (s_instance == this) s_instance = nullptr;
}

QString TextUtils::fold(const QString& text) const {
    return Zalos::Core::Models::foldForSearch(text);
}

bool TextUtils::isBlank(const QString& text) const {
    return text.trimmed().isEmpty();
}

QString TextUtils::dayLabel(double ts, bool english) const {
    if (ts <= 0 || ts < 946684800000.0) return {};
    const QDate day = QDateTime::fromMSecsSinceEpoch(qint64(ts)).date();
    const qint64 diff = day.daysTo(QDate::currentDate());
    if (diff == 0) return english ? QStringLiteral("Today") : QStringLiteral("Hôm nay");
    if (diff == 1) return english ? QStringLiteral("Yesterday") : QStringLiteral("Hôm qua");
    return day.toString(QStringLiteral("dd/MM/yyyy"));
}

QString TextUtils::dateLabel(double ts, bool english) const {
    if (ts <= 0 || ts < 946684800000.0) return {};
    const QDateTime when = QDateTime::fromMSecsSinceEpoch(qint64(ts));
    return when.toString(QStringLiteral("HH:mm")) + QLatin1Char(' ') + dayLabel(ts, english);
}

QString TextUtils::searchDate(double ts) const {
    if (ts < 946684800000.0) return {};
    const QDateTime when = QDateTime::fromMSecsSinceEpoch(qint64(ts));
    if (when.date() == QDate::currentDate()) return when.toString(QStringLiteral("HH:mm"));
    return when.date().toString(QStringLiteral("dd/MM/yy"));
}

QString TextUtils::localizeNotice(const QString& text, bool english) const {
    static const QStringList undoTexts{QStringLiteral("Tin nhắn đã thu hồi"), QStringLiteral("Tin nhắn đã được thu hồi"),
                                       QStringLiteral("Message recalled")};
    static const QStringList deleteTexts{QStringLiteral("Tin nhắn đã bị xóa"), QStringLiteral("Message deleted")};
    QString body = text;
    QString prefix;
    for (const QString& candidate : {QStringLiteral("Bạn: "), QStringLiteral("You: ")}) {
        if (body.startsWith(candidate)) {
            prefix = candidate;
            body = body.mid(candidate.size());
            break;
        }
    }
    const bool bracketed = body.size() >= 2 && body.startsWith(QLatin1Char('[')) && body.endsWith(QLatin1Char(']'));
    const QString bare = bracketed ? body.mid(1, body.size() - 2) : body;
    QString out = body;
    if (undoTexts.contains(bare)) out = english ? QStringLiteral("Message recalled") : QStringLiteral("Tin nhắn đã thu hồi");
    else if (deleteTexts.contains(bare)) out = english ? QStringLiteral("Message deleted") : QStringLiteral("Tin nhắn đã bị xóa");
    if (bracketed && out != body) out = QStringLiteral("[") + out + QStringLiteral("]");
    const QString localizedPrefix = prefix.isEmpty() ? QString()
                                    : (english ? QStringLiteral("You: ") : QStringLiteral("Bạn: "));
    return localizedPrefix + out;
}

QString TextUtils::flattenLines(const QString& text) const {
    static const QRegularExpression lineBreaks(QStringLiteral("[\\r\\n\\x{2028}\\x{2029}]+"));
    QString out = text;
    out.replace(lineBreaks, QStringLiteral(" "));
    return out;
}

QString TextUtils::trimmed(const QString& text) const {
    return text.trimmed();
}

bool TextUtils::startsWith(const QString& text, const QString& prefix) const {
    return text.startsWith(prefix);
}

QString TextUtils::substring(const QString& text, int from, int to) const {
    const int size = int(text.size());
    int a = qBound(0, from, size);
    int b = qBound(0, to, size);
    if (a > b) std::swap(a, b);
    return text.mid(a, b - a);
}

QString TextUtils::upper(const QString& text) const {
    return text.toUpper();
}

QString TextUtils::numberText(double value) const {
    if (value == qFloor(value) && qAbs(value) < 1e15) return QString::number(qint64(value));
    return QString::number(value, 'g', 15);
}

QString TextUtils::padTwo(int value) const {
    return QStringLiteral("%1").arg(value, 2, 10, QLatin1Char('0'));
}

double TextUtils::nowMs() const {
    return double(QDateTime::currentMSecsSinceEpoch());
}

QString TextUtils::urlEncode(const QString& text) const {
    static const QByteArray unreserved("-_.!~*'()");
    QString out;
    for (const unsigned char byte : text.toUtf8()) {
        const bool plain = (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9')
                           || unreserved.contains(char(byte));
        if (plain) {
            out.append(QLatin1Char(char(byte)));
        } else {
            out.append(QStringLiteral("%%1").arg(byte, 2, 16, QLatin1Char('0')).toUpper());
        }
    }
    return out;
}

QString TextUtils::urlText(const QVariant& url) const {
    if (url.canConvert<QUrl>()) return url.value<QUrl>().toString();
    return url.toString();
}

QVariantList TextUtils::sliceList(const QVariantList& list, int from, int to) const {
    const int size = int(list.size());
    int a = from < 0 ? qMax(0, size + from) : qMin(from, size);
    int b = to < 0 ? qMax(0, size + to) : qMin(to, size);
    QVariantList out;
    for (int i = a; i < b; ++i) out.append(list.at(i));
    return out;
}

namespace {
QString foldVietnameseSearch(const QString& input) {
    QString out;
    const QString decomposed = input.normalized(QString::NormalizationForm_KD);
    out.reserve(decomposed.size());
    for (const QChar ch : decomposed) {
        if (ch.category() == QChar::Mark_NonSpacing) continue;
        if (ch == QChar(0x0111) || ch == QChar(0x0110)) out.append(QLatin1Char('d'));
        else out.append(ch.toLower());
    }
    return out;
}
}

QVariantList TextUtils::filterInfoItems(const QVariantList& list, const QString& kind, const QString& query) const {
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) return list;
    const QString needle = foldVietnameseSearch(trimmed);
    if (needle.isEmpty()) return list;
    QVariantList out;
    for (const QVariant& entry : list) {
        const QVariantMap map = entry.toMap();
        bool matched = false;
        if (kind == QLatin1String("reminders")) {
            matched = foldVietnameseSearch(map.value(QStringLiteral("title")).toString()).contains(needle);
        } else if (kind == QLatin1String("members")) {
            matched = foldVietnameseSearch(map.value(QStringLiteral("name")).toString()).contains(needle)
                   || foldVietnameseSearch(map.value(QStringLiteral("id")).toString()).contains(needle);
        } else if (kind == QLatin1String("files") || kind == QLatin1String("links")) {
            matched = foldVietnameseSearch(map.value(QStringLiteral("title")).toString()).contains(needle)
                   || foldVietnameseSearch(map.value(QStringLiteral("url")).toString()).contains(needle);
        } else if (kind == QLatin1String("media")) {
            const bool isVideo = map.value(QStringLiteral("isVideo")).toBool();
            matched = foldVietnameseSearch(map.value(QStringLiteral("title")).toString()).contains(needle)
                   || foldVietnameseSearch(map.value(QStringLiteral("url")).toString()).contains(needle)
                   || foldVietnameseSearch(map.value(QStringLiteral("thumb")).toString()).contains(needle)
                   || (isVideo && (needle == QLatin1String("video") || needle == QLatin1String("clip")))
                   || (!isVideo && (needle == QLatin1String("anh") || needle == QLatin1String("photo") || needle == QLatin1String("image")));
        }
        if (matched) out.append(entry);
    }
    return out;
}

QVariantMap TextUtils::toggledKey(const QVariantMap& map, const QString& key) const {
    QVariantMap next;
    for (auto it = map.cbegin(); it != map.cend(); ++it) {
        if (it.key() != key && it.value().toBool()) next.insert(it.key(), it.value());
    }
    if (!map.value(key).toBool()) next.insert(key, true);
    return next;
}

int TextUtils::keyCount(const QVariantMap& map) const {
    return int(map.size());
}

double TextUtils::reminderMs(const QString& dateText, const QString& timeText) const {
    static const QRegularExpression dateRe(QStringLiteral("^(\\d{1,2})/(\\d{1,2})/(\\d{4})$"));
    static const QRegularExpression timeRe(QStringLiteral("^(\\d{1,2}):(\\d{2})$"));
    const QRegularExpressionMatch dm = dateRe.match(dateText.trimmed());
    const QRegularExpressionMatch tm = timeRe.match(timeText.trimmed());
    if (!dm.hasMatch() || !tm.hasMatch()) return -1;
    const int day = dm.captured(1).toInt();
    const int month = dm.captured(2).toInt();
    const int year = dm.captured(3).toInt();
    const int hour = tm.captured(1).toInt();
    const int minute = tm.captured(2).toInt();
    if (month < 1 || month > 12 || hour > 23 || minute > 59) return -1;
    const QDateTime when(QDate(year, month, day), QTime(hour, minute), QTimeZone::systemTimeZone());
    if (!when.isValid() || when.date().day() != day || when.date().month() != month) return -1;
    const double ms = double(when.toMSecsSinceEpoch());
    return ms > double(QDateTime::currentMSecsSinceEpoch()) ? ms : -1;
}

QString TextUtils::dueLabel(double ms, bool english) const {
    if (ms <= 0) return {};
    const QDateTime when = QDateTime::fromMSecsSinceEpoch(qint64(ms));
    const QString text = when.toString(QStringLiteral("dd/MM HH:mm"));
    const bool overdue = ms < double(QDateTime::currentMSecsSinceEpoch());
    if (english) return (overdue ? QStringLiteral("Overdue ") : QStringLiteral("Due ")) + text;
    return (overdue ? QStringLiteral("Quá hạn ") : QStringLiteral("Hạn ")) + text;
}

QVariantList TextUtils::rowsWithNameContaining(const QVariantList& rows, const QString& needle) const {
    QVariantList out;
    for (const QVariant& row : rows) {
        if (lower(row.toMap().value(QStringLiteral("name")).toString()).contains(needle)) out.append(row);
    }
    return out;
}

bool TextUtils::flagIn(const QVariantMap& map, const QString& key) const {
    return map.value(key).toBool();
}

QString TextUtils::lower(const QString& text) const {
    return text.toLower();
}

QString TextUtils::formatLocalTime(double ts, const QString& format) const {
    if (ts < 946684800000.0) return {};
    return QDateTime::fromMSecsSinceEpoch(qint64(ts)).toString(format);
}

QString TextUtils::fileExtension(const QString& name) const {
    const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot <= 0) return {};
    return name.mid(dot + 1).toLower();
}

QStringList TextUtils::keysOf(const QVariantMap& map) const {
    QStringList out;
    for (auto it = map.cbegin(); it != map.cend(); ++it) out.append(it.key());
    return out;
}

QString TextUtils::localDateText(qint64 ms) const {
    return QDateTime::fromMSecsSinceEpoch(ms).toString(QStringLiteral("dd/MM/yyyy"));
}

QString TextUtils::localTimeText(qint64 ms) const {
    return QDateTime::fromMSecsSinceEpoch(ms).toString(QStringLiteral("HH:mm"));
}

int TextUtils::paletteIndex(const QString& name) const {
    int hash = 0;
    for (const QChar ch : name) hash = (hash * 31 + int(ch.unicode())) % 7;
    return hash;
}

bool TextUtils::hasSixDigits(const QString& text) const {
    int run = 0;
    for (const QChar ch : text) {
        if (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) {
            if (++run >= 6) return true;
        } else {
            run = 0;
        }
    }
    return false;
}

QString TextUtils::avatarInitials(const QString& text) const {
    const QString clean = text.trimmed();
    QString first;
    QString lead;
    int words = 0;
    bool inWord = false;
    for (qsizetype i = 0; i < clean.size(); ++i) {
        const QChar ch = clean.at(i);
        if (ch.isSpace()) {
            inWord = false;
        } else if (!inWord) {
            inWord = true;
            ++words;
            const qsizetype len = ch.isHighSurrogate() && i + 1 < clean.size() && clean.at(i + 1).isLowSurrogate() ? 2 : 1;
            const QString grapheme = clean.mid(i, len);
            if (words == 1) first = grapheme;
            lead = grapheme;
            if (len == 2) ++i;
        }
    }
    if (words == 0) return {};
    if (words == 1) return first.toUpper();
    return (first + lead).toUpper();
}

QColor TextUtils::avatarPaletteColor(const QString& key, const QColor& fallback) const {
    if (key.isEmpty()) return fallback;
    static const QColor kPalette[7] = {
        QColor(0x02, 0x84, 0xC7),
        QColor(0x05, 0x96, 0x69),
        QColor(0xEA, 0x58, 0x0C),
        QColor(0xDC, 0x26, 0x26),
        QColor(0x7C, 0x3A, 0xED),
        QColor(0x25, 0x63, 0xEB),
        QColor(0x0D, 0x94, 0x88),
    };
    return kPalette[paletteIndex(key)];
}

QString TextUtils::mediaSourceUrl(const QVariant& url) const {
    const QString s = urlText(url);
    if (s.startsWith(QLatin1String("http://")) || s.startsWith(QLatin1String("https://"))) {
        return QStringLiteral("image://media/") + urlEncode(s);
    }
    return s;
}

QString TextUtils::roundedMediaSourceUrl(const QVariant& url, int radiusPx, bool topOnly, bool crop, int boxW, int boxH,
                                         int blurPx, const QColor& tint, int tintContrast) const {
    const QString s = urlText(url);
    if (s.isEmpty()) return {};
    if (radiusPx <= 0) return mediaSourceUrl(url);
    if (s.startsWith(QLatin1String("http://")) || s.startsWith(QLatin1String("https://"))
        || s.startsWith(QLatin1String("file://")) || s.startsWith(QLatin1String("qrc:/"))) {
        const bool tinted = tint.isValid() && tint.alpha() > 0;
        QString blur = (blurPx > 0 || tinted) ? QStringLiteral(":%1").arg(qBound(0, blurPx, 64)) : QString();
        if (tinted) {
            blur += QStringLiteral(":%1:%2").arg(tint.rgba(), 8, 16, QLatin1Char('0')).arg(qBound(0, tintContrast, 210));
        }
        return QStringLiteral("image://media/rr:%1:%2:%3:%4x%5%6/")
                   .arg(qBound(0, radiusPx, 256))
                   .arg(topOnly ? 1 : 0)
                   .arg(crop ? 1 : 0)
                   .arg(qBound(0, boxW, 4096))
                   .arg(qBound(0, boxH, 4096))
                   .arg(blur)
               + urlEncode(s);
    }
    return s;
}

QString TextUtils::fileSize(double bytes, bool english) const {
    if (bytes <= 0) return english ? QStringLiteral("Attachment") : QStringLiteral("Tệp đính kèm");
    if (bytes < 1024) return QString::number(qint64(bytes)) + QStringLiteral(" B");
    if (bytes < 1048576) return QString::number(bytes / 1024, 'f', 1) + QStringLiteral(" KB");
    if (bytes < 1073741824) return QString::number(bytes / 1048576, 'f', 1) + QStringLiteral(" MB");
    return QString::number(bytes / 1073741824, 'f', 2) + QStringLiteral(" GB");
}

int TextUtils::fileTypeIndex(const QString& ext) const {
    static const QHash<QString, int> kIndex = [] {
        static constexpr const char* kGroups[] = {
            "doc docx odt rtf pages",
            "xls xlsx xlsm xlsb csv tsv ods numbers",
            "ppt pptx odp key",
            "pdf epub mobi djvu",
            "gif jpg jpeg png svg webp bmp ico tif tiff heic heif avif psd ai fig xd sketch raw cr2 nef",
            "zip rar 7z tar gz tgz bz2 xz zst iso dmg cab",
            "mp4 mov avi mkv webm m4v mpg mpeg wmv flv 3gp ogv",
            "mp3 wav flac aac ogg oga opus m4a wma mid midi aiff",
            "js ts jsx tsx py cpp c h hpp cs java kt go rs rb php swift dart sh bash zsh ps1 bat sql html htm css scss json xml yaml yml toml ini env qml vue svelte",
            "exe msi apk aab ipa deb rpm appimage flatpak snap pkg jar bin run",
            "db sqlite sqlite3 bak zbak ttf otf woff woff2 dwg dxf stl obj fbx blend",
            "txt log md markdown rst tex srt vtt ass ics vcf",
        };
        QHash<QString, int> out;
        for (int i = 0; i < int(std::size(kGroups)); ++i) {
            const QStringList exts = QString::fromLatin1(kGroups[i]).split(QLatin1Char(' '));
            for (const QString& e : exts) out.insert(e, i);
        }
        return out;
    }();
    return kIndex.value(ext, 12);
}


QString TextUtils::relativeTime(double ts, const QString& fallback, double nowMs, bool english) const {
    if (ts < 946684800000.0) return fallback;
    const qint64 diffMin = qint64(std::floor((nowMs - ts) / 60000.0));
    if (diffMin < 1) return english ? QStringLiteral("Now") : QStringLiteral("Vừa xong");
    if (diffMin < 60) return QString::number(diffMin) + (english ? QStringLiteral(" min") : QStringLiteral(" phút"));
    const qint64 diffHour = diffMin / 60;
    if (diffHour < 24) return QString::number(diffHour) + (english ? QStringLiteral(" h") : QStringLiteral(" giờ"));
    const qint64 diffDay = diffHour / 24;
    if (diffDay < 7) return QString::number(diffDay) + (english ? QStringLiteral(" d") : QStringLiteral(" ngày"));
    return formatLocalTime(ts, QStringLiteral("dd/MM"));
}

QString TextUtils::dayKeyLabel(const QString& key, bool english) const {
    if (key.isEmpty()) return {};
    const QDate day = QDate::fromString(key, QStringLiteral("yyyy-MM-dd"));
    if (!day.isValid()) return key;
    const qint64 diff = day.daysTo(QDate::currentDate());
    if (diff == 0) return english ? QStringLiteral("Today") : QStringLiteral("Hôm nay");
    if (diff == 1) return english ? QStringLiteral("Yesterday") : QStringLiteral("Hôm qua");
    return day.toString(QStringLiteral("dd/MM/yyyy"));
}

QStringList TextUtils::toggledString(const QStringList& list, const QString& value) const {
    QStringList out = list;
    if (out.removeAll(value) == 0) out.append(value);
    return out;
}

QStringList TextUtils::stringsOf(const QVariantList& rows, const QString& key) const {
    QStringList out;
    out.reserve(rows.size());
    for (const QVariant& row : rows) {
        const QString value = row.toMap().value(key).toString();
        if (!value.isEmpty()) out.append(value);
    }
    return out;
}

double TextUtils::sumForIds(const QVariantList& rows, const QString& idKey, const QStringList& ids, const QString& valueKey) const {
    if (ids.isEmpty()) return 0;
    const QSet<QString> wanted(ids.cbegin(), ids.cend());
    double total = 0;
    for (const QVariant& row : rows) {
        const QVariantMap map = row.toMap();
        if (wanted.contains(map.value(idKey).toString())) total += map.value(valueKey).toDouble();
    }
    return total;
}

QVariantList TextUtils::toggledInt(const QVariantList& list, int value) const {
    QVariantList out;
    bool found = false;
    for (const QVariant& v : list) {
        if (v.toInt() == value) found = true;
        else out.append(v);
    }
    if (!found) out.append(value);
    return out;
}

QVariantList TextUtils::exclusiveInt(const QVariantList& list, int value) const {
    for (const QVariant& v : list) {
        if (v.toInt() == value) return {};
    }
    return {QVariant(value)};
}

QList<int> TextUtils::indexRange(int count) const {
    QList<int> out;
    out.reserve(qMax(0, count));
    for (int i = 0; i < count; ++i) out.append(i);
    return out;
}

QList<int> TextUtils::toggledIndex(const QList<int>& list, int value) const {
    QList<int> out;
    for (const int v : list) {
        if (v != value) out.append(v);
    }
    if (out.size() == list.size()) out.append(value);
    return out;
}

QVariantList TextUtils::votedOptionIds(const QVariantList& options) const {
    QVariantList out;
    for (const QVariant& option : options) {
        const QVariantMap map = option.toMap();
        if (map.value(QStringLiteral("voted")).toBool()) out.append(map.value(QStringLiteral("optionId")));
    }
    return out;
}

QStringList TextUtils::reversedTail(const QStringList& list, int count) const {
    QStringList out;
    const int n = qBound(0, count, int(list.size()));
    for (int i = 0; i < n; ++i) out.append(list.at(list.size() - 1 - i));
    return out;
}

qreal TextUtils::maxModelTextWidth(const QVariant& model, const QString& textRole, const QFont& font) const {
    if (!model.isValid() || model.isNull()) return 0.0;
    QVariant unwrapped = model;
    if (unwrapped.typeId() == qMetaTypeId<QJSValue>()) {
        unwrapped = unwrapped.value<QJSValue>().toVariant();
    }
    const QFontMetricsF fm(font);
    qreal widest = 0.0;
    auto measureText = [&fm, &widest](const QString& text) {
        if (!text.isEmpty()) widest = qMax(widest, fm.horizontalAdvance(text));
    };
    if (const auto* itemModel = qobject_cast<const QAbstractItemModel*>(unwrapped.value<QObject*>())) {
        int roleId = textRole.isEmpty() ? Qt::DisplayRole : itemModel->roleNames().key(textRole.toUtf8(), -1);
        if (roleId < 0 && textRole == QLatin1String("display")) roleId = Qt::DisplayRole;
        if (roleId < 0) return 0.0;
        const int rows = itemModel->rowCount();
        for (int i = 0; i < rows; ++i) {
            measureText(itemModel->data(itemModel->index(i, 0), roleId).toString());
        }
        return widest;
    }
    if (unwrapped.typeId() == QMetaType::QStringList) {
        for (const QString& text : unwrapped.toStringList()) measureText(text);
        return widest;
    }
    const QByteArray roleBytes = textRole.toUtf8();
    auto measureItem = [&](const QVariant& rawItem) {
        QVariant entry = rawItem;
        if (entry.typeId() == qMetaTypeId<QJSValue>()) {
            entry = entry.value<QJSValue>().toVariant();
        }
        if (textRole.isEmpty()) {
            measureText(entry.toString());
        } else if (entry.typeId() == QMetaType::QVariantMap) {
            measureText(entry.toMap().value(textRole).toString());
        } else if (const QObject* obj = entry.value<QObject*>()) {
            measureText(obj->property(roleBytes.constData()).toString());
        } else if (entry.canConvert<QVariantMap>()) {
            measureText(entry.toMap().value(textRole).toString());
        } else {
            measureText(entry.toString());
        }
    };
    if (unwrapped.canConvert<QVariantList>()) {
        const QVariantList items = unwrapped.toList();
        for (const QVariant& item : items) measureItem(item);
        return widest;
    }
    if (unwrapped.canConvert<QSequentialIterable>()) {
        const QSequentialIterable seq = unwrapped.value<QSequentialIterable>();
        for (const QVariant& item : seq) measureItem(item);
        return widest;
    }
    return 0.0;
}

}
