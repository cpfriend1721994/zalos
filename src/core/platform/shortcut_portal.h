#pragma once

#include <QObject>
#include <QString>

namespace Zalos::Core::Platform {

struct ShortcutRequest {
    QString id;
    QString description;
    QString trigger;
};

class ShortcutPortal : public QObject {
    Q_OBJECT

public:
    enum class Outcome { Bound, Cancelled, Denied, Unreachable };

    explicit ShortcutPortal(QObject* parent = nullptr) : QObject(parent) {}

    static ShortcutPortal* create(QObject* parent);

    virtual void probe() = 0;
    virtual void bind(const ShortcutRequest& request) = 0;
    virtual bool configure() = 0;
    virtual void release() = 0;

signals:
    void probed(bool available);
    void finished(Zalos::Core::Platform::ShortcutPortal::Outcome outcome, const QString& trigger);
    void triggerChanged(const QString& trigger);
    void activated(const QString& activationToken);
    void lost();
    void returned();
};

}
