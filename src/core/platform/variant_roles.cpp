#include "variant_roles.h"

#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Platform {

VariantRoles::VariantRoles(QObject* parent) : QObject(parent) {
    s_instance = this;
}

VariantRoles::~VariantRoles() {
    if (s_instance == this) s_instance = nullptr;
}

QString VariantRoles::labelText(const QVariant& item, const QString& role) const {
    if (role.isEmpty()) return item.toString();
    if (item.typeId() == QMetaType::QVariantMap) return item.toMap().value(role).toString();
    return item.toString();
}

QString VariantRoles::roleText(const QVariant& item, const QString& role) const {
    if (role.isEmpty() || item.typeId() != QMetaType::QVariantMap) return {};
    return item.toMap().value(role).toString();
}

QString VariantRoles::indexedRoleText(const QVariant& list, int index, const QString& role) const {
    if (list.typeId() != QMetaType::QVariantList) return {};
    const QVariantList items = list.toList();
    if (index < 0 || index >= items.size()) return {};
    return roleText(items.at(index), role);
}

bool VariantRoles::roleBool(const QVariant& item, const QString& role) const {
    if (role.isEmpty() || item.typeId() != QMetaType::QVariantMap) return false;
    return item.toMap().value(role).toBool();
}

double VariantRoles::roleNumber(const QVariant& item, const QString& role) const {
    if (role.isEmpty() || item.typeId() != QMetaType::QVariantMap) return 0.0;
    return item.toMap().value(role).toDouble();
}

QVariant VariantRoles::roleValue(const QVariant& item, const QString& role) const {
    if (role.isEmpty() || item.typeId() != QMetaType::QVariantMap) return {};
    return item.toMap().value(role);
}

QString VariantRoles::familyFor(const QVariant& item, const QString& role, bool active, const QString& fallback) const {
    if (!active || role.isEmpty()) return fallback;
    const QString family = roleText(item, role);
    return family.isEmpty() ? fallback : family;
}

}
