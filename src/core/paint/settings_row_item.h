#pragma once

#include "pressable_item.h"
#include "text_block.h"

#include <QPointF>
#include <QRectF>
#include <QString>

namespace Zalos::Core::Paint {

class SettingsRowItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(SettingsRowItem)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged FINAL)
    Q_PROPERTY(QString subtitle READ subtitle WRITE setSubtitle NOTIFY subtitleChanged FINAL)
    Q_PROPERTY(QString iconName READ iconName WRITE setIconName NOTIFY iconNameChanged FINAL)
    Q_PROPERTY(bool singleLine READ singleLine WRITE setSingleLine NOTIFY singleLineChanged FINAL)
    Q_PROPERTY(bool grouped READ grouped WRITE setGrouped NOTIFY groupedChanged FINAL)
    Q_PROPERTY(qreal trailingWidth READ trailingWidth WRITE setTrailingWidth NOTIFY trailingWidthChanged FINAL)
    Q_PROPERTY(qreal trailingHeight READ trailingHeight WRITE setTrailingHeight NOTIFY trailingHeightChanged FINAL)
    Q_PROPERTY(qreal trailingX READ trailingX NOTIFY trailingXChanged FINAL)
    Q_PROPERTY(qreal trailingY READ trailingY NOTIFY trailingYChanged FINAL)

public:
    explicit SettingsRowItem(QQuickItem* parent = nullptr);
    ~SettingsRowItem() override = default;

    QString title() const { return m_title; }
    void setTitle(const QString& title) { assign(m_title, title, &SettingsRowItem::titleChanged); }
    QString subtitle() const { return m_subtitle; }
    void setSubtitle(const QString& subtitle) { assign(m_subtitle, subtitle, &SettingsRowItem::subtitleChanged); }
    QString iconName() const { return m_iconName; }
    void setIconName(const QString& name) { assign(m_iconName, name, &SettingsRowItem::iconNameChanged); }
    bool singleLine() const { return m_singleLine; }
    void setSingleLine(bool single) { assign(m_singleLine, single, &SettingsRowItem::singleLineChanged); }
    bool grouped() const { return m_grouped; }
    void setGrouped(bool grouped) { assign(m_grouped, grouped, &SettingsRowItem::groupedChanged); }
    qreal trailingWidth() const { return m_trailingWidth; }
    void setTrailingWidth(qreal width) { assign(m_trailingWidth, width, &SettingsRowItem::trailingWidthChanged); }
    qreal trailingHeight() const { return m_trailingHeight; }
    void setTrailingHeight(qreal height) { assign(m_trailingHeight, height, &SettingsRowItem::trailingHeightChanged); }
    qreal trailingX() const { return m_trailing.x(); }
    qreal trailingY() const { return m_trailing.y(); }

signals:
    void titleChanged();
    void subtitleChanged();
    void iconNameChanged();
    void singleLineChanged();
    void groupedChanged();
    void trailingWidthChanged();
    void trailingHeightChanged();
    void trailingXChanged();
    void trailingYChanged();

protected:
    void measure() override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

private:
    QRectF badgeRect() const;
    qreal textLeft() const;
    qreal textHeight() const;
    void placeTrailing(const QPointF& position);

    TextBlock m_heading;
    TextBlock m_details;
    QString m_title;
    QString m_subtitle;
    QString m_iconName;
    QRectF m_head;
    QPointF m_trailing;
    qreal m_trailingWidth{0.0};
    qreal m_trailingHeight{0.0};
    bool m_singleLine{false};
    bool m_grouped{false};
};

}
