#pragma once

#include <QBasicTimer>
#include <QColor>
#include <QElapsedTimer>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

class MenuRowItem : public QQuickItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(MenuRowItem)
    Q_PROPERTY(QString icon READ icon WRITE setIcon NOTIFY iconChanged FINAL)
    Q_PROPERTY(QString label READ label WRITE setLabel NOTIFY labelChanged FINAL)
    Q_PROPERTY(QString shortcut READ shortcut WRITE setShortcut NOTIFY shortcutChanged FINAL)
    Q_PROPERTY(QColor dotColor READ dotColor WRITE setDotColor NOTIFY dotColorChanged FINAL)
    Q_PROPERTY(bool danger READ danger WRITE setDanger NOTIFY dangerChanged FINAL)
    Q_PROPERTY(bool showDot READ showDot WRITE setShowDot NOTIFY showDotChanged FINAL)
    Q_PROPERTY(bool checkable READ checkable WRITE setCheckable NOTIFY checkableChanged FINAL)
    Q_PROPERTY(bool checked READ checked WRITE setChecked NOTIFY checkedChanged FINAL)
    Q_PROPERTY(bool hasSubmenu READ hasSubmenu WRITE setHasSubmenu NOTIFY hasSubmenuChanged FINAL)

public:
    struct Parts {
        QRectF dot;
        QRectF icon;
        QRectF label;
        QRectF shortcut;
        QRectF check;
        QRectF arrow;
    };

    explicit MenuRowItem(QQuickItem* parent = nullptr);
    ~MenuRowItem() override = default;

    Parts layoutParts() const;
    bool hovered() const { return m_hovered; }

    QString icon() const { return m_icon; }
    void setIcon(const QString& icon) { assign(m_icon, icon, &MenuRowItem::iconChanged); }
    QString label() const { return m_label; }
    void setLabel(const QString& label) { assign(m_label, label, &MenuRowItem::labelChanged); }
    QString shortcut() const { return m_shortcut; }
    void setShortcut(const QString& shortcut) { assign(m_shortcut, shortcut, &MenuRowItem::shortcutChanged); }
    QColor dotColor() const { return m_dotColor; }
    void setDotColor(const QColor& color) { assign(m_dotColor, color, &MenuRowItem::dotColorChanged); }
    bool danger() const { return m_danger; }
    void setDanger(bool danger) { assign(m_danger, danger, &MenuRowItem::dangerChanged); }
    bool showDot() const { return m_showDot; }
    void setShowDot(bool show) { assign(m_showDot, show, &MenuRowItem::showDotChanged); }
    bool checkable() const { return m_checkable; }
    void setCheckable(bool checkable) { assign(m_checkable, checkable, &MenuRowItem::checkableChanged); }
    bool checked() const { return m_checked; }
    void setChecked(bool checked) { assign(m_checked, checked, &MenuRowItem::checkedChanged); }
    bool hasSubmenu() const { return m_hasSubmenu; }
    void setHasSubmenu(bool hasSubmenu) { assign(m_hasSubmenu, hasSubmenu, &MenuRowItem::hasSubmenuChanged); }

signals:
    void iconChanged();
    void labelChanged();
    void shortcutChanged();
    void dotColorChanged();
    void dangerChanged();
    void showDotChanged();
    void checkableChanged();
    void checkedChanged();
    void hasSubmenuChanged();
    void triggered();

protected:
    void componentComplete() override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    void timerEvent(QTimerEvent* event) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    template <typename T>
    void assign(T& field, const T& value, void (MenuRowItem::*changed)()) {
        if (field == value) return;
        field = value;
        refresh();
        emit (this->*changed)();
    }

    void refresh();
    void setHovered(bool hovered, bool animated);
    qreal hoverOpacity() const;

    QString m_icon;
    QString m_label;
    QString m_shortcut;
    QColor m_dotColor{Qt::transparent};
    QMetaObject::Connection m_windowWidth;
    QBasicTimer m_fadeTimer;
    QElapsedTimer m_fadeClock;
    qreal m_fadeFrom{0.0};
    bool m_danger{false};
    bool m_showDot{false};
    bool m_checkable{false};
    bool m_checked{false};
    bool m_hasSubmenu{false};
    bool m_hovered{false};
    bool m_pressed{false};
    bool m_contentDirty{true};
};

}
