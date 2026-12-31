#pragma once

#include <QDate>
#include <QList>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <functional>

#include "models/row_list_model.h"
#include "platform/people_board.h"

namespace Zalos::Core::Network { class FriendBook; class ZaloClient; }

namespace Zalos::Core::Views {

struct ContactPageSpec;

class ContactPages : public Models::RowListModel {
    Q_OBJECT
    QML_NAMED_ELEMENT(ContactPages)
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString glyph READ glyph NOTIFY changed FINAL)
    Q_PROPERTY(bool showsToday READ showsToday NOTIFY changed FINAL)
    Q_PROPERTY(QString emptyTitle READ emptyTitle NOTIFY changed FINAL)
    Q_PROPERTY(QString emptyHint READ emptyHint NOTIFY changed FINAL)
    Q_PROPERTY(QString emptyGlyph READ emptyGlyph NOTIFY changed FINAL)

public:
    explicit ContactPages(QObject* parent = nullptr);

    QString title() const;
    QString glyph() const;
    bool showsToday() const;
    QString emptyTitle() const;
    QString emptyHint() const;
    QString emptyGlyph() const;

    Q_INVOKABLE void open(const QString& key);
    Q_INVOKABLE void toggleClose(const QString& uid);

signals:
    void changed();

private:
    struct Row {
        QString id;
        QString key;
        QString glyph;
        QString label;
        QString chip;
        int people{0};
        bool alert{false};
        bool current{false};
    };

    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const Models::RowColumn> columns() const override;
    const ContactPageSpec& page() const;
    bool searching() const;
    void refresh();

    QPointer<Network::ZaloClient> m_client;
    QList<Row> m_rows;
};

class FriendsToday : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(FriendsToday)
    Q_PROPERTY(Zalos::Core::Platform::PeopleBoard board READ board NOTIFY changed FINAL)
    Q_PROPERTY(bool quiet READ quiet NOTIFY changed FINAL)

public:
    explicit FriendsToday(QObject* parent = nullptr);

    Platform::PeopleBoard board() const { return m_board; }
    bool quiet() const;

    Q_INVOKABLE void open(const QString& section, const QString& uid);
    Q_INVOKABLE void dismiss(const QString& section, const QString& uid);
    Q_INVOKABLE void showAll(const QString& section);

signals:
    void changed();

private:
    using People = QList<Platform::BoardPerson>;

    void refresh();
    Platform::BoardPerson person(const QString& uid) const;
    People birthdays(const QDate& today) const;
    People closeFriends() const;
    People online() const;
    People toGreet(const QDate& today) const;
    People quietFriends(qint64 now) const;
    People suggestions(qint64 now) const;
    QStringList byActivity(const std::function<bool(const QString&)>& wanted) const;
    void greet(const QString& uid);

    QPointer<Network::ZaloClient> m_client;
    Network::FriendBook* m_book{nullptr};
    Platform::PeopleBoard m_board;
    QTimer m_midnight;
};

}
