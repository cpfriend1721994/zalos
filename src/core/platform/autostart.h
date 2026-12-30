#pragma once

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QString>

#include <functional>
#include <utility>

namespace Zalos::Core::Platform {

class BackgroundPortal;

class Autostart : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged FINAL)

public:
    using Translate = std::function<QString(const QString& vi, const QString& en)>;
    using PortalSender = std::function<void(BackgroundPortal* portal, bool autostart, const QString& reason)>;

    explicit Autostart(Translate translate, QObject* parent = nullptr);

    bool enabled() const;
    void setEnabled(bool value);
    static QString filePath();
    Q_INVOKABLE void noteHiddenToTray();

    void setPortalSenderForTesting(PortalSender sender) { m_portalSender = std::move(sender); }

signals:
    void enabledChanged();
    void notice(const QString& text);

private:
    enum class Ask { Autostart, Background };

    void requestFromPortal(bool value);
    void askPortal(Ask ask, bool autostart, const QString& reason);

    Translate m_translate;
    PortalSender m_portalSender;
    BackgroundPortal* m_portal{nullptr};
    bool m_backgroundTried{false};
};

}
