#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "views/chat_suggest_views.h"

#include "models/row_list_model.h"

namespace Zalos::Core::Network { class ZaloClient; }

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
    Q_INVOKABLE void addMentionPick(const QString& uid, const QString& label);
    Q_INVOKABLE void clearMentionPicks();
    Q_INVOKABLE QVariantList collectMentions(const QString& text) const;
    Q_INVOKABLE bool hasDigitRun(const QString& text, int count) const;
    Q_INVOKABLE bool isPrintableToken(const QString& text) const;
    Q_INVOKABLE bool hasWhitespace(const QString& text) const;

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

class ChatSuggestController : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Views::ChatComposerView* source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(bool isGroup READ isGroup WRITE setIsGroup NOTIFY isGroupChanged FINAL)
    Q_PROPERTY(QString allHint READ allHint WRITE setAllHint NOTIFY allHintChanged FINAL)
    Q_PROPERTY(QString mode READ mode NOTIFY modeChanged FINAL)
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY itemsChanged FINAL)
    Q_PROPERTY(int index READ index WRITE setIndex NOTIFY indexChanged FINAL)

public:
    explicit ChatSuggestController(QObject* parent = nullptr);

    ChatComposerView* source() const { return m_source.data(); }
    void setSource(ChatComposerView* source);
    bool isGroup() const { return m_isGroup; }
    void setIsGroup(bool isGroup);
    QString allHint() const { return m_allHint; }
    void setAllHint(const QString& allHint);
    QString mode() const { return m_mode; }
    QVariantList items() const { return m_items; }
    int count() const { return int(m_items.size()); }
    int index() const { return m_index; }
    void setIndex(int index);

    Q_INVOKABLE void update(const QString& composed, int cursor);
    Q_INVOKABLE void accept(int at, const QString& composed, int cursor);
    Q_INVOKABLE void close();
    Q_INVOKABLE void invalidate();

signals:
    void sourceChanged();
    void isGroupChanged();
    void allHintChanged();
    void modeChanged();
    void itemsChanged();
    void indexChanged();
    void textReplaced(const QString& text, int cursor);

private:
    Network::ZaloClient* client() const;
    void bindGifResults();
    void applyGifResults();
    void setMode(const QString& mode);
    void setItems(const QVariantList& items);

    QPointer<ChatComposerView> m_source;
    QMetaObject::Connection m_gifResults;
    QTimer m_gifTimer;
    QString m_gifQuery;
    QString m_allHint;
    QString m_mode;
    QVariantList m_items;
    QString m_lastText;
    int m_lastCursor{-1};
    int m_start{-1};
    int m_index{0};
    bool m_isGroup{false};
};

}
