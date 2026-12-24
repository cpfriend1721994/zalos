#pragma once

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QString>

#include <functional>

namespace Zalos::Core::Platform {

class BackgroundPortal;

class Autostart : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged FINAL)

public:
    using Translate = std::function<QString(const QString& vi, const QString& en)>;

    explicit Autostart(Translate translate, QObject* parent = nullptr);

    bool enabled() const;
    void setEnabled(bool value);
    static QString filePath();

signals:
    void enabledChanged();
    void notice(const QString& text);

private:
    void requestFromPortal(bool value);

    Translate m_translate;
    BackgroundPortal* m_portal{nullptr};
};

}
