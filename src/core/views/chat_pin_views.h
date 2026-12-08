#pragma once

#include "views/view_list_pool.h"

#include <QList>
#include <QObject>
#include <QQmlListProperty>
#include <QString>
#include <QVariantMap>

namespace Zalos::Core::Views {

class PinImageView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString url READ url NOTIFY changed FINAL)

public:
    explicit PinImageView(QObject* parent = nullptr);
    void apply(const QString& value);
    QString url() const { return m_url; }

signals:
    void changed();

private:
    QString m_url;
};

class PinDetailView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString topicId READ topicId NOTIFY changed FINAL)
    Q_PROPERTY(qint64 pollId READ pollId NOTIFY changed FINAL)
    Q_PROPERTY(int detailType READ detailType NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(QString senderName READ senderName NOTIFY changed FINAL)
    Q_PROPERTY(QString msgId READ msgId NOTIFY changed FINAL)
    Q_PROPERTY(QString cliMsgId READ cliMsgId NOTIFY changed FINAL)
    Q_PROPERTY(QString href READ href NOTIFY changed FINAL)
    Q_PROPERTY(bool isLocal READ isLocal NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::PinImageView> images READ images NOTIFY changed FINAL)

public:
    explicit PinDetailView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString topicId() const { return m_topicId; }
    qint64 pollId() const { return m_pollId; }
    int detailType() const { return m_detailType; }
    QString text() const { return m_text; }
    QString senderName() const { return m_senderName; }
    QString msgId() const { return m_msgId; }
    QString cliMsgId() const { return m_cliMsgId; }
    QString href() const { return m_href; }
    bool isLocal() const { return m_isLocal; }
    QQmlListProperty<PinImageView> images();

signals:
    void changed();

private:
    QString m_topicId;
    qint64 m_pollId{0};
    int m_detailType{0};
    QString m_text;
    QString m_senderName;
    QString m_msgId;
    QString m_cliMsgId;
    QString m_href;
    bool m_isLocal{false};
    PooledList<PinImageView> m_images;
};

}
