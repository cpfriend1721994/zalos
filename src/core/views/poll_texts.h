#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include "models/poll_view.h"

namespace Zalos::Core::Views {

class PollTexts : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(PollTexts)
    Q_PROPERTY(Zalos::Core::Models::PollView* poll READ poll WRITE setPoll NOTIFY changed FINAL)
    Q_PROPERTY(QString cardSettings READ cardSettings NOTIFY changed FINAL)
    Q_PROPERTY(QString fullSettings READ fullSettings NOTIFY changed FINAL)
    Q_PROPERTY(QString voters READ voters NOTIFY changed FINAL)
    Q_PROPERTY(QString badge READ badge NOTIFY changed FINAL)
    Q_PROPERTY(QString lockText READ lockText NOTIFY changed FINAL)
    Q_PROPERTY(QString reason READ reason NOTIFY changed FINAL)
    Q_PROPERTY(QString actionText READ actionText NOTIFY changed FINAL)

public:
    explicit PollTexts(QObject* parent = nullptr);

    Models::PollView* poll() const { return m_poll.data(); }
    void setPoll(Models::PollView* poll);
    QString cardSettings() const;
    QString fullSettings() const;
    QString voters() const;
    QString badge() const;
    QString lockText() const;
    QString reason() const;
    QString actionText() const;

signals:
    void changed();

private:
    bool locked(const char* reason) const;

    QPointer<Models::PollView> m_poll;
};

}
