#pragma once

#include <QList>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include "views/chat_suggest_views.h"

#include "models/row_list_model.h"
#include "network/bank_catalog.h"

Q_MOC_INCLUDE("network/bank_directory.h")

namespace Zalos::Core::Network { class BankDirectory; }

namespace Zalos::Core::Views {

class DraftAttachmentModel : public Models::RowListModel {
    Q_OBJECT

public:
    enum Role { UrlRole = Qt::UserRole + 1, NameRole, IsImageRole, IsVideoRole, FileSizeRole, GlyphRole };

    explicit DraftAttachmentModel(QObject* parent = nullptr);

    void addRow(const QVariantMap& row);
    Q_INVOKABLE void addRows(const QVariantList& rows);
    Q_INVOKABLE void putRow(const QVariantMap& row, const QString& replacedUrl);
    Q_INVOKABLE void removeAt(int index);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QVariantList takeRows();
    QString urlAt(int index) const;
    Q_INVOKABLE QStringList urls() const;
    bool isImageAt(int index) const;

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
        bool isFolder{false};
        QString glyph;
    };
    int indexOfUrl(const QString& url) const;
    static Entry entryOf(const QVariantMap& row);

    QList<Entry> m_items;
};

class ChatComposerView : public ChatSuggestView {
    Q_OBJECT
    Q_PROPERTY(QObject* client READ client WRITE setClient NOTIFY clientChanged FINAL)
    Q_PROPERTY(QString groupId READ groupId WRITE setGroupId NOTIFY groupIdChanged FINAL)
    Q_PROPERTY(Zalos::Core::Network::BankDirectory* bankDirectory READ bankDirectory WRITE setBankDirectory NOTIFY bankDirectoryChanged FINAL)
    Q_PROPERTY(int bankHintBin READ bankHintBin NOTIFY bankHintChanged FINAL)
    Q_PROPERTY(QString bankHintName READ bankHintName NOTIFY bankHintChanged FINAL)
    Q_PROPERTY(QString bankHintNumber READ bankHintNumber NOTIFY bankHintChanged FINAL)
    Q_PROPERTY(QString bankHintHolder READ bankHintHolder NOTIFY bankHintChanged FINAL)

public:
    explicit ChatComposerView(QObject* parent = nullptr);
    ~ChatComposerView() override;

    QObject* client() const { return m_client; }
    void setClient(QObject* client);
    QString groupId() const { return m_groupId; }
    void setGroupId(const QString& groupId);
    Network::BankDirectory* bankDirectory() const;
    void setBankDirectory(Network::BankDirectory* directory);
    int bankHintBin() const { return m_bankHint.bin; }
    QString bankHintName() const { return m_bankHint.bankName; }
    QString bankHintNumber() const { return m_bankHint.accountNumber; }
    QString bankHintHolder() const { return m_bankHint.holderName; }

    QVariantList mentionCandidates(const QString& query, const QString& allHint) const;
    bool hasQuickMessages() const;
    QVariantList quickMatches(const QString& query, int limit) const;
    Q_INVOKABLE void readBankHint(const QString& text);
    static QString joinedSpeech(const QString& before, const QString& text, const QString& after);
    Q_INVOKABLE QString spacedSpeech(const QString& text, const QString& before, const QString& after) const;
    Q_INVOKABLE QString spacedEmoji(const QString& emoji, const QString& before, const QString& after) const;

signals:
    void clientChanged();
    void groupIdChanged();
    void bankDirectoryChanged();
    void bankHintChanged();

private:
    QObject* m_client{nullptr};
    QString m_groupId;
    QPointer<Network::BankDirectory> m_bankDirectory;
    Network::BankCatalog::BankHint m_bankHint;
};

}
