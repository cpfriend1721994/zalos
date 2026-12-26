#pragma once

#include <QList>
#include <QObject>
#include <QQmlListProperty>

namespace Zalos::Core::Views {

template <typename T>
struct PooledList {
    QList<T*> active;
    QList<T*> pool;

    qsizetype size() const { return active.size(); }
    bool isEmpty() const { return active.isEmpty(); }
    T* at(qsizetype index) const { return active.at(index); }
    T* value(qsizetype index) const { return active.value(index); }
    T* operator[](qsizetype index) const { return active[index]; }

    void resize(QObject* parent, qsizetype count) {
        while (active.size() > count) pool.append(active.takeLast());
        while (active.size() < count) {
            active.append(pool.isEmpty() ? new T(parent) : pool.takeLast());
        }
    }

    T* acquire(QObject* parent) {
        return pool.isEmpty() ? new T(parent) : pool.takeLast();
    }

    void append(T* item) { active.append(item); }

    void popLast() {
        if (!active.isEmpty()) pool.append(active.takeLast());
    }

    void clear() {
        while (!active.isEmpty()) pool.append(active.takeLast());
    }

    void shrink(qsizetype keep = 0) {
        while (pool.size() > keep) delete pool.takeLast();
    }

    QQmlListProperty<T> qmlProperty(QObject* owner) {
        return QQmlListProperty<T>(owner, &active, &listCount, &listAt);
    }

private:
    static qsizetype listCount(QQmlListProperty<T>* property) {
        return static_cast<QList<T*>*>(property->data)->size();
    }
    static T* listAt(QQmlListProperty<T>* property, qsizetype index) {
        return static_cast<QList<T*>*>(property->data)->at(index);
    }
};

}
