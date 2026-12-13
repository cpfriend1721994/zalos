#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include "views/chat_suggest_views.h"

namespace Zalos::Core::Views {

class DraftAttachmentModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Role { UrlRole = Qt::UserRole + 1, NameRole, IsImageRole, IsVideoRole, FileSizeRole };

    explicit DraftAttachmentModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return int(m_items.size()); }
    Q_INVOKABLE void addRow(const QVariantMap& row);
    Q_INVOKABLE void addRows(const QVariantList& rows);
    Q_INVOKABLE void removeAt(int index);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QString urlAt(int index) const;
    Q_INVOKABLE bool isImageAt(int index) const;

signals:
    void countChanged();

private:
    struct Entry {
        QString url;
        QString name;
        bool isImage{false};
        bool isVideo{false};
        qint64 size{0};
    };
    bool containsUrl(const QString& url) const;
    void appendEntry(const QVariantMap& row);

    QList<Entry> m_items;
};

class ChatComposerView : public ChatSuggestView {
    Q_OBJECT
    Q_PROPERTY(QObject* client READ client WRITE setClient NOTIFY clientChanged FINAL)
    Q_PROPERTY(QString groupId READ groupId WRITE setGroupId NOTIFY groupIdChanged FINAL)

public:
    explicit ChatComposerView(QObject* parent = nullptr);

    QObject* client() const { return m_client; }
    void setClient(QObject* client);
    QString groupId() const { return m_groupId; }
    void setGroupId(const QString& groupId);

    Q_INVOKABLE QVariantList mentionCandidates(const QString& query, const QString& allHint) const;
    Q_INVOKABLE bool hasQuickMessages() const;
    Q_INVOKABLE QVariantList quickMatches(const QString& query, int limit) const;
    Q_INVOKABLE void addMentionPick(const QString& uid, const QString& label);
    Q_INVOKABLE void clearMentionPicks();
    Q_INVOKABLE QVariantList collectMentions(const QString& text) const;
    Q_INVOKABLE bool hasDigitRun(const QString& text, int count) const;
    Q_INVOKABLE bool isPrintableToken(const QString& text) const;
    Q_INVOKABLE bool hasWhitespace(const QString& text) const;
    Q_INVOKABLE bool containsText(const QString& text, const QString& needle) const;

signals:
    void clientChanged();
    void groupIdChanged();

private:
    struct MentionPick {
        QString uid;
        QString label;
    };

    QObject* m_client{nullptr};
    QString m_groupId;
    QList<MentionPick> m_mentionPicks;
};

}
