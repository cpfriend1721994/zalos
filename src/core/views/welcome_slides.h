#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Views {

class WelcomeSlides : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(WelcomeSlides)
    Q_PROPERTY(int index READ index WRITE setIndex NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count CONSTANT FINAL)
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(QString label READ label NOTIFY changed FINAL)
    Q_PROPERTY(QString actionLabel READ actionLabel NOTIFY changed FINAL)
    Q_PROPERTY(QStringList keys READ keys NOTIFY changed FINAL)
    Q_PROPERTY(QStringList moreKeys READ moreKeys NOTIFY changed FINAL)

public:
    explicit WelcomeSlides(QObject* parent = nullptr);

    int index() const { return m_index; }
    void setIndex(int index);
    int count() const;
    QString title() const;
    QString text() const;
    QString label() const;
    QString actionLabel() const;
    QStringList keys() const;
    QStringList moreKeys() const;

    Q_INVOKABLE int stepFrom(int index, int step) const;

signals:
    void changed();

private:
    int m_index{0};
};

}
