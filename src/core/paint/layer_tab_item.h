#pragma once

#include "pressable_item.h"

#include <QFont>
#include <QRectF>
#include <QString>

namespace Zalos::Core::Paint {

class LayerTabItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(LayerTab)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged FINAL)
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY selectedChanged FINAL)
    Q_PROPERTY(int badgeCount READ badgeCount WRITE setBadgeCount NOTIFY badgeCountChanged FINAL)
    Q_PROPERTY(bool divided READ divided WRITE setDivided NOTIFY dividedChanged FINAL)
    Q_PROPERTY(int fontPx READ fontPx WRITE setFontPx NOTIFY fontPxChanged FINAL)

public:
    struct Parts {
        QRectF title;
        QRectF badge;
        QRectF underline;
        QRectF divider;
    };

    explicit LayerTabItem(QQuickItem* parent = nullptr);
    ~LayerTabItem() override = default;

    const Parts& layoutParts() const { return m_parts; }
    QString title() const { return m_title; }
    void setTitle(const QString& title) { assign(m_title, title, &LayerTabItem::titleChanged); }
    bool selected() const { return m_selected; }
    void setSelected(bool selected) { assign(m_selected, selected, &LayerTabItem::selectedChanged); }
    int badgeCount() const { return m_badgeCount; }
    void setBadgeCount(int count) { assign(m_badgeCount, count, &LayerTabItem::badgeCountChanged); }
    bool divided() const { return m_divided; }
    void setDivided(bool divided) { assign(m_divided, divided, &LayerTabItem::dividedChanged); }
    int fontPx() const { return m_fontPx; }
    void setFontPx(int px) { assign(m_fontPx, px, &LayerTabItem::fontPxChanged); }

signals:
    void titleChanged();
    void selectedChanged();
    void badgeCountChanged();
    void dividedChanged();
    void fontPxChanged();

protected:
    void measure() override;
    Access access() const override { return {QAccessible::PageTab, m_title}; }
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    QFont titleFont() const;

    Parts m_parts;
    QString m_title;
    int m_badgeCount{0};
    int m_fontPx{0};
    bool m_selected{false};
    bool m_divided{false};
};

}
