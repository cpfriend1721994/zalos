#include "views/settings_views.h"

#include "platform/shortcut_map.h"
#include "platform/theme_manager.h"

#include <QVariantMap>

namespace Zalos::Core::Views {

namespace {

struct GroupSpec {
    QString key;
    QStringList commands;
};

const QList<GroupSpec>& groupSpecs() {
    static const QList<GroupSpec> specs = {
        {QStringLiteral("chat"),
         {QStringLiteral("chat.next"), QStringLiteral("chat.previous"), QStringLiteral("chat.nextPane"),
          QStringLiteral("chat.previousPane"), QStringLiteral("chat.pinned1"),
          QStringLiteral("chat.pinned2"), QStringLiteral("chat.pinned3"), QStringLiteral("chat.pinned4"),
          QStringLiteral("chat.pinned5"), QStringLiteral("chat.search"), QStringLiteral("chat.find")}},
        {QStringLiteral("edit"),
         {QStringLiteral("edit.undo"), QStringLiteral("edit.redo"), QStringLiteral("edit.cut"),
          QStringLiteral("edit.copy"), QStringLiteral("edit.paste"), QStringLiteral("edit.selectAll")}},
        {QStringLiteral("composer"),
         {QStringLiteral("composer.replyPrevious"), QStringLiteral("composer.replyNext"),
          QStringLiteral("composer.voice")}},
        {QStringLiteral("call"),
         {QStringLiteral("call.answer"), QStringLiteral("call.decline"), QStringLiteral("call.toggleMic"),
          QStringLiteral("call.toggleCamera"), QStringLiteral("call.hangup")}},
        {QStringLiteral("interface"),
         {QStringLiteral("privacy.antiPeeking"), QStringLiteral("app.zoomIn"), QStringLiteral("app.zoomOut"),
          QStringLiteral("app.zoomReset"), QStringLiteral("app.lock"), QStringLiteral("app.screenshot"),
          QStringLiteral("app.screenshotWindow"), QStringLiteral("app.hide"), QStringLiteral("app.quit"), QStringLiteral("app.shortcuts")}},
    };
    return specs;
}

template <typename T>
qsizetype listCount(QQmlListProperty<T>* property) {
    return static_cast<QList<T*>*>(property->data)->size();
}

template <typename T>
T* listAt(QQmlListProperty<T>* property, qsizetype index) {
    return static_cast<QList<T*>*>(property->data)->at(index);
}

}

ShortcutCommandView::ShortcutCommandView(QObject* parent) : QObject(parent) {}

void ShortcutCommandView::apply(const QString& command, const QStringList& keyList) {
    m_command = command;
    m_keys = keyList;
    emit changed();
}

ShortcutGroupView::ShortcutGroupView(QObject* parent) : QObject(parent) {}

void ShortcutGroupView::apply(const QString& groupKey, const QStringList& commandIds, const Platform::ShortcutMap* shortcuts) {
    m_key = groupKey;
    m_hasKeys = false;
    m_commands.reserve(commandIds.size());
    for (const QString& command : commandIds) {
        const QStringList keys = shortcuts ? shortcuts->keys(command) : QStringList();
        auto* view = new ShortcutCommandView(this);
        view->apply(command, keys);
        m_commands.append(view);
        if (!keys.isEmpty()) m_hasKeys = true;
    }
    emit changed();
}

QQmlListProperty<ShortcutCommandView> ShortcutGroupView::commands() {
    return QQmlListProperty<ShortcutCommandView>(this, &m_commands, &listCount<ShortcutCommandView>, &listAt<ShortcutCommandView>);
}

ShortcutLayout::ShortcutLayout(QObject* parent) : QObject(parent) {}

void ShortcutLayout::setShortcuts(Platform::ShortcutMap* map) {
    if (m_shortcuts == map) return;
    m_shortcuts = map;
    rebuild();
}

ShortcutGroupView* ShortcutLayout::groupAt(int index) const {
    return index >= 0 && index < m_groups.size() ? m_groups.at(index) : nullptr;
}

QStringList ShortcutLayout::chipsFor(const QString& combo) const {
    if (combo.endsWith(QStringLiteral("++"))) return combo.left(combo.size() - 2).split(QLatin1Char('+')) << QStringLiteral("+");
    return combo.split(QLatin1Char('+'));
}

void ShortcutLayout::rebuild() {
    m_groups.clear();

    QStringList grouped;
    for (const GroupSpec& spec : groupSpecs()) {
        grouped += spec.commands;
        auto* group = new ShortcutGroupView(this);
        group->apply(spec.key, spec.commands, m_shortcuts);
        m_groups.append(group);
    }

    QStringList others;
    if (m_shortcuts) {
        const QStringList all = m_shortcuts->commands();
        for (const QString& command : all) {
            if (!grouped.contains(command)) others.append(command);
        }
    }
    if (!others.isEmpty()) {
        auto* group = new ShortcutGroupView(this);
        group->apply(QStringLiteral("other"), others, m_shortcuts);
        m_groups.append(group);
    }
    emit changed();
}

OptionListModel::OptionListModel(QObject* parent) : QAbstractListModel(parent) {}

int OptionListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant OptionListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) return {};
    const Row& row = m_rows.at(index.row());
    switch (role) {
    case ValueRole: return row.value;
    case LabelRole: return row.label;
    case FamilyRole: return row.family;
    case Qt::DisplayRole:
        return QVariantMap{{QStringLiteral("value"), row.value},
                           {QStringLiteral("label"), row.label},
                           {QStringLiteral("family"), row.family}};
    }
    return {};
}

QHash<int, QByteArray> OptionListModel::roleNames() const {
    return {{ValueRole, QByteArrayLiteral("value")},
            {LabelRole, QByteArrayLiteral("label")},
            {FamilyRole, QByteArrayLiteral("family")}};
}

void OptionListModel::clear() {
    if (m_rows.isEmpty()) return;
    beginResetModel();
    m_rows.clear();
    endResetModel();
    emit countChanged();
}

void OptionListModel::append(const QString& value, const QString& label, const QString& family) {
    const int row = static_cast<int>(m_rows.size());
    beginInsertRows(QModelIndex(), row, row);
    m_rows.append(Row{value, label, family});
    endInsertRows();
    emit countChanged();
}

void OptionListModel::appendKeyLabelRows(const QVariantList& rows) {
    for (const QVariant& item : rows) {
        const QVariantMap map = item.toMap();
        append(map.value(QStringLiteral("key")).toString(), map.value(QStringLiteral("label")).toString());
    }
}

void OptionListModel::appendFontFamilies(const QStringList& families, const QString& choice) {
    QList<Row> rows;
    rows.reserve(families.size() + 1);
    if (!choice.isEmpty() && choice != Platform::ThemeManager::desktopFontChoice() && !families.contains(choice))
        rows.append(Row{choice, choice, choice});
    for (const QString& family : families) rows.append(Row{family, family, family});
    if (rows.isEmpty()) return;
    const int first = static_cast<int>(m_rows.size());
    beginInsertRows(QModelIndex(), first, first + static_cast<int>(rows.size()) - 1);
    m_rows.append(rows);
    endInsertRows();
    emit countChanged();
}

int OptionListModel::indexOfValue(const QString& value) const {
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).value == value) return i;
    }
    return 0;
}

QString OptionListModel::valueAt(int index) const {
    return index >= 0 && index < m_rows.size() ? m_rows.at(index).value : QString();
}

BackupFileCheck::BackupFileCheck(QObject* parent) : QObject(parent) {}

bool BackupFileCheck::isPcBackupArchive(const QString& path) const {
    return path.toLower().endsWith(QStringLiteral(".zl.zip"));
}

}
