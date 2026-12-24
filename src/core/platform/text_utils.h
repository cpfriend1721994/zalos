#pragma once

#include <QColor>
#include <QFont>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Platform {

double parseReminderMs(const QString& dateText, const QString& timeText);

class TextUtils : public QObject {
    Q_OBJECT

public:
    explicit TextUtils(QObject* parent = nullptr);
    ~TextUtils() override;
    static inline TextUtils* s_instance = nullptr;

    Q_INVOKABLE QString fold(const QString& text) const;
    Q_INVOKABLE bool isBlank(const QString& text) const;
    Q_INVOKABLE QString dayLabel(double ts, bool english) const;
    Q_INVOKABLE QString dateLabel(double ts, bool english) const;
    Q_INVOKABLE QString searchDate(double ts) const;
    Q_INVOKABLE QString fileSize(double bytes, bool english) const;
    Q_INVOKABLE QString localizeNotice(const QString& text, bool english) const;
    Q_INVOKABLE QString flattenLines(const QString& text) const;
    Q_INVOKABLE QString trimmed(const QString& text) const;
    Q_INVOKABLE bool startsWith(const QString& text, const QString& prefix) const;
    Q_INVOKABLE bool contains(const QString& text, const QString& needle) const;
    Q_INVOKABLE QString substring(const QString& text, int from, int to) const;
    Q_INVOKABLE QString withPreedit(const QString& text, const QString& preedit, int cursor) const;
    Q_INVOKABLE QString upper(const QString& text) const;
    Q_INVOKABLE QString numberText(double value) const;
    Q_INVOKABLE QString padTwo(int value) const;
    Q_INVOKABLE QString clockText(double seconds) const;
    Q_INVOKABLE double nowMs() const;
    Q_INVOKABLE double nextHourMs(int hour) const;
    Q_INVOKABLE QString urlEncode(const QString& text) const;
    Q_INVOKABLE QString urlText(const QVariant& url) const;
    Q_INVOKABLE QVariantList sliceList(const QVariantList& list, int from, int to) const;
    Q_INVOKABLE QVariantList filterInfoItems(const QVariantList& list, const QString& kind, const QString& query) const;
    Q_INVOKABLE double reminderMs(const QString& dateText, const QString& timeText) const;
    Q_INVOKABLE QString dueLabel(double ms, bool english) const;
    Q_INVOKABLE QString lower(const QString& text) const;
    Q_INVOKABLE QString formatLocalTime(double ts, const QString& format) const;
    Q_INVOKABLE QString fullTimestamp(double ts, const QString& fallback) const;
    Q_INVOKABLE QString fileExtension(const QString& name) const;
    Q_INVOKABLE QStringList keysOf(const QVariantMap& map) const;
    Q_INVOKABLE QString localDateText(qint64 ms) const;
    Q_INVOKABLE QString localTimeText(qint64 ms) const;
    Q_INVOKABLE int paletteIndex(const QString& name) const;
    Q_INVOKABLE bool hasSixDigits(const QString& text) const;
    Q_INVOKABLE QString avatarInitials(const QString& text) const;
    Q_INVOKABLE bool isPlaceholderName(const QString& text) const;
    Q_INVOKABLE QString mediaSourceUrl(const QVariant& url) const;
    Q_INVOKABLE QString roundedMediaSourceUrl(const QVariant& url, int radiusPx, bool topOnly, bool crop, int boxW, int boxH,
                                              int blurPx = 0, const QColor& tint = QColor(),
                                              int tintContrast = 0) const;
    Q_INVOKABLE int fileTypeIndex(const QString& ext) const;
    Q_INVOKABLE QString relativeTime(double ts, const QString& fallback, double nowMs, bool english) const;
    Q_INVOKABLE QString dayKeyLabel(const QString& key, bool english) const;
    Q_INVOKABLE QStringList stringsOf(const QVariantList& rows, const QString& key) const;
    Q_INVOKABLE double sumForIds(const QVariantList& rows, const QString& idKey, const QStringList& ids, const QString& valueKey) const;
    Q_INVOKABLE QList<int> indexRange(int count) const;
    Q_INVOKABLE QList<int> toggledIndex(const QList<int>& list, int value) const;
    Q_INVOKABLE QVariantList votedOptionIds(const QVariantList& options) const;
    Q_INVOKABLE QStringList reversedTail(const QStringList& list, int count) const;
    Q_INVOKABLE qreal maxModelTextWidth(const QVariant& model, const QString& textRole, const QFont& font) const;
};

}
