#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QRect>
#include <QTimer>

namespace Zalos::Core::Platform {

class WindowStateKeeper : public QObject {
    Q_OBJECT
    Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow NOTIFY windowChanged FINAL)

public:
    struct ScreenArea {
        QRect full;
        QRect available;
    };
    struct SavedState {
        QRect rect;
        bool hasPosition{false};
        bool maximized{false};
    };

    explicit WindowStateKeeper(QObject* parent = nullptr);

    QQuickWindow* window() const { return m_window.data(); }
    void setWindow(QQuickWindow* window);

    static SavedState fitToScreens(const SavedState& saved, const QList<ScreenArea>& screens);
    static QWindow::Visibility activationTarget(QWindow::Visibility current, QWindow::Visibility hiddenFrom,
                                                QWindow::Visibility lastShown);
    static QWindow::Visibility screenshotTarget(QWindow::Visibility current, QWindow::Visibility remembered,
                                                QWindow::Visibility lastShown);
    static SavedState load();
    static void save(const QRect& rect, QWindow::Visibility visibility);

    Q_INVOKABLE void restore(bool startHidden);
    Q_INVOKABLE void record();
    Q_INVOKABLE void growHeight(qreal needed);
    Q_INVOKABLE void hideToTray();
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void showAndActivate();
    Q_INVOKABLE void hideForScreenshot();
    Q_INVOKABLE void restoreAfterScreenshot();

signals:
    void windowChanged();
    void hiddenToTray();

private:
    QWindow::Visibility current() const;
    void rememberShown();
    void present(QWindow::Visibility target);
    void activate(QWindow::Visibility target);

    QPointer<QQuickWindow> m_window;
    QTimer m_saveTimer;
    QWindow::Visibility m_lastShown{QWindow::Windowed};
    QWindow::Visibility m_hiddenFrom{QWindow::AutomaticVisibility};
    QWindow::Visibility m_beforeScreenshot{QWindow::AutomaticVisibility};
};

}
