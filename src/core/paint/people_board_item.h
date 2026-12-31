#pragma once

#include "platform/people_board.h"
#include "pressable_item.h"

#include <QList>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>

namespace Zalos::Core::Paint {

using Platform::BoardPerson;
using Platform::BoardSection;
using Platform::PeopleBoard;

class AvatarItem;

class PersonCellItem : public PressableItem {
    Q_OBJECT
    QML_ANONYMOUS

public:
    explicit PersonCellItem(QQuickItem* parent = nullptr);

    const BoardPerson& person() const { return m_person; }
    void show(const BoardPerson& person, const QString& dismissTip);
    void showMore(int count, const QString& tip);
    int more() const { return m_more; }

    static QSizeF cellSize(bool withDetail);

signals:
    void dismissed();

protected:
    void measure() override;
    Access access() const override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    QRectF dismissArea() const;

    BoardPerson m_person;
    QString m_dismissTip;
    AvatarItem* m_avatar;
    int m_more{0};
    bool m_dismissPressed{false};
};

class PeopleBoardItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(PeopleBoardItem)
    Q_PROPERTY(Zalos::Core::Platform::PeopleBoard board READ board WRITE setBoard NOTIFY boardChanged FINAL)
    Q_PROPERTY(qreal inset READ inset WRITE setInset NOTIFY insetChanged FINAL)

public:
    explicit PeopleBoardItem(QQuickItem* parent = nullptr);

    PeopleBoard board() const { return m_board; }
    void setBoard(const PeopleBoard& board) { assign(m_board, board, &PeopleBoardItem::boardChanged); }
    qreal inset() const { return m_inset; }
    void setInset(qreal inset) { assign(m_inset, inset, &PeopleBoardItem::insetChanged); }

    QList<PersonCellItem*> cellsForTesting(const QString& section) const;

signals:
    void boardChanged();
    void insetChanged();
    void opened(const QString& section, const QString& uid);
    void dismissed(const QString& section, const QString& uid);
    void moreRequested(const QString& section);

protected:
    void measure() override;
    void keyPressEvent(QKeyEvent* event) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

private:
    struct Heading {
        QString title;
        QString hint;
        QPointF position;
    };

    PersonCellItem* cell(qsizetype index);
    qreal placeSection(const BoardSection& section, qreal top, qsizetype& used);
    bool moveFocus(int key);
    void reveal(const QQuickItem* item);

    PeopleBoard m_board;
    QList<Heading> m_headings;
    QList<PersonCellItem*> m_cells;
    qreal m_inset{0.0};
};

}
