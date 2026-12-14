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

    Q_INVOKABLE QString labelText(const QVariant& item, const QString& role) const;
    Q_INVOKABLE QString roleText(const QVariant& item, const QString& role) const;
    Q_INVOKABLE QString indexedRoleText(const QVariant& list, int index, const QString& role) const;
    Q_INVOKABLE QString familyFor(const QVariant& item, const QString& role, bool active, const QString& fallback) const;
    Q_INVOKABLE bool roleBool(const QVariant& item, const QString& role) const;
    Q_INVOKABLE double roleNumber(const QVariant& item, const QString& role) const;
    Q_INVOKABLE QVariant roleValue(const QVariant& item, const QString& role) const;
};

}
