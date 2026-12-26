#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include "views/chat_suggest_views.h"

#include "models/row_list_model.h"

namespace Zalos::Core::Views {

class DraftAttachmentModel : public Models::RowListModel {
    Q_OBJECT

public:
    enum Role { UrlRole = Qt::UserRole + 1, NameRole, IsImageRole, IsVideoRole, FileSizeRole };

    explicit DraftAttachmentModel(QObject* parent = nullptr);

    Q_INVOKABLE void addRow(const QVariantMap& row);
    Q_INVOKABLE void addRows(const QVariantList& rows);
    Q_INVOKABLE void putRow(const QVariantMap& row, const QString& replacedUrl);
    Q_INVOKABLE void removeAt(int index);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QString urlAt(int index) const;
    Q_INVOKABLE QStringList urls() const;
    Q_INVOKABLE bool isImageAt(int index) const;

private:
    int rowTotal() const override { return int(m_items.size()); }
    const void* rowAt(int row) const override { return &m_items.at(row); }
    std::span<const Models::RowColumn> columns() const override;

    struct Entry {
        QString url;
        QString name;
        bool isImage{false};
        bool isVideo{false};
        qint64 size{0};
    };
    int indexOfUrl(const QString& url) const;
    static Entry entryOf(const QVariantMap& row);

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
    Q_INVOKABLE bool hasDigitRun(const QString& text, int count) const;
    Q_INVOKABLE bool isPrintableToken(const QString& text) const;
    Q_INVOKABLE bool hasWhitespace(const QString& text) const;

signals:
    void clientChanged();
    void groupIdChanged();

private:
    QObject* m_client{nullptr};
    QString m_groupId;
};

}
