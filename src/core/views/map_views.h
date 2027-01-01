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
        if (m_source == value) return;
        m_source = value;
        m_map = value.toMap();
        emit changed();
        emit sourceChanged();
    }

signals:
    void sourceChanged();
    void changed();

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
    explicit PinTopicView(QObject* parent = nullptr) : MapView(parent) {}
    QString topicId() const { return str("id"); }
    QString msgId() const { return str("msgId"); }
    QString cliMsgId() const { return str("cliMsgId"); }
    QString title() const { return str("title"); }
    QString senderName() const { return str("senderName"); }
    int topicType() const { return integer("type") > 0 ? integer("type") : 2; }
    int msgType() const { return integer("msgType"); }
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
    explicit ChatItemView(QObject* parent = nullptr) : MapView(parent) {}
    QString uid() const { return str("uid"); }
    QString name() const { return str("name"); }
    QString avatar() const { return str("avatar"); }
    QString keyword() const { return str("keyword"); }
    QString hint() const { return str("hint"); }
    QString preview() const { return str("preview"); }
    QString text() const { return str("text"); }
    QString url() const { return str("url"); }
};

class MessageMenuInfoView : public MapView {
    Q_OBJECT

public:
    explicit MessageMenuInfoView(QObject* parent = nullptr) : MapView(parent) {}
    bool hasMenu() const { return flag("hasMenu"); }
    bool canReply() const { return flag("canReply"); }
    bool canForward() const { return flag("canForward"); }
    bool canCopy() const { return flag("canCopy"); }
    int albumCount() const { return integer("albumCount"); }
    int stickerPack() const { return integer("stickerPack"); }
    bool hasCoords() const { return flag("hasCoords"); }
    qreal lat() const { return num("lat"); }
    qreal lng() const { return num("lng"); }
    qreal bankBin() const { return num("bankBin"); }
    QString bankName() const { return str("bankName"); }
    QString bankAccount() const { return str("bankAccount"); }
    QString bankHolder() const { return str("bankHolder"); }
};

class MessageMenuMessageView : public MapView {
    Q_OBJECT

public:
    explicit MessageMenuMessageView(QObject* parent = nullptr) : MapView(parent) {}
    QString selection() const { return str("selection"); }
    QString messageId() const { return str("id"); }
    QString text() const { return str("text"); }
    bool isMine() const { return flag("isMine"); }
    QString messageType() const { return str("messageType"); }
    QString url() const { return str("url"); }
};

class QuickMessageView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(QString keyword READ keyword NOTIFY changed FINAL)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY changed FINAL)
    Q_PROPERTY(qreal quickId READ quickId NOTIFY changed FINAL)

public:
    explicit QuickMessageView(QObject* parent = nullptr) : MapView(parent) {}
    QString text() const { return str("text"); }
    QString keyword() const { return str("keyword"); }
    bool hasMedia() const { return flag("hasMedia"); }
    qreal quickId() const { return num("id"); }
};

class ReactionOptionView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString emoji READ emoji NOTIFY changed FINAL)
    Q_PROPERTY(QString key READ key NOTIFY changed FINAL)

public:
    explicit ReactionOptionView(QObject* parent = nullptr) : MapView(parent) {}
    QString emoji() const { return str("emoji"); }
    QString key() const { return str("key"); }
};

class ScheduledMessageView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString messageId READ messageId NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(QString sendState READ sendState NOTIFY changed FINAL)
    Q_PROPERTY(qreal sendAt READ sendAt NOTIFY changed FINAL)

public:
    explicit ScheduledMessageView(QObject* parent = nullptr) : MapView(parent) {}
    QString messageId() const { return str("id"); }
    QString text() const { return str("text"); }
    QString sendState() const { return str("state"); }
    qreal sendAt() const { return num("sendAt"); }
};

class FormatStateView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString color READ color NOTIFY changed FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)

public:
    explicit FormatStateView(QObject* parent = nullptr) : MapView(parent) {
        connect(this, &MapView::changed, this, [this] { ++m_revision; });
    }
    QString color() const { return str("color"); }
    int revision() const { return m_revision; }
    Q_INVOKABLE bool isOn(const QString& tool) const {
        if (tool.startsWith(QLatin1String("lst_"))) return str("list") == tool;
        if (tool == QLatin1String("ind_inc")) return num("indent") > 0;
        if (tool == QLatin1String("size")) return !str("size").isEmpty();
        if (tool == QLatin1String("color")) return !color().isEmpty();
        return flag(tool);
    }

private:
    int m_revision{0};
};

class MemberView : public MapView {
    Q_OBJECT
    Q_PROPERTY(QString memberId READ memberId NOTIFY changed FINAL)
    Q_PROPERTY(QString memberName READ memberName NOTIFY changed FINAL)
    Q_PROPERTY(QString memberAvatar READ memberAvatar NOTIFY changed FINAL)
    Q_PROPERTY(QString memberRole READ memberRole NOTIFY changed FINAL)
    Q_PROPERTY(bool memberIsMe READ memberIsMe NOTIFY changed FINAL)

public:
    explicit MemberView(QObject* parent = nullptr) : MapView(parent) {}
    QString memberId() const { return str("id"); }
    QString memberName() const { return str("name"); }
    QString memberAvatar() const { return str("avatar"); }
    QString memberRole() const { const QString r = str("role"); return r.isEmpty() ? QStringLiteral("member") : r; }
    bool memberIsMe() const { return flag("isMe"); }
};

class CloudSummaryView : public MapView {
    Q_OBJECT
    Q_PROPERTY(int mediaCount READ mediaCount NOTIFY changed FINAL)
    Q_PROPERTY(int fileCount READ fileCount NOTIFY changed FINAL)
    Q_PROPERTY(int linkCount READ linkCount NOTIFY changed FINAL)
    Q_PROPERTY(int mapCount READ mapCount NOTIFY changed FINAL)
    Q_PROPERTY(int bankCount READ bankCount NOTIFY changed FINAL)
    Q_PROPERTY(qreal fileBytes READ fileBytes NOTIFY changed FINAL)

public:
    explicit CloudSummaryView(QObject* parent = nullptr) : MapView(parent) {}
    int mediaCount() const { return integer("mediaCount"); }
    int fileCount() const { return integer("fileCount"); }
    int linkCount() const { return integer("linkCount"); }
    int mapCount() const { return integer("mapCount"); }
    int bankCount() const { return integer("bankCount"); }
    qreal fileBytes() const { return num("fileBytes"); }
};

class PollRefView : public MapView {
    Q_OBJECT
    Q_PROPERTY(qreal pollId READ pollId NOTIFY changed FINAL)

public:
    explicit PollRefView(QObject* parent = nullptr) : MapView(parent) {}
    qreal pollId() const { return num("poll_id"); }
};

}
