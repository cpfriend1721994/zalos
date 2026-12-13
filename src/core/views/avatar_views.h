#pragma once

#include "views/view_list_pool.h"

#include <QObject>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Views {

class AvatarMemberView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(bool unnamed READ unnamed NOTIFY changed FINAL)
    Q_PROPERTY(bool hasAvatar READ hasAvatar NOTIFY changed FINAL)

public:
    explicit AvatarMemberView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString name() const { return m_name; }
    QString avatar() const { return m_avatar; }
    bool unnamed() const { return m_name.isEmpty(); }
    bool hasAvatar() const { return !m_avatar.isEmpty(); }

signals:
    void changed();

private:
    QString m_name;
    QString m_avatar;
};

class AvatarCompositeView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList cells READ cells NOTIFY changed FINAL)
    Q_PROPERTY(int total READ total NOTIFY changed FINAL)
    Q_PROPERTY(int shownCount READ shownCount NOTIFY changed FINAL)

public:
    explicit AvatarCompositeView(QObject* parent = nullptr);
    QVariantList cells() const;
    int total() const { return m_total; }
    int shownCount() const { return m_shownCount; }
    Q_INVOKABLE void assign(const QVariantList& members, int memberCount);

signals:
    void changed();

private:
    PooledList<AvatarMemberView> m_cells;
    int m_total{0};
    int m_shownCount{0};
};

}
