#pragma once

#include <QList>
#include <QObject>
#include <QQmlListProperty>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Call {

class CallMemberView : public QObject {
    Q_OBJECT
    Q_PROPERTY(int src READ src NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(QString state READ state NOTIFY changed FINAL)
    Q_PROPERTY(bool camOff READ camOff NOTIFY changed FINAL)
    Q_PROPERTY(bool muted READ muted NOTIFY changed FINAL)
    Q_PROPERTY(QString lastWord READ lastWord NOTIFY changed FINAL)

public:
    explicit CallMemberView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    int src() const { return m_src; }
    QString name() const { return m_name; }
    QString avatar() const { return m_avatar; }
    QString state() const { return m_state; }
    bool camOff() const { return m_camOff; }
    bool muted() const { return m_muted; }
    QString lastWord() const { return m_lastWord; }

signals:
    void changed();

private:
    int m_src{0};
    QString m_name;
    QString m_avatar;
    QString m_state;
    bool m_camOff{false};
    bool m_muted{false};
    QString m_lastWord;
};

class CallVideoSourceView : public QObject {
    Q_OBJECT
    Q_PROPERTY(int src READ src NOTIFY changed FINAL)

public:
    explicit CallVideoSourceView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    int src() const { return m_src; }

signals:
    void changed();

private:
    int m_src{0};
};

class CallScreenSourceView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString sourceId READ sourceId NOTIFY changed FINAL)
    Q_PROPERTY(int index READ index NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(int width READ width NOTIFY changed FINAL)
    Q_PROPERTY(int height READ height NOTIFY changed FINAL)
    Q_PROPERTY(bool isPrimary READ isPrimary NOTIFY changed FINAL)
    Q_PROPERTY(bool isAll READ isAll NOTIFY changed FINAL)
    Q_PROPERTY(int screenCount READ screenCount NOTIFY changed FINAL)
    Q_PROPERTY(QString preview READ preview NOTIFY changed FINAL)

public:
    explicit CallScreenSourceView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString sourceId() const { return m_sourceId; }
    int index() const { return m_index; }
    QString name() const { return m_name; }
    int width() const { return m_width; }
    int height() const { return m_height; }
    bool isPrimary() const { return m_isPrimary; }
    bool isAll() const { return m_isAll; }
    int screenCount() const { return m_screenCount; }
    QString preview() const { return m_preview; }

signals:
    void changed();

private:
    QString m_sourceId;
    int m_index{0};
    QString m_name;
    int m_width{0};
    int m_height{0};
    bool m_isPrimary{false};
    bool m_isAll{false};
    int m_screenCount{0};
    QString m_preview;
};

class CallDeviceView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString deviceId READ deviceId NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)

public:
    explicit CallDeviceView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString deviceId() const { return m_deviceId; }
    QString name() const { return m_name; }

signals:
    void changed();

private:
    QString m_deviceId;
    QString m_name;
};

template <typename T>
void syncViews(QList<T*>& items, QObject* owner, const QVariantList& rows) {
    while (items.size() > rows.size()) items.takeLast()->deleteLater();
    while (items.size() < rows.size()) items.append(new T(owner));
    for (qsizetype i = 0; i < rows.size(); ++i) items[i]->apply(rows.at(i).toMap());
}

template <typename T>
qsizetype viewCount(QQmlListProperty<T>* property) {
    return static_cast<QList<T*>*>(property->data)->size();
}

template <typename T>
T* viewAt(QQmlListProperty<T>* property, qsizetype index) {
    return static_cast<QList<T*>*>(property->data)->at(index);
}

template <typename T>
QQmlListProperty<T> viewList(QObject* owner, QList<T*>* items) {
    return QQmlListProperty<T>(owner, items, &viewCount<T>, &viewAt<T>);
}

}
