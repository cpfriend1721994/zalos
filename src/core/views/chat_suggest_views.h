#pragma once

#include "views/view_list_pool.h"

#include <QList>
#include <QObject>
#include <QQmlListProperty>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Views {

class GroupMemberView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString memberId READ memberId NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString foldedName READ foldedName NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(bool isMe READ isMe NOTIFY changed FINAL)

public:
    explicit GroupMemberView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString memberId() const { return m_memberId; }
    QString name() const { return m_name; }
    QString foldedName() const { return m_foldedName; }
    QString avatar() const { return m_avatar; }
    bool isMe() const { return m_isMe; }

signals:
    void changed();

private:
    QString m_memberId;
    QString m_name;
    QString m_foldedName;
    QString m_avatar;
    bool m_isMe{false};
};

class QuickMessageView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString keyword READ keyword NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(QString preview READ preview NOTIFY changed FINAL)

public:
    explicit QuickMessageView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString keyword() const { return m_keyword; }
    QString text() const { return m_text; }
    QString preview() const;

signals:
    void changed();

private:
    QString m_keyword;
    QString m_text;
};

class DraftAttachmentView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString url READ url NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(bool isImage READ isImage NOTIFY changed FINAL)
    Q_PROPERTY(bool isVideo READ isVideo NOTIFY changed FINAL)
    Q_PROPERTY(qint64 size READ size NOTIFY changed FINAL)

public:
    explicit DraftAttachmentView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString url() const { return m_url; }
    QString name() const { return m_name; }
    bool isImage() const { return m_isImage; }
    bool isVideo() const { return m_isVideo; }
    qint64 size() const { return m_size; }

signals:
    void changed();

private:
    QString m_url;
    QString m_name;
    bool m_isImage{false};
    bool m_isVideo{false};
    qint64 m_size{0};
};

class ChatSuggestView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::GroupMemberView> members READ members NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::QuickMessageView> quickMessages READ quickMessages NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::DraftAttachmentView> attachments READ attachments NOTIFY changed FINAL)

public:
    explicit ChatSuggestView(QObject* parent = nullptr);
    void applyMembers(const QVariantList& rows);
    void applyQuickMessages(const QVariantList& rows);
    void applyAttachments(const QVariantList& rows);
    QQmlListProperty<GroupMemberView> members();
    QQmlListProperty<QuickMessageView> quickMessages();
    QQmlListProperty<DraftAttachmentView> attachments();
    Q_INVOKABLE int mentionStart(const QString& before) const;
    Q_INVOKABLE QString mentionQuery(const QString& before) const;
    Q_INVOKABLE bool quickMatch(const QString& before) const;
    Q_INVOKABLE QString quickQuery(const QString& before) const;
    Q_INVOKABLE bool gifMatch(const QString& before) const;
    Q_INVOKABLE QVariantList mentionMatches(const QString& foldedQuery, int limit) const;
    Q_INVOKABLE QString gifQuery(const QString& before) const;

signals:
    void changed();

private:
    PooledList<GroupMemberView> m_members;
    PooledList<QuickMessageView> m_quickMessages;
    PooledList<DraftAttachmentView> m_attachments;
};

}
