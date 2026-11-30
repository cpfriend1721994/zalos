// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "engine_core.h"

#include <QHash>
#include <QJsonValue>
#include <QStringList>
#include <QVector>

#include <optional>

namespace zcall {

QVector<double> uidsOf(const QJsonValue& raw);
QHash<double, QString> inviteIdsByUid(const QJsonValue& toIdRaw, const QJsonValue& noiseRaw, const QStringList& invited);
std::optional<Member> takePlaceholder(Call& c, double uid);
const Call::InvitePartner* invitePartnerFor(const Call& c, double uid);
bool applyRinging(Call& c, const QVector<double>& uids);

}
