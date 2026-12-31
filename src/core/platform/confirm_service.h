#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <functional>

namespace Zalos::Core::Platform {

struct ConfirmRequest {
    QString name;
    QString title;
    QString message;
    QString okText;
    bool danger{true};
    int maxWidth{360};
};

class ConfirmService : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString name READ name NOTIFY requested FINAL)
    Q_PROPERTY(QString title READ title NOTIFY requested FINAL)
    Q_PROPERTY(QString message READ message NOTIFY requested FINAL)
    Q_PROPERTY(QString okText READ okText NOTIFY requested FINAL)
    Q_PROPERTY(bool danger READ danger NOTIFY requested FINAL)
    Q_PROPERTY(int maxWidth READ maxWidth NOTIFY requested FINAL)

public:
    using Action = std::function<void()>;

    explicit ConfirmService(QObject* parent = nullptr) : QObject(parent) {}

    QString name() const { return m_request.name; }
    QString title() const { return m_request.title; }
    QString message() const { return m_request.message; }
    QString okText() const { return m_request.okText; }
    bool danger() const { return m_request.danger; }
    int maxWidth() const { return m_request.maxWidth; }

    void ask(ConfirmRequest request, Action onAccepted);
    Q_INVOKABLE void accept();
    Q_INVOKABLE void dismiss();

signals:
    void requested();
    void dismissed();

private:
    ConfirmRequest m_request;
    Action m_onAccepted;
};

}
