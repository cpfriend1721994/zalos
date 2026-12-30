#pragma once

#include <QObject>
#include <QString>
#include <QVariant>

namespace Zalos::Core::Platform {

class VariantRoles : public QObject {
    Q_OBJECT

public:
    explicit VariantRoles(QObject* parent = nullptr);
    ~VariantRoles() override;
    static inline VariantRoles* s_instance = nullptr;

    QString roleText(const QVariant& item, const QString& role) const;
    Q_INVOKABLE QString indexedRoleText(const QVariant& list, int index, const QString& role) const;
    Q_INVOKABLE QObject* asItemModel(const QVariant& model) const;
    Q_INVOKABLE int modelCount(const QVariant& model) const;
    Q_INVOKABLE QString modelTextAt(const QVariant& model, int index, const QString& role) const;
    Q_INVOKABLE QString familyAt(const QVariant& model, int index, const QString& role, bool active, const QString& fallback) const;
    Q_INVOKABLE bool roleBool(const QVariant& item, const QString& role) const;
};

}
