#pragma once

#include "pressable_item.h"
#include "text_block.h"

#include <QString>

namespace Zalos::Core::Platform {

class ToggleItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ToggleItem)
    Q_PROPERTY(Kind kind READ kind WRITE setKind NOTIFY kindChanged FINAL)
    Q_PROPERTY(bool checked READ checked WRITE setChecked NOTIFY checkedChanged FINAL)
    Q_PROPERTY(bool round READ round WRITE setRound NOTIFY roundChanged FINAL)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)

public:
    enum Kind { Switch, CheckBox, Radio };
    Q_ENUM(Kind)

    struct CheckLook {
        bool checked{false};
        bool enabled{true};
        bool hovered{false};
        bool focused{false};
        bool round{false};
    };

    explicit ToggleItem(QQuickItem* parent = nullptr);
    ~ToggleItem() override = default;

    static void paintCheck(QSGNode* parent, QQuickWindow* window, const QRectF& box, const CheckLook& look, qreal dpr);

    Kind kind() const { return m_kind; }
    void setKind(Kind kind);
    bool checked() const { return m_checked; }
    void setChecked(bool checked);
    bool round() const { return m_round; }
    void setRound(bool round) { assign(m_round, round, &ToggleItem::roundChanged); }
    QString text() const { return m_text; }
    void setText(const QString& text) { assign(m_text, text, &ToggleItem::textChanged); }

signals:
    void kindChanged();
    void checkedChanged();
    void roundChanged();
    void textChanged();
    void toggled(bool checked);

protected:
    void activate() override;
    void measure() override;
    bool animating() const override { return m_track.running() || m_knob.running(); }
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    void paintSwitch(QSGNode* parent, qreal dpr) const;
    void paintRadio(QSGNode* parent, qreal dpr) const;

    TextBlock m_label;
    QString m_text;
    Tween m_track;
    Tween m_knob{Tween::Curve::OutCubic};
    Kind m_kind{Switch};
    bool m_checked{false};
    bool m_round{false};
};

}
