#pragma once

#include "pressable_item.h"

namespace Zalos::Core::Paint {

class PaneSplitterItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(PaneSplitterItem)
    Q_PROPERTY(int chosen READ chosen WRITE setChosen NOTIFY chosenChanged FINAL)
    Q_PROPERTY(qreal paneWidth READ paneWidth NOTIFY paneWidthChanged FINAL)

public:
    explicit PaneSplitterItem(QQuickItem* parent = nullptr);
    ~PaneSplitterItem() override = default;

    int chosen() const { return m_chosen; }
    void setChosen(int chosen) { assign(m_chosen, chosen, &PaneSplitterItem::chosenChanged); }
    qreal paneWidth() const { return m_paneWidth; }

    static qreal automaticWidth(qreal windowWidth);
    static qreal boundedWidth(qreal wanted, qreal windowWidth);

signals:
    void chosenChanged();
    void paneWidthChanged();
    void resized(int width);

protected:
    void measure() override;
    void activate() override {}
    void stateChanged() override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    void setPaneWidth(qreal width);
    void grab(const QMouseEvent* event);

    QMetaObject::Connection m_windowWatch;
    int m_chosen{0};
    qreal m_paneWidth{0.0};
    qreal m_grabOffset{0.0};
    bool m_moved{false};
};

}
