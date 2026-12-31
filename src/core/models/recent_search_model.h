#pragma once

#include <QtQml/qqmlregistration.h>

#include <QList>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>

#include <functional>

#include "row_list_model.h"

namespace Zalos::Core::Models {

class RecentSearchModel : public RowListModel {
    Q_OBJECT
    QML_ANONYMOUS

public:
    struct Contact {
        QString name;
        QString avatar;
        bool isGroup{false};
        QVariantList memberAvatars;
        int memberCount{0};
    };
    struct Hooks {
        std::function<QString()> load;
        std::function<void(const QString& saved)> save;
        std::function<Contact(const QString& chat)> contact;
        std::function<bool(const QString& chat)> hiddenChat;
        std::function<bool(const QString& keyword)> secretKeyword;
        std::function<bool()> anyHidden;
    };
    struct Row {
        QString id;
        QString convId;
        QString convName;
        QString avatar;
        QString avatarIcon;
        QString text;
        bool isGroup{false};
        QVariantList memberAvatars;
        int memberCount{0};

        friend bool operator==(const Row&, const Row&) = default;
    };

    explicit RecentSearchModel(Hooks hooks, QObject* parent = nullptr);

    void load();
    void reset();
    void addChat(const QString& chat);
    void addKeyword(const QString& keyword, const QString& chat);
    void touch(const QString& id);
    void removeRow(int row) { remove(m_rows.value(row).id); }
    void remove(const QString& id);
    void clearAll();
    void syncHidden();
    void forgetHidden();
    void setWatched(const QObject* viewer, bool watched);
    void refreshSoon();
    Row row(int row) const { return m_rows.value(row); }
    const QList<Row>& rows() const { return m_rows; }

signals:
    void rowsChanged();

private:
    struct Entry {
        QString chat;
        QString keyword;
        bool hidden{false};

        QString id() const;
    };

    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const RowColumn> columns() const override;

    bool concealed(const Entry& entry) const;
    void add(const Entry& entry);
    void trim();
    void save();
    void refresh();
    Row chatRow(const Entry& entry) const;

    Hooks m_hooks;
    QList<Entry> m_entries;
    QList<Row> m_rows;
    QTimer m_refreshTimer;
    QSet<const QObject*> m_viewers;
};

}
