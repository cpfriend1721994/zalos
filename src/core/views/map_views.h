#pragma once

#include <QObject>
#include <QString>
#include <QVariant>
#include <QVariantMap>

namespace Zalos::Core::Views {

class MapView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariant source READ source WRITE setSource NOTIFY sourceChanged FINAL)

public:
    explicit MapView(QObject* parent = nullptr) : QObject(parent) {}

    QVariant source() const { return m_source; }
    void setSource(const QVariant& value) {
        m_source = value;
        m_map = value.toMap();
        emit sourceChanged();
    }

signals:
    void sourceChanged();

protected:
    QString str(const char* key) const { return m_map.value(QLatin1String(key)).toString(); }
    bool flag(const char* key) const { return m_map.value(QLatin1String(key)).toBool(); }
    bool flag(const QString& key) const { return m_map.value(key).toBool(); }
    qreal num(const char* key) const { return m_map.value(QLatin1String(key)).toDouble(); }
    int integer(const char* key) const { return m_map.value(QLatin1String(key)).toInt(); }

private:
    QVariant m_source;
    QVariantMap m_map;
};

class PinTopicView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString topicId READ topicId NOTIFY changed FINAL)
    Q_PROPERTY(QString msgId READ msgId NOTIFY changed FINAL)
    Q_PROPERTY(QString cliMsgId READ cliMsgId NOTIFY changed FINAL)
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString senderName READ senderName NOTIFY changed FINAL)
    Q_PROPERTY(int topicType READ topicType NOTIFY changed FINAL)
    Q_PROPERTY(int msgType READ msgType NOTIFY changed FINAL)

public:
    explicit PinTopicView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &PinTopicView::changed);
    }
    QString topicId() const { return str("id"); }
    QString msgId() const { return str("msgId"); }
    QString cliMsgId() const { return str("cliMsgId"); }
    QString title() const { return str("title"); }
    QString senderName() const { return str("senderName"); }
    int topicType() const { return integer("type") > 0 ? integer("type") : 2; }
    int msgType() const { return integer("msgType"); }

signals:
    void changed();
};

class SearchHitView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString msgId READ msgId NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(QString senderName READ senderName NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(qreal ts READ ts NOTIFY changed FINAL)

public:
    explicit SearchHitView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &SearchHitView::changed);
    }
    QString msgId() const { return str("msgId"); }
    QString avatar() const { return str("avatar"); }
    QString senderName() const { return str("senderName"); }
    QString text() const { return str("text"); }
    qreal ts() const { return num("ts"); }

signals:
    void changed();
};

class ChatItemView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString uid READ uid NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(QString keyword READ keyword NOTIFY changed FINAL)
    Q_PROPERTY(QString hint READ hint NOTIFY changed FINAL)
    Q_PROPERTY(QString preview READ preview NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(QString url READ url NOTIFY changed FINAL)

public:
    explicit ChatItemView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &ChatItemView::changed);
    }
    QString uid() const { return str("uid"); }
    QString name() const { return str("name"); }
    QString avatar() const { return str("avatar"); }
    QString keyword() const { return str("keyword"); }
    QString hint() const { return str("hint"); }
    QString preview() const { return str("preview"); }
    QString text() const { return str("text"); }
    QString url() const { return str("url"); }

signals:
    void changed();
};

class MessageMenuInfoView : public MapView {
    Q_OBJECT
    Q_PROPERTY(bool hasMenu READ hasMenu NOTIFY changed FINAL)
    Q_PROPERTY(bool canReact READ canReact NOTIFY changed FINAL)
    Q_PROPERTY(bool canReply READ canReply NOTIFY changed FINAL)
    Q_PROPERTY(bool canForward READ canForward NOTIFY changed FINAL)
    Q_PROPERTY(bool canCopy READ canCopy NOTIFY changed FINAL)
    Q_PROPERTY(int albumCount READ albumCount NOTIFY changed FINAL)
    Q_PROPERTY(bool hasCoords READ hasCoords NOTIFY changed FINAL)
    Q_PROPERTY(qreal lat READ lat NOTIFY changed FINAL)
    Q_PROPERTY(qreal lng READ lng NOTIFY changed FINAL)
    Q_PROPERTY(qreal bankBin READ bankBin NOTIFY changed FINAL)
    Q_PROPERTY(QString bankName READ bankName NOTIFY changed FINAL)
    Q_PROPERTY(QString bankAccount READ bankAccount NOTIFY changed FINAL)
    Q_PROPERTY(QString bankHolder READ bankHolder NOTIFY changed FINAL)

public:
    explicit MessageMenuInfoView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &MessageMenuInfoView::changed);
    }
    bool hasMenu() const { return flag("hasMenu"); }
    bool canReact() const { return flag("canReact"); }
    bool canReply() const { return flag("canReply"); }
    bool canForward() const { return flag("canForward"); }
    bool canCopy() const { return flag("canCopy"); }
    int albumCount() const { return integer("albumCount"); }
    bool hasCoords() const { return flag("hasCoords"); }
    qreal lat() const { return num("lat"); }
    qreal lng() const { return num("lng"); }
    qreal bankBin() const { return num("bankBin"); }
    QString bankName() const { return str("bankName"); }
    QString bankAccount() const { return str("bankAccount"); }
    QString bankHolder() const { return str("bankHolder"); }

signals:
    void changed();
};

class ConversationSwitchView : public MapView {
    Q_OBJECT
    Q_PROPERTY(int scrollRow READ scrollRow NOTIFY changed FINAL)
    Q_PROPERTY(bool stickToBottom READ stickToBottom NOTIFY changed FINAL)

public:
    explicit ConversationSwitchView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &ConversationSwitchView::changed);
    }
    int scrollRow() const { return integer("scrollRow"); }
    bool stickToBottom() const { return flag("stickToBottom"); }

signals:
    void changed();
};

class MessageMenuMessageView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString messageId READ messageId NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(bool isMine READ isMine NOTIFY changed FINAL)
    Q_PROPERTY(QString messageType READ messageType NOTIFY changed FINAL)
    Q_PROPERTY(QString url READ url NOTIFY changed FINAL)

public:
    explicit MessageMenuMessageView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &MessageMenuMessageView::changed);
    }
    QString messageId() const { return str("id"); }
    QString text() const { return str("text"); }
    bool isMine() const { return flag("isMine"); }
    QString messageType() const { return str("messageType"); }
    QString url() const { return str("url"); }

signals:
    void changed();
};

class QuickMessageView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(QString keyword READ keyword NOTIFY changed FINAL)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY changed FINAL)
    Q_PROPERTY(qreal quickId READ quickId NOTIFY changed FINAL)

public:
    explicit QuickMessageView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &QuickMessageView::changed);
    }
    QString text() const { return str("text"); }
    QString keyword() const { return str("keyword"); }
    bool hasMedia() const { return flag("hasMedia"); }
    qreal quickId() const { return num("id"); }

signals:
    void changed();
};

class ReactionOptionView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString emoji READ emoji NOTIFY changed FINAL)
    Q_PROPERTY(QString key READ key NOTIFY changed FINAL)

public:
    explicit ReactionOptionView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &ReactionOptionView::changed);
    }
    QString emoji() const { return str("emoji"); }
    QString key() const { return str("key"); }

signals:
    void changed();
};

class ScheduledMessageView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString messageId READ messageId NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(QString sendState READ sendState NOTIFY changed FINAL)
    Q_PROPERTY(qreal sendAt READ sendAt NOTIFY changed FINAL)

public:
    explicit ScheduledMessageView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &ScheduledMessageView::changed);
    }
    QString messageId() const { return str("id"); }
    QString text() const { return str("text"); }
    QString sendState() const { return str("state"); }
    qreal sendAt() const { return num("sendAt"); }

signals:
    void changed();
};

class FormatStateView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString color READ color NOTIFY changed FINAL)
    Q_PROPERTY(QString list READ list NOTIFY changed FINAL)
    Q_PROPERTY(qreal indent READ indent NOTIFY changed FINAL)
    Q_PROPERTY(QString size READ size NOTIFY changed FINAL)

public:
    explicit FormatStateView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &FormatStateView::changed);
    }
    QString color() const { return str("color"); }
    QString list() const { return str("list"); }
    qreal indent() const { return num("indent"); }
    QString size() const { return str("size"); }
    Q_INVOKABLE bool isOn(const QString& key) const { return flag(key); }

signals:
    void changed();
};

class MemberView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString memberId READ memberId NOTIFY changed FINAL)
    Q_PROPERTY(QString memberName READ memberName NOTIFY changed FINAL)
    Q_PROPERTY(QString memberAvatar READ memberAvatar NOTIFY changed FINAL)
    Q_PROPERTY(QString memberRole READ memberRole NOTIFY changed FINAL)
    Q_PROPERTY(bool memberIsMe READ memberIsMe NOTIFY changed FINAL)

public:
    explicit MemberView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &MemberView::changed);
    }
    QString memberId() const { return str("id"); }
    QString memberName() const { return str("name"); }
    QString memberAvatar() const { return str("avatar"); }
    QString memberRole() const { const QString r = str("role"); return r.isEmpty() ? QStringLiteral("member") : r; }
    bool memberIsMe() const { return flag("isMe"); }

signals:
    void changed();
};

class SharedMediaView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString msgId READ msgId NOTIFY changed FINAL)
    Q_PROPERTY(QString thumb READ thumb NOTIFY changed FINAL)
    Q_PROPERTY(bool isVideo READ isVideo NOTIFY changed FINAL)

public:
    explicit SharedMediaView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &SharedMediaView::changed);
    }
    QString msgId() const { return str("msgId"); }
    QString thumb() const { return str("thumb"); }
    bool isVideo() const { return flag("isVideo"); }

signals:
    void changed();
};

class SharedLinkView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString url READ url NOTIFY changed FINAL)

public:
    explicit SharedLinkView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &SharedLinkView::changed);
    }
    QString title() const { return str("title"); }
    QString url() const { return str("url"); }

signals:
    void changed();
};

class GroupRowView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString groupId READ groupId NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(qreal memberCount READ memberCount NOTIFY changed FINAL)
    Q_PROPERTY(bool isMember READ isMember NOTIFY changed FINAL)

public:
    explicit GroupRowView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &GroupRowView::changed);
    }
    QString groupId() const { return str("id"); }
    QString name() const { return str("name"); }
    QString avatar() const { return str("avatar"); }
    qreal memberCount() const { return num("memberCount"); }
    bool isMember() const { return flag("isMember"); }

signals:
    void changed();
};

class CloudItemView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString msgId READ msgId NOTIFY changed FINAL)
    Q_PROPERTY(QString itemType READ itemType NOTIFY changed FINAL)
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString url READ url NOTIFY changed FINAL)

public:
    explicit CloudItemView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &CloudItemView::changed);
    }
    QString msgId() const { return str("msgId"); }
    QString itemType() const { return str("itemType"); }
    QString title() const { return str("title"); }
    QString url() const { return str("url"); }

signals:
    void changed();
};

class PollRefView : public MapView {
    Q_OBJECT
    Q_PROPERTY(qreal pollId READ pollId NOTIFY changed FINAL)

public:
    explicit PollRefView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::sourceChanged, this, &PollRefView::changed);
    }
    qreal pollId() const { return num("poll_id"); }

signals:
    void changed();
};

}
