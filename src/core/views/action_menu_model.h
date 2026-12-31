#pragma once

#include <QColor>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QQmlComponent>
#include <QQuickItem>
#include <QString>

#include <functional>
#include <utility>

#include "models/row_list_model.h"
#include "platform/menu_entry.h"

namespace Zalos::Core::Network {
class ZaloClient;
}

namespace Zalos::Core::Views {

class MenuRows {
public:
    using Action = std::function<void()>;
    using Fill = std::function<void(MenuRows&)>;

    struct Row {
        QString id;
        Platform::MenuEntry entry;
        Action action;
        Fill children;
        QString submenuName;
        int submenuWidth{120};

        Row& danger() { entry.danger = true; return *this; }
        Row& enabled(bool on) { entry.enabled = on; return *this; }
        Row& check(bool on) { entry.checkable = true; entry.checked = on; return *this; }
        Row& shortcut(const QString& keys) { entry.shortcut = keys; return *this; }
        Row& dot(const QColor& color) { entry.showDot = true; entry.dot = color; return *this; }
        Row& keepOpen() { entry.keepsOpen = true; return *this; }
    };

    Row& add(const QString& id, const char* icon, const QString& label, Action action);
    Row& submenu(const QString& id, const char* icon, const QString& label, const QString& name, int width, Fill children);
    Row& header(const QString& label, Platform::MenuEntry::Kind kind = Platform::MenuEntry::Kind::Header);
    void divider(const char* id);
    QList<Row> take();

private:
    QList<Row> m_rows;
};

class ActionMenuModel : public Models::RowListModel {
    Q_OBJECT
    Q_PROPERTY(int submenuWidth READ submenuWidth CONSTANT FINAL)

public:
    explicit ActionMenuModel(QObject* parent = nullptr);

    int submenuWidth() const { return m_submenuWidth; }

    Q_INVOKABLE void trigger(int row) const;
    Q_INVOKABLE QObject* createSubmenu(int row, QQmlComponent* component, QQuickItem* item, QQuickItem* owner);

public slots:
    void refresh();

protected:
    virtual void fill(MenuRows& rows);

    template <typename Value>
    void assign(Value& member, const Value& value) {
        if (member == value) return;
        member = value;
        refresh();
        emit inputsChanged();
    }
    template <typename Sender, typename... Signals>
    void follow(const Sender* sender, Signals... changes) {
        (connect(sender, changes, this, &ActionMenuModel::refresh, Qt::UniqueConnection), ...);
    }

    static QString L(const char* vi, const char* en);

    QPointer<Network::ZaloClient> m_client;

signals:
    void inputsChanged();

private:
    struct Row {
        QString id;
        Platform::MenuEntry entry;
    };
    struct Behaviour {
        MenuRows::Action action;
        MenuRows::Fill children;
        QString submenuName;
        int submenuWidth{0};
    };

    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const Models::RowColumn> columns() const override;
    Behaviour behaviourAt(int row) const;

    QList<Row> m_rows;
    QHash<QString, Behaviour> m_behaviours;
    QHash<QString, QPointer<ActionMenuModel>> m_submenus;
    MenuRows::Fill m_fill;
    int m_submenuWidth{0};
};

}
