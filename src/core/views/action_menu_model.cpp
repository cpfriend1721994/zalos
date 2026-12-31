#include "views/action_menu_model.h"

#include "network/zalo_client.h"

#include <QDebug>

namespace Zalos::Core::Views {

using Kind = Platform::MenuEntry::Kind;

MenuRows::Row& MenuRows::add(const QString& id, const char* icon, const QString& label, Action action) {
    Row row;
    row.id = id;
    row.entry.name = id;
    row.entry.icon = QString::fromLatin1(icon);
    row.entry.label = label;
    row.action = std::move(action);
    m_rows.append(std::move(row));
    return m_rows.last();
}

MenuRows::Row& MenuRows::submenu(const QString& id, const char* icon, const QString& label, const QString& name, int width,
                                 Fill children) {
    Row& row = add(id, icon, label, {});
    row.entry.submenu = true;
    row.children = std::move(children);
    row.submenuName = name;
    row.submenuWidth = width;
    return row;
}

MenuRows::Row& MenuRows::header(const QString& label, Kind kind) {
    Row& row = add(QStringLiteral("menuHeader"), "", label, {});
    row.entry.kind = kind;
    return row;
}

void MenuRows::divider(const char* id) {
    if (m_rows.isEmpty() || m_rows.last().entry.kind == Kind::Divider) return;
    add(QString::fromLatin1(id), "", {}, {}).entry.kind = Kind::Divider;
}

QList<MenuRows::Row> MenuRows::take() {
    if (!m_rows.isEmpty() && m_rows.last().entry.kind == Kind::Divider) m_rows.removeLast();
    return std::move(m_rows);
}

ActionMenuModel::ActionMenuModel(QObject* parent) : RowListModel(parent), m_client(Network::ZaloClient::s_instance) {
    if (m_client) follow(m_client.data(), &Network::ZaloClient::appLanguageChanged);
}

QString ActionMenuModel::L(const char* vi, const char* en) {
    const Network::ZaloClient* client = Network::ZaloClient::s_instance;
    return QString::fromUtf8(client && client->appLanguage() == QLatin1String("en") ? en : vi);
}

std::span<const Models::RowColumn> ActionMenuModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {Models::column<&Row::entry>("entry")};
    return kColumns;
}

void ActionMenuModel::fill(MenuRows& rows) {
    if (m_fill) m_fill(rows);
}

void ActionMenuModel::refresh() {
    if (!m_client) return;
    MenuRows built;
    fill(built);
    QList<Row> rows;
    QHash<QString, Behaviour> behaviours;
    for (MenuRows::Row& row : built.take()) {
        behaviours.insert(row.id, {std::move(row.action), std::move(row.children), row.submenuName, row.submenuWidth});
        rows.append({row.id, row.entry});
    }
    m_behaviours = std::move(behaviours);
    applyRows(m_rows, std::move(rows));
    for (auto it = m_submenus.cbegin(); it != m_submenus.cend(); ++it) {
        if (!it.value()) continue;
        it.value()->m_fill = m_behaviours.value(it.key()).children;
        it.value()->refresh();
    }
}

ActionMenuModel::Behaviour ActionMenuModel::behaviourAt(int row) const {
    return row >= 0 && row < m_rows.size() ? m_behaviours.value(m_rows.at(row).id) : Behaviour{};
}

void ActionMenuModel::trigger(int row) const {
    if (const MenuRows::Action action = behaviourAt(row).action) action();
}

QObject* ActionMenuModel::createSubmenu(int row, QQmlComponent* component, QQuickItem* item, QQuickItem* owner) {
    const Behaviour behaviour = behaviourAt(row);
    if (!behaviour.children || !component || !item) return nullptr;
    auto* model = new ActionMenuModel(this);
    model->m_fill = behaviour.children;
    model->m_submenuWidth = behaviour.submenuWidth;
    model->refresh();
    QObject* created = component->beginCreate(component->creationContext());
    if (!created) {
        qWarning().noquote() << "ActionMenuModel:" << component->errorString();
        delete model;
        return nullptr;
    }
    created->setParent(item);
    created->setObjectName(behaviour.submenuName);
    if (auto* popup = qobject_cast<QQuickItem*>(created)) popup->setParentItem(item);
    component->setInitialProperties(created, {{QStringLiteral("row"), QVariant::fromValue(item)},
                                              {QStringLiteral("owner"), QVariant::fromValue(owner)},
                                              {QStringLiteral("actions"), QVariant::fromValue(model)}});
    component->completeCreate();
    m_submenus.insert(m_rows.at(row).id, model);
    return created;
}

}
