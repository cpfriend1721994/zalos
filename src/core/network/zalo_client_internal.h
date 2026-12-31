#pragma once

#include "zalo_client.h"
#include "base/json_view.h"
#include "bank_card_json.h"
#include "message_parse_helpers.h"
#include "profile_json.h"
#include "reaction_catalog.h"
#include <QCollator>
#include <QJsonDocument>
#include <QRegularExpression>

#include <algorithm>
#include <utility>
#include <vector>


namespace Zalos::Core::Network::Detail {

bool isGroupCallEndedText(const QString& text);
bool isGroupCallStartTitle(const QString& title);
void applyGroupCallCard(Models::MessageItem& item, QString& label, bool ended, bool english,
                        const QString& callId = QString(), const QString& hostId = QString(), bool video = false);
bool isProtocolName(const QString& text);
QString displayServerText(const QString& text);
QString localizedServerNotice(const QString& text, bool english);
bool isFriendSystemNoticeText(const QString& text);
bool isPinSystemNoticeText(const QString& text);
qint64 groupTopicPollId(const QJsonObject& data);
void storeDeclaredMediaSize(Models::MessageItem* item, const QJsonObject& params, const char* wKey, const char* hKey);
QString quoteTypeOf(const QJsonObject& quote);
bool isJsonLiteral(const QString& s);
bool isWebUrl(const QString& s);
bool isVideoUrl(const QString& s);
bool isImageUrlOrName(const QString& s);
QString cleanQuoteText(const QString& raw);
QString quoteCaption(const QString& raw);
QString firstNonEmpty(std::initializer_list<QString> values);
void applyRecalled(Models::MessageItem* item, const QString& text, const QString& kind, bool dropExtra = false);
void mergeSeenUids(QStringList* into, const QJsonArray& from);
void mergeSeenUids(QStringList* into, const QStringList& from);
int leadingSpaces(const QString& text);
QJsonArray composerMentions(const QVariantList& mentionList, int lead, qsizetype length);
QJsonArray composerStyles(const QVariantList& styleList, int lead, qsizetype length);


template <typename Row>
QList<Row> sortedByName(QList<Row> rows, QString Row::*name) {
    QCollator collator;
    std::vector<std::pair<QCollatorSortKey, Row>> keyed;
    keyed.reserve(size_t(rows.size()));
    for (Row& row : rows) keyed.emplace_back(collator.sortKey(row.*name), std::move(row));
    std::ranges::sort(keyed, [](const auto& a, const auto& b) { return a.first < b.first; });
    rows.clear();
    for (auto& entry : keyed) rows.append(std::move(entry.second));
    return rows;
}

constexpr int kGroupInfoBatch = 50;
constexpr int kProfileInfoBatch = 100;

enum ControlRefreshFlag : int {
    RefreshAlias = 1 << 0,
    RefreshAccount = 1 << 1,
    RefreshPresence = 1 << 2,
    RefreshMute = 1 << 3,
    RefreshArchived = 1 << 4,
    RefreshAutoDelete = 1 << 5,
    RefreshServerSettings = 1 << 6,
    RefreshQuickMessages = 1 << 7,
};

}
