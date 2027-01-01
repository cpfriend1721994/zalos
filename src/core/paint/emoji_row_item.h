#pragma once

#include "drawn_item.h"

#include <QStringList>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Paint {

class EmojiRowItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(EmojiRowItem)
    Q_PROPERTY(bool isHeader READ isHeader WRITE setIsHeader NOTIFY isHeaderChanged FINAL)
    Q_PROPERTY(QString headerText READ headerText WRITE setHeaderText NOTIFY headerTextChanged FINAL)
    Q_PROPERTY(QStringList glyphs READ glyphs WRITE setGlyphs NOTIFY cellsChanged FINAL)
    Q_PROPERTY(QStringList codes READ codes WRITE setCodes NOTIFY cellsChanged FINAL)
    Q_PROPERTY(QStringList icons READ icons WRITE setIcons NOTIFY cellsChanged FINAL)
    Q_PROPERTY(QStringList inserts READ inserts WRITE setInserts NOTIFY cellsChanged FINAL)
    Q_PROPERTY(qreal cellSize READ cellSize WRITE setCellSize NOTIFY cellSizeChanged FINAL)
    Q_PROPERTY(int emojiPixelSize READ emojiPixelSize WRITE setEmojiPixelSize NOTIFY emojiPixelSizeChanged FINAL)
    Q_PROPERTY(int focusCol READ focusCol WRITE setFocusCol NOTIFY focusColChanged FINAL)
    Q_PROPERTY(int hoveredCol READ hoveredCol NOTIFY hoveredColChanged FINAL)
    Q_PROPERTY(QString hoveredCode READ hoveredCode NOTIFY hoveredColChanged FINAL)

public:
    explicit EmojiRowItem(QQuickItem* parent = nullptr);

    bool isHeader() const { return m_isHeader; }
    void setIsHeader(bool value) { assign(m_isHeader, value, &EmojiRowItem::isHeaderChanged); }
    QString headerText() const { return m_headerText; }
    void setHeaderText(const QString& value) { assign(m_headerText, value, &EmojiRowItem::headerTextChanged); }
    QStringList glyphs() const { return m_glyphs; }
    void setGlyphs(const QStringList& value) { assign(m_glyphs, value, &EmojiRowItem::cellsChanged); }
    QStringList codes() const { return m_codes; }
    void setCodes(const QStringList& value) { assign(m_codes, value, &EmojiRowItem::cellsChanged); }
    QStringList icons() const { return m_icons; }
    void setIcons(const QStringList& value) { assign(m_icons, value, &EmojiRowItem::cellsChanged); }
    QStringList inserts() const { return m_inserts; }
    void setInserts(const QStringList& value) { assign(m_inserts, value, &EmojiRowItem::cellsChanged); }
    qreal cellSize() const { return m_cellSize; }
    void setCellSize(qreal value) { assign(m_cellSize, value, &EmojiRowItem::cellSizeChanged); }
    int emojiPixelSize() const { return m_emojiPixelSize; }
    void setEmojiPixelSize(int value) { assign(m_emojiPixelSize, value, &EmojiRowItem::emojiPixelSizeChanged); }
    int focusCol() const { return m_focusCol; }
    void setFocusCol(int value);
    int hoveredCol() const { return m_hoveredCol; }
    QString hoveredCode() const {
        return (m_hoveredCol >= 0 && m_hoveredCol < m_codes.size()) ? m_codes.at(m_hoveredCol) : QString();
    }
    Q_INVOKABLE void clearHover();

signals:
    void isHeaderChanged();
    void headerTextChanged();
    void cellsChanged();
    void cellSizeChanged();
    void emojiPixelSizeChanged();
    void focusColChanged();
    void hoveredColChanged();
    void picked(const QString& insertText);

protected:
    void repaint() override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override;

private:
    int cellCount() const;
    int colAt(const QPointF& pos) const;
    void setHoveredCol(int col);
    void repaintMarks();
    void paintHeader(QSGNode* parent) const;
    void paintMarks(QSGNode* parent) const;
    void paintCells(QSGNode* parent) const;

    bool m_isHeader{false};
    QString m_headerText;
    QStringList m_glyphs;
    QStringList m_codes;
    QStringList m_icons;
    QStringList m_inserts;
    qreal m_cellSize{40.0};
    int m_emojiPixelSize{22};
    int m_focusCol{-1};
    int m_hoveredCol{-1};
    int m_pressedCol{-1};
    bool m_dirty{true};
    bool m_marksDirty{true};
};

}
