#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

class UiWindow : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow NOTIFY windowChanged FINAL)
    Q_PROPERTY(bool anyModalOpen MEMBER m_anyModalOpen NOTIFY anyModalOpenChanged FINAL)
    Q_PROPERTY(bool isChatFocused MEMBER m_chatFocused NOTIFY isChatFocusedChanged FINAL)
    Q_PROPERTY(bool showing READ showing NOTIFY showingChanged FINAL)

public:
    using QObject::QObject;

    QQuickWindow* window() const { return m_window.data(); }
    void setWindow(QQuickWindow* window);
    bool showing() const { return m_showing; }

signals:
    void windowChanged();
    void anyModalOpenChanged();
    void isChatFocusedChanged();
    void showingChanged();
    void dismissMenusRequested();

private:
    void refresh();

    QPointer<QQuickWindow> m_window;
    bool m_anyModalOpen{false};
    bool m_chatFocused{false};
    bool m_showing{true};
};

}
