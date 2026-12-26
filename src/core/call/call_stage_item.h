#pragma once

#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Call {

class CallStageItem : public QQuickItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(CallStageItem)
    Q_PROPERTY(bool minimized READ minimized WRITE setMinimized NOTIFY minimizedChanged FINAL)
    Q_PROPERTY(qreal controlBarHeight READ controlBarHeight WRITE setControlBarHeight NOTIFY controlBarHeightChanged FINAL)
    Q_PROPERTY(qreal barInset READ barInset NOTIFY barInsetChanged FINAL)

public:
    explicit CallStageItem(QQuickItem* parent = nullptr);

    bool minimized() const { return m_minimized; }
    void setMinimized(bool minimized);
    qreal controlBarHeight() const { return m_controlBarHeight; }
    void setControlBarHeight(qreal height);
    qreal barInset() const { return m_minimized ? 0 : m_controlBarHeight; }

signals:
    void minimizedChanged();
    void controlBarHeightChanged();
    void barInsetChanged();

private:
    bool m_minimized{false};
    qreal m_controlBarHeight{0};
};

}
