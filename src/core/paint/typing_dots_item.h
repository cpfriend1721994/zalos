#pragma once

#include "drawn_item.h"

#include <QBasicTimer>
#include <QElapsedTimer>

namespace Zalos::Core::Paint {

class TypingDotsItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(TypingDotsItem)
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged FINAL)

public:
    explicit TypingDotsItem(QQuickItem* parent = nullptr);
    ~TypingDotsItem() override = default;

    bool running() const { return m_running; }
    void setRunning(bool running);
    bool stepping() const { return m_stepTimer.isActive(); }
    static qreal lift(int index, qint64 elapsedMs);

signals:
    void runningChanged();

protected:
    void measure() override;
    void timerEvent(QTimerEvent* event) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

private:
    void syncTimer();

    QBasicTimer m_stepTimer;
    QElapsedTimer m_clock;
    bool m_running{false};
    bool m_dotsDirty{true};
};

}
