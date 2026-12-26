#pragma once

#include "base/dense_hash.h"

#include <QObject>
#include <QString>
#include <QStringList>

namespace Zalos::Core::Models {

class SelectionSet : public QObject {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(int maxCount READ maxCount WRITE setMaxCount NOTIFY maxCountChanged FINAL)

public:
    explicit SelectionSet(QObject* parent = nullptr);

    int count() const { return static_cast<int>(m_ids.size()); }
    int maxCount() const { return m_maxCount; }
    void setMaxCount(int maxCount);

    Q_INVOKABLE bool contains(const QString& id) const;
    Q_INVOKABLE bool toggle(const QString& id);
    Q_INVOKABLE bool add(const QString& id);
    Q_INVOKABLE bool addAll(const QStringList& ids);
    Q_INVOKABLE bool remove(const QString& id);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void replace(const QStringList& ids);
    Q_INVOKABLE QStringList ids() const;

signals:
    void changed();
    void maxCountChanged();

private:
    StringSet m_ids;
    int m_maxCount{0};
};

}
