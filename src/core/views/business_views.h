#pragma once

#include "views/view_list_pool.h"

#include <QObject>
#include <QQmlListProperty>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace Zalos::Core::Views {

QString businessCategoryText(int code, bool english);
QString businessAutoReplyScopeText(int scope, bool english);
int businessMinuteOfDay(qint64 epochMs);
QString businessMinuteLabel(int minuteOfDay);

class BusinessProfileView : public QObject {
    Q_OBJECT
    Q_PROPERTY(int pkgId READ pkgId NOTIFY changed FINAL)
    Q_PROPERTY(QString categoryLabel READ categoryLabel NOTIFY changed FINAL)
    Q_PROPERTY(QString addr READ addr NOTIFY changed FINAL)
    Q_PROPERTY(QString email READ email NOTIFY changed FINAL)
    Q_PROPERTY(QString website READ website NOTIFY changed FINAL)
    Q_PROPERTY(QString desc READ desc NOTIFY changed FINAL)
    Q_PROPERTY(QString publicCatalogUrl READ publicCatalogUrl NOTIFY changed FINAL)

public:
    explicit BusinessProfileView(QObject* parent = nullptr);
    void apply(const QVariantMap& map, bool english);
    int pkgId() const { return m_pkgId; }
    QString categoryLabel() const { return m_categoryLabel; }
    QString addr() const { return m_addr; }
    QString email() const { return m_email; }
    QString website() const { return m_website; }
    QString desc() const { return m_desc; }
    QString publicCatalogUrl() const { return m_publicCatalogUrl; }

signals:
    void changed();

private:
    int m_pkgId{0};
    QString m_categoryLabel;
    QString m_addr;
    QString m_email;
    QString m_website;
    QString m_desc;
    QString m_publicCatalogUrl;
};

class BusinessCatalogView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString catalogId READ catalogId NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(bool isDefault READ isDefault NOTIFY changed FINAL)
    Q_PROPERTY(int totalProduct READ totalProduct NOTIFY changed FINAL)
    Q_PROPERTY(QString path READ path NOTIFY changed FINAL)

public:
    explicit BusinessCatalogView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString catalogId() const { return m_catalogId; }
    QString name() const { return m_name; }
    bool isDefault() const { return m_isDefault; }
    int totalProduct() const { return m_totalProduct; }
    QString path() const { return m_path; }

signals:
    void changed();

private:
    QString m_catalogId;
    QString m_name;
    bool m_isDefault{false};
    int m_totalProduct{0};
    QString m_path;
};

class BusinessProductView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString productId READ productId NOTIFY changed FINAL)
    Q_PROPERTY(QString catalogId READ catalogId NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString price READ price NOTIFY changed FINAL)
    Q_PROPERTY(QString currency READ currency NOTIFY changed FINAL)
    Q_PROPERTY(QString priceLabel READ priceLabel NOTIFY changed FINAL)
    Q_PROPERTY(QString description READ description NOTIFY changed FINAL)
    Q_PROPERTY(QString image READ image NOTIFY changed FINAL)
    Q_PROPERTY(qint64 createTime READ createTime NOTIFY changed FINAL)
    Q_PROPERTY(bool selected READ selected NOTIFY selectedChanged FINAL)

public:
    explicit BusinessProductView(QObject* parent = nullptr);
    void apply(const QVariantMap& map, const QString& fallbackCatalogId);
    QString productId() const { return m_productId; }
    QString catalogId() const { return m_catalogId; }
    QString name() const { return m_name; }
    QString price() const { return m_price; }
    QString currency() const { return m_currency; }
    QString priceLabel() const { return m_priceLabel; }
    QString description() const { return m_description; }
    QString image() const { return m_image; }
    qint64 createTime() const { return m_createTime; }
    QStringList photos() const { return m_photos; }
    bool selected() const { return m_selected; }
    void setSelected(bool selected);

signals:
    void changed();
    void selectedChanged();

private:
    QString m_productId;
    QString m_catalogId;
    QString m_name;
    QString m_price;
    QString m_currency;
    QString m_priceLabel;
    QString m_description;
    QString m_image;
    qint64 m_createTime{0};
    QStringList m_photos;
    bool m_selected{false};
};

class BusinessAutoReplyView : public QObject {
    Q_OBJECT
    Q_PROPERTY(qint64 ruleId READ ruleId NOTIFY changed FINAL)
    Q_PROPERTY(QString content READ content NOTIFY changed FINAL)
    Q_PROPERTY(bool enable READ enable NOTIFY changed FINAL)
    Q_PROPERTY(int scope READ scope NOTIFY changed FINAL)
    Q_PROPERTY(int scopeIndex READ scopeIndex NOTIFY changed FINAL)
    Q_PROPERTY(QString scopeLabel READ scopeLabel NOTIFY changed FINAL)
    Q_PROPERTY(qint64 startTime READ startTime NOTIFY changed FINAL)
    Q_PROPERTY(qint64 endTime READ endTime NOTIFY changed FINAL)
    Q_PROPERTY(bool scopeEditable READ scopeEditable NOTIFY changed FINAL)
    Q_PROPERTY(bool allDay READ allDay NOTIFY changed FINAL)
    Q_PROPERTY(int startMinute READ startMinute NOTIFY changed FINAL)
    Q_PROPERTY(int endMinute READ endMinute NOTIFY changed FINAL)
    Q_PROPERTY(QString timeRangeLabel READ timeRangeLabel NOTIFY changed FINAL)

public:
    explicit BusinessAutoReplyView(QObject* parent = nullptr);
    void apply(const QVariantMap& map, bool english);
    qint64 ruleId() const { return m_ruleId; }
    QString content() const { return m_content; }
    bool enable() const { return m_enable; }
    int scope() const { return m_scope; }
    int scopeIndex() const { return m_scopeIndex; }
    QString scopeLabel() const { return m_scopeLabel; }
    qint64 startTime() const { return m_startTime; }
    qint64 endTime() const { return m_endTime; }
    bool scopeEditable() const { return m_scope == 0 || m_scope == 1; }
    bool allDay() const { return m_startMinute == m_endMinute; }
    int startMinute() const { return m_startMinute; }
    int endMinute() const { return m_endMinute; }
    QString timeRangeLabel() const { return m_timeRangeLabel; }
    QStringList uids() const { return m_uids; }

signals:
    void changed();

private:
    qint64 m_ruleId{0};
    QString m_content;
    bool m_enable{false};
    int m_scope{0};
    int m_scopeIndex{0};
    QString m_scopeLabel;
    qint64 m_startTime{0};
    qint64 m_endTime{0};
    int m_startMinute{0};
    int m_endMinute{0};
    QString m_timeRangeLabel;
    QStringList m_uids;
};

}
