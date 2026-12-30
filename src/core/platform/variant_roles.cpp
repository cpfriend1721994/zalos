#include "variant_roles.h"

#include <QAbstractItemModel>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Platform {

VariantRoles::VariantRoles(QObject* parent) : QObject(parent) {
    s_instance = this;
}

VariantRoles::~VariantRoles() {
    if (s_instance == this) s_instance = nullptr;
}

QString VariantRoles::roleText(const QVariant& item, const QString& role) const {
    if (role.isEmpty() || item.typeId() != QMetaType::QVariantMap) return {};
    return item.toMap().value(role).toString();
}

QString VariantRoles::indexedRoleText(const QVariant& list, int index, const QString& role) const {
    if (role.isEmpty() || index < 0) return {};
    if (const auto* model = qobject_cast<const QAbstractItemModel*>(list.value<QObject*>())) {
        const int roleId = model->roleNames().key(role.toUtf8(), -1);
        if (roleId < 0 || index >= model->rowCount()) return {};
        return model->data(model->index(index, 0), roleId).toString();
    }
    if (list.typeId() != QMetaType::QVariantList) return {};
    const QVariantList items = list.toList();
    if (index < 0 || index >= items.size()) return {};
    return roleText(items.at(index), role);
}

bool VariantRoles::roleBool(const QVariant& item, const QString& role) const {
    if (role.isEmpty() || item.typeId() != QMetaType::QVariantMap) return false;
    return item.toMap().value(role).toBool();
}

QObject* VariantRoles::asItemModel(const QVariant& model) const {
    return qobject_cast<QAbstractItemModel*>(model.value<QObject*>());
}

int VariantRoles::modelCount(const QVariant& model) const {
    if (const auto* aim = qobject_cast<const QAbstractItemModel*>(model.value<QObject*>())) {
        return aim->rowCount();
    }
    if (model.canConvert<QVariantList>()) {
        return static_cast<int>(model.toList().size());
    }
    return 0;
}

QString VariantRoles::modelTextAt(const QVariant& model, int index, const QString& role) const {
    if (index < 0) return {};
    if (!role.isEmpty()) return indexedRoleText(model, index, role);
    if (const auto* aim = qobject_cast<const QAbstractItemModel*>(model.value<QObject*>())) {
        if (index >= aim->rowCount()) return {};
        return aim->data(aim->index(index, 0), Qt::DisplayRole).toString();
    }
    if (model.canConvert<QVariantList>()) {
        const QVariantList items = model.toList();
        if (index >= items.size()) return {};
        return items.at(index).toString();
    }
    return {};
}

QString VariantRoles::familyAt(const QVariant& model, int index, const QString& role, bool active, const QString& fallback) const {
    if (!active || role.isEmpty()) return fallback;
    const QString family = indexedRoleText(model, index, role);
    return family.isEmpty() ? fallback : family;
}

}
