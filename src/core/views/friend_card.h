#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Network { class FriendBook; class ZaloClient; }

namespace Zalos::Core::Views {

class FriendCard : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(FriendCard)
    Q_PROPERTY(QString uid READ uid WRITE setUid NOTIFY changed FINAL)
    Q_PROPERTY(bool known READ known NOTIFY changed FINAL)
    Q_PROPERTY(bool close READ close NOTIFY changed FINAL)
    Q_PROPERTY(QString closeTip READ closeTip NOTIFY changed FINAL)

public:
    explicit FriendCard(QObject* parent = nullptr);

    QString uid() const { return m_uid; }
    void setUid(const QString& uid);
    bool known() const;
    bool close() const;
    QString closeTip() const;

    Q_INVOKABLE void toggleClose();

signals:
    void changed();

private:
    QPointer<Network::ZaloClient> m_client;
    QPointer<Network::FriendBook> m_book;
    QString m_uid;
};

}
