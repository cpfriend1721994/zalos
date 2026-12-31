#pragma once

#include <QList>
#include <QPointer>
#include <QString>

#include "models/row_list_model.h"

namespace Zalos::Core::Network {

class ZaloClient;
struct SettingSpec;

class SettingEntry : public Models::RowListModel {
    Q_OBJECT
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY changed FINAL)
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY changed FINAL)
    Q_PROPERTY(bool shown READ shown NOTIFY changed FINAL)
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed FINAL)
    Q_PROPERTY(QString value READ value WRITE setValue NOTIFY changed FINAL)
    Q_PROPERTY(QString optionsName READ optionsName NOTIFY changed FINAL)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY changed FINAL)
    Q_PROPERTY(int optionWidth READ optionWidth NOTIFY changed FINAL)

public:
    explicit SettingEntry(QObject* parent = nullptr);

    static QStringList names();

    QString name() const { return m_name; }
    void setName(const QString& name);
    QString title() const { return m_title; }
    QString subtitle() const { return m_subtitle; }
    bool shown() const { return m_shown; }
    bool on() const { return m_value == QLatin1String("true"); }
    void setOn(bool on);
    QString value() const { return m_value; }
    void setValue(const QString& value);
    QString optionsName() const;
    int optionWidth() const;
    int currentIndex() const;
    Q_INVOKABLE void choose(int row);

public slots:
    void refresh();

signals:
    void changed();

private:
    struct Row {
        QString id;
        QString value;
        QString label;
        QString icon;
        QString tip;
        bool available{true};
    };

    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const Models::RowColumn> columns() const override;
    QObject* source() const;
    bool available() const;
    QString subtitleNow(bool english) const;
    QString blockedReason(const QString& value, bool english) const;
    void follow(QObject* object, const char* property);

    QPointer<ZaloClient> m_client;
    const SettingSpec* m_spec{nullptr};
    QList<Row> m_rows;
    QString m_name;
    QString m_title;
    QString m_subtitle;
    QString m_value;
    bool m_shown{true};
};

}
