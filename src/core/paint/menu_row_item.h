#pragma once

#include "platform/menu_entry.h"
#include "pressable_item.h"

#include <QColor>
#include <QFont>
#include <QString>

namespace Zalos::Core::Paint {

using Platform::MenuEntry;

class MenuRowItem : public PressableItem {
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
    Q_PROPERTY(bool keepsMenuOpen READ keepsMenuOpen WRITE setKeepsMenuOpen NOTIFY keepsMenuOpenChanged FINAL)
    Q_PROPERTY(bool hasSubmenu READ hasSubmenu WRITE setHasSubmenu NOTIFY hasSubmenuChanged FINAL)
    Q_PROPERTY(bool strong READ strong WRITE setStrong NOTIFY strongChanged FINAL)
    Q_PROPERTY(Zalos::Core::Platform::MenuEntry entry READ entry WRITE setEntry NOTIFY entryChanged FINAL)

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
    bool keepsMenuOpen() const { return m_keepsMenuOpen; }
    void setKeepsMenuOpen(bool keep) { assign(m_keepsMenuOpen, keep, &MenuRowItem::keepsMenuOpenChanged); }
    bool hasSubmenu() const { return m_hasSubmenu; }
    void setHasSubmenu(bool hasSubmenu) { assign(m_hasSubmenu, hasSubmenu, &MenuRowItem::hasSubmenuChanged); }
    bool strong() const { return m_strong; }
    void setStrong(bool strong) { assign(m_strong, strong, &MenuRowItem::strongChanged); }

    MenuEntry entry() const { return m_entry; }
    void setEntry(const MenuEntry& entry);

    Q_INVOKABLE void trigger();

signals:
    void iconChanged();
    void labelChanged();
    void shortcutChanged();
    void dotColorChanged();
    void dangerChanged();
    void showDotChanged();
    void checkableChanged();
    void checkedChanged();
    void keepsMenuOpenChanged();
    void hasSubmenuChanged();
    void strongChanged();
    void entryChanged();
    void triggered();

protected:
    void activate() override { trigger(); }
    void measure() override;
    Access access() const override;
    void stateChanged() override { updateOverlay(hoverProgress() > 0.0); }
    void frame() override { updateOverlay(hoverProgress() > 0.0); }
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void patchBack(QSGNode* back) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    bool isAction() const { return m_entry.kind == MenuEntry::Kind::Action; }
    QFont labelFont() const;
    QFont captionFont() const;

    MenuEntry m_entry;
    QString m_icon;
    QString m_label;
    QString m_shortcut;
    QColor m_dotColor{Qt::transparent};
    QMetaObject::Connection m_windowWidth;
    bool m_danger{false};
    bool m_showDot{false};
    bool m_checkable{false};
    bool m_checked{false};
    bool m_keepsMenuOpen{false};
    bool m_hasSubmenu{false};
    bool m_strong{false};
};

}
