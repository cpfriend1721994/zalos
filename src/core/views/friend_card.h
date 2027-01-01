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
    Q_PROPERTY(QString chattedSince READ chattedSince NOTIFY changed FINAL)
    Q_PROPERTY(bool person READ person NOTIFY changed FINAL)
    Q_PROPERTY(bool canAddFriend READ canAddFriend NOTIFY changed FINAL)
    Q_PROPERTY(bool canCall READ canCall NOTIFY changed FINAL)
    Q_PROPERTY(bool canReport READ canReport NOTIFY changed FINAL)
    Q_PROPERTY(bool requestPending READ requestPending NOTIFY changed FINAL)
    Q_PROPERTY(QString requestText READ requestText NOTIFY changed FINAL)
    Q_PROPERTY(QString relation READ relation NOTIFY changed FINAL)

public:
    explicit FriendCard(QObject* parent = nullptr);

    QString uid() const { return m_uid; }
    void setUid(const QString& uid);
    QString chattedSince() const;
    bool person() const;
    bool canAddFriend() const;
    bool canCall() const;
    bool canReport() const;
    bool requestPending() const { return m_requestPending; }
    QString requestText() const;
    QString relation() const;
    static QString greeting();

    Q_INVOKABLE void request();
    Q_INVOKABLE void call(bool video) const;
    Q_INVOKABLE void shareContact() const;

signals:
    void changed();

private:
    QPointer<Network::ZaloClient> m_client;
    QPointer<Network::FriendBook> m_book;
    QString m_uid;
    bool m_requestPending{false};
};

}
