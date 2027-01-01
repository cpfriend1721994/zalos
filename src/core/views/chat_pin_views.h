#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace Zalos::Core::Views {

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
    Q_PROPERTY(bool hasImages READ hasImages NOTIFY changed FINAL)
    Q_PROPERTY(QString image READ image NOTIFY changed FINAL)
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString glyph READ glyph NOTIFY changed FINAL)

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
    bool hasImages() const { return !m_images.isEmpty(); }
    QString image() const;
    QString title() const;
    QString glyph() const;

    Q_INVOKABLE void retryImages() const;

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
    QStringList m_images;
};

class ReminderDetailView : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY changed FINAL)
    Q_PROPERTY(QString reminderId READ reminderId NOTIFY changed FINAL)
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString emoji READ emoji NOTIFY changed FINAL)
    Q_PROPERTY(double startTime READ startTime NOTIFY changed FINAL)
    Q_PROPERTY(int repeat READ repeat NOTIFY changed FINAL)
    Q_PROPERTY(QStringList repeatNames READ repeatNames NOTIFY repeatTextsChanged FINAL)
    Q_PROPERTY(QString repeatText READ repeatText NOTIFY repeatTextsChanged FINAL)
    Q_PROPERTY(bool isGroup READ isGroup NOTIFY changed FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    Q_PROPERTY(int acceptCount READ acceptCount NOTIFY changed FINAL)
    Q_PROPERTY(int rejectCount READ rejectCount NOTIFY changed FINAL)
    Q_PROPERTY(int myResponse READ myResponse NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList accepted READ accepted NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList rejected READ rejected NOTIFY changed FINAL)

public:
    explicit ReminderDetailView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    bool active() const { return !m_reminderId.isEmpty(); }
    QString reminderId() const { return m_reminderId; }
    QString title() const { return m_title; }
    QString emoji() const { return m_emoji; }
    double startTime() const { return m_startTime; }
    int repeat() const { return m_repeat; }
    QString repeatText() const;
    QStringList repeatNames() const;
    bool isGroup() const { return m_isGroup; }
    bool loading() const { return m_loading; }
    int acceptCount() const { return m_acceptCount; }
    int rejectCount() const { return m_rejectCount; }
    int myResponse() const { return m_myResponse; }
    QVariantList accepted() const { return m_accepted; }
    QVariantList rejected() const { return m_rejected; }

signals:
    void changed();
    void repeatTextsChanged();

private:
    QString m_reminderId;
    QString m_title;
    QString m_emoji;
    double m_startTime{0};
    int m_repeat{0};
    bool m_isGroup{false};
    bool m_loading{false};
    int m_acceptCount{0};
    int m_rejectCount{0};
    int m_myResponse{0};
    QVariantList m_accepted;
    QVariantList m_rejected;
};

}
