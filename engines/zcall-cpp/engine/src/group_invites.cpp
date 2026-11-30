// SPDX-License-Identifier: BSD-3-Clause
#include "group_invites.h"

#include "js.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <cmath>

namespace zcall {

namespace {

QString str(const QJsonValue& v) { return js::string(v); }
double num(const QJsonValue& v) { return js::number(v); }
double jsOr0(double d) { return (std::isnan(d) || d == 0) ? 0 : d; }
QString fmtNum(double d) { return js::numberString(d); }

QJsonValue jsonValueOf(const QJsonValue& v) {
    if (!v.isString()) return v;
    const QJsonDocument d = QJsonDocument::fromJson(v.toString().toUtf8());
    if (d.isArray()) return d.array();
    if (d.isObject()) return d.object();
    return v;
}

QVector<double> rawUidsOf(const QJsonValue& raw) {
    QVector<double> out;
    const QJsonValue v = jsonValueOf(raw);
    if (v.isArray()) {
        for (const QJsonValue& e : v.toArray()) out.push_back(jsOr0(num(e)));
    } else if (!v.isUndefined() && !v.isNull()) {
        out.push_back(jsOr0(num(v)));
    }
    return out;
}

bool isPlaceholder(const std::pair<MemberKey, Member>& e) {
    return !e.first.numeric && (e.second.state == QLatin1String("calling") || e.second.state == QLatin1String("ringing"));
}

}

QVector<double> uidsOf(const QJsonValue& raw) {
    QVector<double> out;
    for (double u : rawUidsOf(raw))
        if (u > 0 && !out.contains(u)) out.push_back(u);
    return out;
}

QHash<double, QString> inviteIdsByUid(const QJsonValue& toIdRaw, const QJsonValue& noiseRaw, const QStringList& invited) {
    QHash<double, QString> out;
    const QJsonValue noise = jsonValueOf(noiseRaw);
    if (noise.isArray()) {
        const QVector<double> uids = rawUidsOf(toIdRaw);
        const QJsonArray ids = noise.toArray();
        if (ids.size() != uids.size()) return {};
        for (int i = 0; i < ids.size(); ++i) {
            if (uids[i] <= 0) continue;
            out.insert(uids[i], str(ids[i]));
        }
    } else if (noise.isObject()) {
        const QJsonObject o = noise.toObject();
        for (auto it = o.begin(); it != o.end(); ++it) {
            const bool keyIsInvite = invited.contains(it.key());
            const double uid = jsOr0(num(keyIsInvite ? it.value() : QJsonValue(it.key())));
            const QString id = keyIsInvite ? it.key() : str(it.value());
            if (uid > 0) out.insert(uid, id);
        }
    }
    QSet<QString> seen;
    for (auto it = out.cbegin(); it != out.cend(); ++it) {
        if (!invited.contains(it.value()) || seen.contains(it.value())) return {};
        seen.insert(it.value());
    }
    return out;
}

std::optional<Member> takePlaceholder(Call& c, double uid) {
    const MemberKey byUid = MemberKey::ofStr(fmtNum(uid));
    if (Member* s = c.member(byUid)) {
        const Member m = *s;
        c.removeMember(byUid);
        return m;
    }
    if (!c.invitePartners) return std::nullopt;
    const auto mapped = c.inviteIdByUid.constFind(uid);
    if (mapped != c.inviteIdByUid.cend()) {
        const MemberKey key = MemberKey::ofStr(*mapped);
        if (Member* s = c.member(key)) {
            const Member m = *s;
            c.removeMember(key);
            return m;
        }
    }
    QSet<QString> reserved;
    for (auto it = c.inviteIdByUid.cbegin(); it != c.inviteIdByUid.cend(); ++it)
        if (it.key() != uid) reserved.insert(it.value());
    for (auto it = c.members.begin(); it != c.members.end(); ++it) {
        if (!isPlaceholder(*it) || reserved.contains(it->first.str)) continue;
        Member m = it->second;
        c.members.erase(it);
        if (c.invitePartners->size() != 1) {
            m.name.clear();
            m.avatar.clear();
        }
        return m;
    }
    return std::nullopt;
}

const Call::InvitePartner* invitePartnerFor(const Call& c, double uid) {
    if (!c.invitePartners) return nullptr;
    if (c.invitePartners->size() == 1) return &c.invitePartners->front();
    const auto mapped = c.inviteIdByUid.constFind(uid);
    if (mapped == c.inviteIdByUid.cend()) return nullptr;
    for (const auto& p : *c.invitePartners)
        if (p.id == *mapped) return &p;
    return nullptr;
}

bool applyRinging(Call& c, const QVector<double>& uids) {
    if (!c.invitePartners) return false;
    bool changed = false;
    for (double uid : uids) {
        if (uid == c.localUid || (c.shareScreenId != 0 && uid == c.shareScreenId)) continue;
        if (c.member(MemberKey::ofUid(uid))) continue;
        std::optional<Member> m = takePlaceholder(c, uid);
        if (!m) continue;
        if (m->name.isEmpty()) {
            if (const Call::InvitePartner* p = invitePartnerFor(c, uid)) {
                m->name = p->name;
                m->avatar = p->avatar;
            }
        }
        c.setMember(MemberKey::ofUid(uid), *m);
        changed = true;
    }
    return changed;
}

}
