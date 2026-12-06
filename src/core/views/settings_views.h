#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QObject>
#include <QQmlListProperty>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace Zalos::Core::Platform {
class ShortcutMap;
}

namespace Zalos::Core::Views {

class ShortcutCommandView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString command READ command NOTIFY changed FINAL)
    Q_PROPERTY(QStringList keys READ keys NOTIFY changed FINAL)
    Q_PROPERTY(bool hasKeys READ hasKeys NOTIFY changed FINAL)

public:
    explicit ShortcutCommandView(QObject* parent = nullptr);
    void apply(const QString& command, const QStringList& keyList);
    QString command() const { return m_command; }
    QStringList keys() const { return m_keys; }
    bool hasKeys() const { return !m_keys.isEmpty(); }

signals:
    void changed();

private:
    QString m_command;
    QStringList m_keys;
};

class ShortcutGroupView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString key READ key NOTIFY changed FINAL)
    Q_PROPERTY(bool hasKeys READ hasKeys NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::ShortcutCommandView> commands READ commands NOTIFY changed FINAL)

public:
    explicit ShortcutGroupView(QObject* parent = nullptr);
    void apply(const QString& groupKey, const QStringList& commandIds, const Zalos::Core::Platform::ShortcutMap* shortcuts);
    QString key() const { return m_key; }
    bool hasKeys() const { return m_hasKeys; }
    QQmlListProperty<ShortcutCommandView> commands();

signals:
    void changed();

private:
    QString m_key;
    bool m_hasKeys{false};
    QList<ShortcutCommandView*> m_commands;
};

class ShortcutLayout : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Platform::ShortcutMap* shortcuts READ shortcuts WRITE setShortcuts NOTIFY changed FINAL)
    Q_PROPERTY(int groupCount READ groupCount NOTIFY changed FINAL)

public:
    explicit ShortcutLayout(QObject* parent = nullptr);
    Zalos::Core::Platform::ShortcutMap* shortcuts() const { return m_shortcuts; }
    void setShortcuts(Zalos::Core::Platform::ShortcutMap* map);
    int groupCount() const { return static_cast<int>(m_groups.size()); }
    Q_INVOKABLE Zalos::Core::Views::ShortcutGroupView* groupAt(int index) const;
    Q_INVOKABLE QStringList chipsFor(const QString& combo) const;

signals:
    void changed();

private:
    void rebuild();

    Zalos::Core::Platform::ShortcutMap* m_shortcuts{nullptr};
    QList<ShortcutGroupView*> m_groups;
};

class OptionListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Role { ValueRole = Qt::UserRole + 1, LabelRole, FamilyRole };
    explicit OptionListModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return static_cast<int>(m_rows.size()); }

    Q_INVOKABLE void clear();
    Q_INVOKABLE void append(const QString& value, const QString& label, const QString& family = QString());
    Q_INVOKABLE void appendKeyLabelRows(const QVariantList& rows);
    Q_INVOKABLE void appendFontFamilies(const QStringList& families, const QString& choice);
    Q_INVOKABLE int indexOfValue(const QString& value) const;
    Q_INVOKABLE QString valueAt(int index) const;

signals:
    void countChanged();

private:
    struct Row {
        QString value;
        QString label;
        QString family;
    };
    QList<Row> m_rows;
};

class BackupFileCheck : public QObject {
    Q_OBJECT

public:
    explicit BackupFileCheck(QObject* parent = nullptr);
    Q_INVOKABLE bool isPcBackupArchive(const QString& path) const;
};

}
