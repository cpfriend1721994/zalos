#pragma once

#include "drawn_item.h"
#include "text_block.h"

#include <QColor>
#include <QFont>

namespace Zalos::Core::Paint {

class TextPairItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZTextPair)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged FINAL)
    Q_PROPERTY(QString detail READ detail WRITE setDetail NOTIFY detailChanged FINAL)
    Q_PROPERTY(QColor titleColor READ titleColor WRITE setTitleColor NOTIFY titleColorChanged FINAL)
    Q_PROPERTY(QColor detailColor READ detailColor WRITE setDetailColor NOTIFY detailColorChanged FINAL)
    Q_PROPERTY(qreal spacing READ spacing WRITE setSpacing NOTIFY spacingChanged FINAL)
    Q_PROPERTY(int titlePx READ titlePx WRITE setTitlePx NOTIFY titlePxChanged FINAL)
    Q_PROPERTY(int detailPx READ detailPx WRITE setDetailPx NOTIFY detailPxChanged FINAL)
    Q_PROPERTY(int titleWeight READ titleWeight WRITE setTitleWeight NOTIFY titleWeightChanged FINAL)
    Q_PROPERTY(int detailWeight READ detailWeight WRITE setDetailWeight NOTIFY detailWeightChanged FINAL)
    Q_PROPERTY(int titleLines READ titleLines WRITE setTitleLines NOTIFY titleLinesChanged FINAL)
    Q_PROPERTY(int detailLines READ detailLines WRITE setDetailLines NOTIFY detailLinesChanged FINAL)

public:
    explicit TextPairItem(QQuickItem* parent = nullptr);
    ~TextPairItem() override = default;

    qreal detailTop() const { return m_detailTop; }

    QString title() const { return m_title; }
    void setTitle(const QString& value) { assign(m_title, value, &TextPairItem::titleChanged); }
    QString detail() const { return m_detail; }
    void setDetail(const QString& value) { assign(m_detail, value, &TextPairItem::detailChanged); }
    QColor titleColor() const { return m_titleColor; }
    void setTitleColor(const QColor& value) { assign(m_titleColor, value, &TextPairItem::titleColorChanged); }
    QColor detailColor() const { return m_detailColor; }
    void setDetailColor(const QColor& value) { assign(m_detailColor, value, &TextPairItem::detailColorChanged); }
    qreal spacing() const { return m_spacing; }
    void setSpacing(qreal value) { assign(m_spacing, value, &TextPairItem::spacingChanged); }
    int titlePx() const { return m_titlePx; }
    void setTitlePx(int value) { assign(m_titlePx, value, &TextPairItem::titlePxChanged); }
    int detailPx() const { return m_detailPx; }
    void setDetailPx(int value) { assign(m_detailPx, value, &TextPairItem::detailPxChanged); }
    int titleWeight() const { return m_titleWeight; }
    void setTitleWeight(int value) { assign(m_titleWeight, value, &TextPairItem::titleWeightChanged); }
    int detailWeight() const { return m_detailWeight; }
    void setDetailWeight(int value) { assign(m_detailWeight, value, &TextPairItem::detailWeightChanged); }
    int titleLines() const { return m_titleLines; }
    void setTitleLines(int value) { assign(m_titleLines, value, &TextPairItem::titleLinesChanged); }
    int detailLines() const { return m_detailLines; }
    void setDetailLines(int value) { assign(m_detailLines, value, &TextPairItem::detailLinesChanged); }

signals:
    void titleChanged();
    void detailChanged();
    void titleColorChanged();
    void detailColorChanged();
    void spacingChanged();
    void titlePxChanged();
    void detailPxChanged();
    void titleWeightChanged();
    void detailWeightChanged();
    void titleLinesChanged();
    void detailLinesChanged();

protected:
    void measure() override;
    Access access() const override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

private:
    TextBlock m_titleBlock;
    TextBlock m_detailBlock;
    qreal m_detailTop{0.0};
    QString m_title;
    QString m_detail;
    QColor m_titleColor;
    QColor m_detailColor;
    qreal m_spacing{2.0};
    int m_titlePx{0};
    int m_detailPx{0};
    int m_titleWeight{QFont::DemiBold};
    int m_detailWeight{QFont::Normal};
    int m_titleLines{1};
    int m_detailLines{1};
};

}
