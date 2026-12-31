#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Paint {

class MessageRowScope : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool group MEMBER group NOTIFY contextChanged FINAL)
    Q_PROPERTY(bool loggedIn MEMBER loggedIn NOTIFY contextChanged FINAL)
    Q_PROPERTY(bool ownRight MEMBER ownRight NOTIFY contextChanged FINAL)
    Q_PROPERTY(bool antiPeeking MEMBER antiPeeking NOTIFY contextChanged FINAL)
    Q_PROPERTY(bool windowActive MEMBER windowActive NOTIFY contextChanged FINAL)
    Q_PROPERTY(bool selectionMode MEMBER selectionMode NOTIFY contextChanged FINAL)
    Q_PROPERTY(int unreadReactions MEMBER unreadReactions NOTIFY contextChanged FINAL)
    Q_PROPERTY(QString peerName MEMBER peerName NOTIFY contextChanged FINAL)
    Q_PROPERTY(QString peerAvatar MEMBER peerAvatar NOTIFY contextChanged FINAL)
    Q_PROPERTY(QString ownName MEMBER ownName NOTIFY contextChanged FINAL)
    Q_PROPERTY(QString ownAvatar MEMBER ownAvatar NOTIFY contextChanged FINAL)
    Q_PROPERTY(QString searchFocusId MEMBER searchFocusId NOTIFY contextChanged FINAL)
    Q_PROPERTY(QString flashMsgId MEMBER flashMsgId NOTIFY contextChanged FINAL)
    Q_PROPERTY(qreal viewportY MEMBER viewportY NOTIFY viewportChanged FINAL)
    Q_PROPERTY(qreal viewportHeight MEMBER viewportHeight NOTIFY viewportChanged FINAL)
    Q_PROPERTY(bool scrolling MEMBER scrolling NOTIFY activityChanged FINAL)
    Q_PROPERTY(QString touchActionMsgId MEMBER touchActionMsgId NOTIFY activityChanged FINAL)

public:
    using QObject::QObject;

    bool group{false};
    bool loggedIn{false};
    bool ownRight{true};
    bool antiPeeking{false};
    bool windowActive{false};
    bool selectionMode{false};
    int unreadReactions{0};
    QString peerName;
    QString peerAvatar;
    QString ownName;
    QString ownAvatar;
    QString searchFocusId;
    QString flashMsgId;
    qreal viewportY{0.0};
    qreal viewportHeight{0.0};
    bool scrolling{false};
    QString touchActionMsgId;

signals:
    void contextChanged();
    void viewportChanged();
    void activityChanged();
};

}
