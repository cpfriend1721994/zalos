#pragma once

#include "pressable_item.h"

#include <QBasicTimer>
#include <QColor>
#include <QFont>
#include <QPointF>
#include <QRectF>
#include <QString>

namespace Zalos::Core::Paint {

class IconItem;

class TileRowItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(TileRowItem)
    Q_PROPERTY(bool card READ card WRITE setCard NOTIFY cardChanged FINAL)
    Q_PROPERTY(bool compact READ compact WRITE setCompact NOTIFY compactChanged FINAL)
    Q_PROPERTY(QString itemType READ itemType WRITE setItemType NOTIFY itemTypeChanged FINAL)
    Q_PROPERTY(QString icon READ icon WRITE setIcon NOTIFY iconChanged FINAL)
    Q_PROPERTY(QString fileExt READ fileExt WRITE setFileExt NOTIFY fileExtChanged FINAL)
    Q_PROPERTY(QString overline READ overline WRITE setOverline NOTIFY overlineChanged FINAL)
    Q_PROPERTY(QString headline READ headline WRITE setHeadline NOTIFY headlineChanged FINAL)
    Q_PROPERTY(QString detail READ detail WRITE setDetail NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString timeText READ timeText WRITE setTimeText NOTIFY timeTextChanged FINAL)
    Q_PROPERTY(bool seen READ seen WRITE setSeen NOTIFY seenChanged FINAL)
    Q_PROPERTY(bool picked READ picked WRITE setPicked NOTIFY pickedChanged FINAL)
    Q_PROPERTY(bool highlighted READ highlighted WRITE setHighlighted NOTIFY highlightedChanged FINAL)
    Q_PROPERTY(bool pictureShown READ pictureShown WRITE setPictureShown NOTIFY pictureShownChanged FINAL)

public:
    struct Parts {
        QRectF tile;
        QRectF overline;
        QRectF headline;
        QRectF detail;
        QRectF time;
        QRectF dot;
    };

    explicit TileRowItem(QQuickItem* parent = nullptr);
    ~TileRowItem() override = default;

    const Parts& layoutParts() const { return m_parts; }
    QString tileIcon() const;
    QString tileText() const;

    bool card() const { return m_card; }
    void setCard(bool card);
    bool compact() const { return m_compact; }
    void setCompact(bool compact) { assign(m_compact, compact, &TileRowItem::compactChanged); }
    QString itemType() const { return m_itemType; }
    void setItemType(const QString& type) { assign(m_itemType, type, &TileRowItem::itemTypeChanged); }
    QString icon() const { return m_icon; }
    void setIcon(const QString& name) { assignPaint(m_icon, name, &TileRowItem::iconChanged); }
    QString fileExt() const { return m_fileExt; }
    void setFileExt(const QString& ext) { assignPaint(m_fileExt, ext, &TileRowItem::fileExtChanged); }
    QColor fileColor() const;
    QString overline() const { return m_overline; }
    void setOverline(const QString& text) { assignPaint(m_overline, text, &TileRowItem::overlineChanged); }
    QString headline() const { return m_headline; }
    void setHeadline(const QString& text) { assignPaint(m_headline, text, &TileRowItem::headlineChanged); }
    QString detail() const { return m_detail; }
    void setDetail(const QString& text) { assign(m_detail, text, &TileRowItem::detailChanged); }
    QString timeText() const { return m_timeText; }
    void setTimeText(const QString& text) { assign(m_timeText, text, &TileRowItem::timeTextChanged); }
    bool seen() const { return m_seen; }
    void setSeen(bool seen) { assign(m_seen, seen, &TileRowItem::seenChanged); }
    bool picked() const { return m_picked; }
    void setPicked(bool picked) { assignPaint(m_picked, picked, &TileRowItem::pickedChanged); }
    bool highlighted() const { return m_highlighted; }
    void setHighlighted(bool highlighted) { assignPaint(m_highlighted, highlighted, &TileRowItem::highlightedChanged); }
    bool pictureShown() const { return m_pictureShown; }
    void setPictureShown(bool shown) { assignPaint(m_pictureShown, shown, &TileRowItem::pictureShownChanged); }

signals:
    void cardChanged();
    void compactChanged();
    void itemTypeChanged();
    void iconChanged();
    void fileExtChanged();
    void overlineChanged();
    void headlineChanged();
    void detailChanged();
    void timeTextChanged();
    void seenChanged();
    void pickedChanged();
    void highlightedChanged();
    void pictureShownChanged();
    void pickRequested();
    void menuRequested(qreal x, qreal y);

protected:
    void measure() override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void timerEvent(QTimerEvent* event) override;

private:
    bool isFile() const { return m_itemType == QLatin1String("file"); }
    bool isBank() const { return m_itemType == QLatin1String("bank"); }
    QFont headlineFont() const;
    Parts compactParts() const;
    void placePlayMark();
    void paintTile(QSGNode* parent, qreal dpr) const;

    Parts m_parts;
    QBasicTimer m_holdTimer;
    QPointF m_pointer;
    IconItem* m_playMark{nullptr};
    IconItem* m_playArrow{nullptr};
    QString m_itemType;
    QString m_icon;
    QString m_fileExt;
    QString m_overline;
    QString m_headline;
    QString m_detail;
    QString m_timeText;
    bool m_card{false};
    bool m_compact{false};
    bool m_seen{true};
    bool m_picked{false};
    bool m_highlighted{false};
    bool m_pictureShown{false};
    bool m_held{false};
};

}
