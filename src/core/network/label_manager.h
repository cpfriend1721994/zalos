#pragma once

#include <QtQml/qqmlregistration.h>

#include <QHash>
#include <QJsonArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

#include "session_service.h"

namespace Zalos::Core::Network {

class ZaloSession;

class LabelManager : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QVariantList labels READ labels NOTIFY labelsChanged FINAL)
    Q_PROPERTY(QStringList palette READ palette CONSTANT FINAL)
    Q_PROPERTY(int maxLabels READ maxLabels CONSTANT FINAL)
    Q_PROPERTY(int maxNameLength READ maxNameLength CONSTANT FINAL)
    Q_PROPERTY(bool loaded READ loaded NOTIFY labelsChanged FINAL)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)
    Q_PROPERTY(bool manageOpen READ manageOpen WRITE setManageOpen NOTIFY manageOpenChanged FINAL)

public:
    struct Hooks : ServiceHooks {
        std::function<bool(const QString&)> isGroup;
        std::function<void(const QHash<QString, QVariantMap>&)> apply;
        std::function<void(const QJsonObject&)> persist;
    };

    static constexpr int kMaxLabels = 15;
    static constexpr int kMaxNameLength = 30;
    static constexpr int kMaxChatsPerLabel = 5000;
    static const QStringList& defaultPalette();

    explicit LabelManager(Hooks hooks, QObject* parent = nullptr);

    QVariantList labels() const;
    QStringList palette() const { return defaultPalette(); }
    int maxLabels() const { return kMaxLabels; }
    int maxNameLength() const { return kMaxNameLength; }
    bool loaded() const { return m_loaded; }
    bool busy() const { return m_busy; }
    bool manageOpen() const { return m_manageOpen; }
    void setManageOpen(bool open);

    void applyCached(const QJsonObject& data);
    void applyServer(const QJsonObject& data);
    void reset() override;

    Q_INVOKABLE void reload();
    int labelOf(const QString& convId) const;
    Q_INVOKABLE void assign(const QString& convId, int labelId);
    Q_INVOKABLE void setMembers(int labelId, const QStringList& chosen, const QStringList& offered);
    void assignMany(const QStringList& convIds, int labelId);
    Q_INVOKABLE QString create(const QString& text, const QString& color);
    Q_INVOKABLE QString edit(int labelId, const QString& text, const QString& color);
    Q_INVOKABLE void remove(int labelId);
    Q_INVOKABLE void move(int labelId, int delta);

    static QString encodeConvId(const QString& convId, bool isGroup) { return isGroup ? "g" + convId : convId; }
    static QString decodeConvId(const QString& raw);
    static QJsonArray parseLabelData(const QJsonValue& raw);
    qint64 versionForTesting() const { return m_version; }
    QJsonArray assignedForTesting(const QString& convId, int labelId) const { return withAssignment(convId, labelId); }
    QJsonArray lastSubmittedForTesting() const { return m_lastSubmitted; }

signals:
    void labelsChanged();
    void busyChanged();
    void manageOpenChanged();

private:
    struct Relabelled {
        QJsonArray labels;
        qsizetype targetSize{-1};
    };

    QString validateName(const QString& text, int ignoreId) const;
    QJsonArray withAssignment(const QString& convId, int labelId) const;
    Relabelled relabelled(int labelId, const QStringList& added, const QStringList& removed) const;
    void submitMembers(const Relabelled& next, const QString& okNotice);
    void submit(const QJsonArray& next, const QString& okNotice);
    void publish();

    Hooks m_hooks;
    QJsonArray m_data;
    qint64 m_version{0};
    bool m_loaded{false};
    bool m_busy{false};
    bool m_manageOpen{false};
    QJsonArray m_lastSubmitted;
};

}
