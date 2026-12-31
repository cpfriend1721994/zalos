#pragma once

#include "platform/shortcut_portal.h"

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

#include <functional>

namespace Zalos::Core::Platform {

class ScreenshotKey : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed FINAL)
    Q_PROPERTY(bool available READ available NOTIFY changed FINAL)

public:
    using Translate = std::function<QString(const QString& vi, const QString& en)>;
    enum class State { Off, Asking, Restoring, Active, Lost };

    explicit ScreenshotKey(Translate translate, QObject* parent = nullptr);

    static QString portalTrigger(const QString& keys);

    void setPreferredKeys(const QString& keys) { m_preferredKeys = keys; }
    bool enabled() const { return m_state != State::Off; }
    void setEnabled(bool on);
    bool available() const { return m_available; }
    State state() const { return m_state; }
    QString hint() const;
    void probe();
    void restore();

    void setPortalForTesting(ShortcutPortal* portal) { usePortal(portal); }
    void setRetryDelayForTesting(int ms) { m_retry.setInterval(ms); }

signals:
    void changed();
    void notice(const QString& text);
    void pressed(const QString& activationToken);

private:
    bool ensurePortal();
    void usePortal(ShortcutPortal* portal);
    void ask(State state);
    void turnOff();
    void refuse();
    void drop();
    void onFinished(ShortcutPortal::Outcome outcome, const QString& trigger);

    Translate m_translate;
    ShortcutPortal* m_portal{nullptr};
    QTimer m_retry;
    QElapsedTimer m_lastRetry;
    QString m_preferredKeys;
    QString m_trigger;
    State m_state{State::Off};
    bool m_available{false};
};

}
