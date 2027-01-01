#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Network { class UpdateController; class ZaloClient; }

namespace Zalos::Core::Views {

class UpdateNotice : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(UpdateNotice)
    Q_PROPERTY(bool shown READ shown NOTIFY changed FINAL)
    Q_PROPERTY(bool whatsNew READ whatsNew NOTIFY changed FINAL)
    Q_PROPERTY(bool failed READ failed NOTIFY changed FINAL)
    Q_PROPERTY(bool hasDetails READ hasDetails NOTIFY changed FINAL)
    Q_PROPERTY(QString glyph READ glyph NOTIFY changed FINAL)
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY changed FINAL)
    Q_PROPERTY(QString primaryText READ primaryText NOTIFY changed FINAL)
    Q_PROPERTY(QString updateText READ updateText NOTIFY changed FINAL)
    Q_PROPERTY(QString installText READ installText NOTIFY changed FINAL)

public:
    explicit UpdateNotice(QObject* parent = nullptr);

    bool shown() const { return m_due || m_whatsNew; }
    bool whatsNew() const { return m_whatsNew; }
    bool failed() const;
    bool hasDetails() const;
    QString glyph() const;
    QString title() const;
    QString subtitle() const;
    QString primaryText() const;
    QString updateText() const;
    QString installText() const;

    Q_INVOKABLE void runPrimary() const;
    Q_INVOKABLE void dismiss() const;

signals:
    void changed();

private:
    void refresh();

    QPointer<Network::ZaloClient> m_client;
    QPointer<Network::UpdateController> m_updates;
    bool m_due{false};
    bool m_whatsNew{false};
};

}
