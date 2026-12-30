#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QMap>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <iterator>
#include <utility>

namespace Zalos::Core::Network::Detail {

struct ReactionDef {
    const char* key;
    const char* icon;
    int rType;
    const char* emoji;
};

constexpr ReactionDef kReactions[] = {
    {"heart", "/-heart", 5, "❤️"},  {"like", "/-strong", 3, "👍"}, {"haha", ":>", 0, "😆"},
    {"wow", ":o", 32, "😮"},        {"cry", ":-((", 2, "😢"},      {"angry", ":-h", 20, "😡"},
    {"kiss", ":-*", 8, "😘"},       {"tears_of_joy", ":')", 7, "😂"}, {"rose", "/-rose", 120, "🌹"},
    {"broken_heart", "/-break", 65, "💔"}, {"dislike", "/-weak", 4, "👎"}, {"love", ";xx", 29, "😍"},
    {"ok", "/-ok", 68, "👌"},       {"pray", "_()_", 73, "🙇"},    {"thanks", "/-thanks", 70, "🙏"},
    {"shit", "/-shit", 66, "💩"},   {"confused", ";-/", 51, "😖"}, {"wink", ";-)", 45, "😉"},
    {"fade", "/-fade", 121, "🥀"},  {"sun", "/-li", 67, "⚡"},     {"birthday", "/-bd", 126, "🎂"},
    {"bomb", "/-bome", 127, "💣"},  {"peace", "/-v", 69, "✌️"},    {"punch", "/-punch", 71, "👊"},
    {"share", "/-share", 72, "🤝"}, {"no", "/-no", 131, "🙅"},     {"bad", "/-bad", 132, "😒"},
    {"love_you", "/-loveu", 133, "🫶"}, {"sad", "--b", 1, "😓"},   {"very_sad", ":((", 16, "😭"},
    {"cool", "x-)", 21, "😄"},      {"nerd", "8-)", 22, "🤓"},     {"big_smile", ";-d", 23, "🤪"},
    {"sunglasses", "b-)", 26, "😎"}, {"neutral", ":--|", 30, "😑"}, {"sad_face", "p-(", 35, "😩"},
    {"bye", ":-bye", 36, "🙋"},     {"sleepy", "|-)", 38, "🥱"},   {"wipe", ":wipe", 39, "😅"},
    {"dig", ":-dig", 42, "🤨"},     {"anguish", "&-(", 44, "😠"},  {"handclap", ":handclap", 46, "👏"},
    {"angry_face", ">-|", 47, "🙄"}, {"f_chair", ":-f", 48, "😪"}, {"l_chair", ":-l", 49, "😔"},
    {"r_chair", ":-r", 50, "😕"},   {"silent", ";-x", 52, "🤬"},   {"surprise", ":-o", 53, "🤯"},
    {"embarrassed", ";-s", 54, "🤢"}, {"afraid", ";-a", 60, "🥳"}, {"sad2", ":-<", 61, "🥺"},
    {"big_laugh", ":))", 62, "🤣"}, {"rich", "$-)", 63, "🤩"},     {"beer", "/-beer", 99, "🍺"},
};

inline const QHash<QString, const ReactionDef*>& reactionsByIcon() {
    static const QHash<QString, const ReactionDef*> map = []() {
        QHash<QString, const ReactionDef*> m;
        m.reserve(int(std::size(kReactions)));
        for (const auto& r : kReactions) m.insert(QString::fromLatin1(r.icon), &r);
        return m;
    }();
    return map;
}

inline const QHash<int, const ReactionDef*>& reactionsByType() {
    static const QHash<int, const ReactionDef*> map = []() {
        QHash<int, const ReactionDef*> m;
        m.reserve(int(std::size(kReactions)));
        for (const auto& r : kReactions) m.insert(r.rType, &r);
        return m;
    }();
    return map;
}

inline QString reactionIcon(int rType) {
    const auto* r = reactionsByType().value(rType, nullptr);
    return r ? QString::fromLatin1(r->icon) : QString();
}

inline QString reactionEmoji(const QString& icon) {
    if (const auto* r = reactionsByIcon().value(icon, nullptr)) return QString::fromUtf8(r->emoji);
    for (const QChar ch : icon) {
        if (ch.unicode() > 127) return icon;
    }
    return QStringLiteral("•");
}

inline QString reactionSummary(const QMap<QString, int>& counts, QStringList order) {
    std::stable_sort(order.begin(), order.end(), [&counts](const QString& a, const QString& b) {
        return counts.value(a) > counts.value(b);
    });

    int total = 0;
    for (int n : counts) total += n;
    return order.mid(0, 3).join(QString()) + (total > 1 ? QLatin1Char(' ') + QString::number(total) : QString());
}

inline QString parseReactionSnapshot(const QJsonObject& msg) {
    QJsonValue reactsVal = msg.value(QLatin1String("reacts"));
    if (reactsVal.isUndefined() || reactsVal.isNull()) {
        reactsVal = msg.value(QLatin1String("reactions"));
    }
    if (reactsVal.isUndefined() || reactsVal.isNull()) return {};

    QJsonObject rootObj;
    if (reactsVal.isObject()) {
        rootObj = reactsVal.toObject();
        if (rootObj.contains(QLatin1String("reactions"))) {
            reactsVal = rootObj.value(QLatin1String("reactions"));
        }
    }

    QMap<QString, int> counts;
    QStringList order;

    if (reactsVal.isObject()) {
        const QJsonObject users = reactsVal.toObject();
        for (auto it = users.constBegin(); it != users.constEnd(); ++it) {
            if (!it.value().isObject()) continue;
            const QJsonObject types = it.value().toObject();
            for (auto tit = types.constBegin(); tit != types.constEnd(); ++tit) {
                bool ok = false;
                const int rType = tit.key().toInt(&ok);
                if (!ok || rType < 0) continue;
                const int n = tit.value().toVariant().toInt();
                if (n <= 0) continue;
                const QString emoji = reactionEmoji(reactionIcon(rType));
                if (!counts.contains(emoji)) order.append(emoji);
                counts[emoji] += n;
            }
        }
    } else if (reactsVal.isArray()) {
        const QJsonArray arr = reactsVal.toArray();
        for (const QJsonValue& item : arr) {
            if (item.isString()) {
                const QString emoji = reactionEmoji(item.toString());
                if (!counts.contains(emoji)) order.append(emoji);
                counts[emoji] += 1;
            } else if (item.isObject()) {
                const QJsonObject o = item.toObject();
                const QString icon = o.value(QLatin1String("rIcon")).toString();
                const int n = o.value(QLatin1String("count")).toInt(1);
                if (!icon.isEmpty() && n > 0) {
                    const QString emoji = reactionEmoji(icon);
                    if (!counts.contains(emoji)) order.append(emoji);
                    counts[emoji] += n;
                }
            }
        }
    }

    if (counts.isEmpty()) return {};

    return reactionSummary(counts, std::move(order));
}

}
