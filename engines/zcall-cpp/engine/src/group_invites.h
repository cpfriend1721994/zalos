// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "engine_core.h"

#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

namespace zcall {

QVector<double> uidsOf(const QJsonValue& raw);
QHash<double, QString> inviteIdsByUid(const QJsonValue& toIdRaw, const QJsonValue& noiseRaw, const QStringList& invited);
std::optional<Member> takePlaceholder(Call& c, double uid);
const Call::InvitePartner* invitePartnerFor(const Call& c, double uid);
bool applyRinging(Call& c, const QVector<double>& uids);

bool memberActive(const Member& m);
bool memberWaiting(const Member& m);
QString memberStateCode(const QJsonValue& callState);
int activeMembers(const Call& c);
double inviteUid(const Call& c, const QString& id);
QStringList busyInviteIds(const Call& c);
void addInvitee(Call& c, const Call::InvitePartner& person);
QHash<double, QString> addedInvites(const QJsonValue& toIdRaw, const QJsonValue& noiseRaw, const QStringList& asked);
QHash<double, QString> announcedInvites(const QJsonObject& notice);
QStringList failedInvites(const QJsonObject& body, const QStringList& asked);
void bindInvitees(Call& c, const QHash<double, QString>& ids);

}
