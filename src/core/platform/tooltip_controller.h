#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QString>

namespace Zalos::Core::Platform {

class TooltipController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QQuickItem* target READ target NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(int delay READ delay NOTIFY changed FINAL)

public:
    explicit TooltipController(QObject* parent = nullptr);
    ~TooltipController() override;
    static inline TooltipController* s_instance = nullptr;

    QQuickItem* target() const { return m_target.data(); }
    QString text() const { return m_text; }
    int delay() const { return m_delay; }

    Q_INVOKABLE void show(QQuickItem* target, const QString& text, int delay);
    Q_INVOKABLE void hide(QQuickItem* target);

signals:
    void changed();

private:
    QPointer<QQuickItem> m_target;
    QString m_text;
    int m_delay{350};
};

}
