#pragma once

#include "pressable_item.h"
#include "text_block.h"

#include <QString>

namespace Zalos::Core::Platform {

class SettingsRowItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(SettingsRowItem)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged FINAL)
    Q_PROPERTY(QString subtitle READ subtitle WRITE setSubtitle NOTIFY subtitleChanged FINAL)
    Q_PROPERTY(bool singleLine READ singleLine WRITE setSingleLine NOTIFY singleLineChanged FINAL)
    Q_PROPERTY(bool grouped READ grouped WRITE setGrouped NOTIFY groupedChanged FINAL)
    Q_PROPERTY(qreal trailingWidth READ trailingWidth WRITE setTrailingWidth NOTIFY trailingWidthChanged FINAL)

public:
    explicit SettingsRowItem(QQuickItem* parent = nullptr);
    ~SettingsRowItem() override = default;

    QString title() const { return m_title; }
    void setTitle(const QString& title) { assign(m_title, title, &SettingsRowItem::titleChanged); }
    QString subtitle() const { return m_subtitle; }
    void setSubtitle(const QString& subtitle) { assign(m_subtitle, subtitle, &SettingsRowItem::subtitleChanged); }
    bool singleLine() const { return m_singleLine; }
    void setSingleLine(bool single) { assign(m_singleLine, single, &SettingsRowItem::singleLineChanged); }
    bool grouped() const { return m_grouped; }
    void setGrouped(bool grouped) { assign(m_grouped, grouped, &SettingsRowItem::groupedChanged); }
    qreal trailingWidth() const { return m_trailingWidth; }
    void setTrailingWidth(qreal width) { assign(m_trailingWidth, width, &SettingsRowItem::trailingWidthChanged); }

signals:
    void titleChanged();
    void subtitleChanged();
    void singleLineChanged();
    void groupedChanged();
    void trailingWidthChanged();

protected:
    void measure() override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

private:
    qreal textHeight() const;

    TextBlock m_heading;
    TextBlock m_details;
    QString m_title;
    QString m_subtitle;
    qreal m_trailingWidth{0.0};
    bool m_singleLine{false};
    bool m_grouped{false};
};

}
