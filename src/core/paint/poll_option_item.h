#pragma once

#include "pressable_item.h"

#include <QList>
#include <QString>
#include <QVariantList>

namespace Zalos::Core::Paint {

class AvatarItem;

class PollOptionItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZPollOptionRow)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)
    Q_PROPERTY(Mark mark READ mark WRITE setMark NOTIFY markChanged FINAL)
    Q_PROPERTY(bool checked READ checked WRITE setChecked NOTIFY checkedChanged FINAL)
    Q_PROPERTY(bool compact READ compact WRITE setCompact NOTIFY compactChanged FINAL)
    Q_PROPERTY(bool added READ added WRITE setAdded NOTIFY addedChanged FINAL)
    Q_PROPERTY(bool showResult READ showResult WRITE setShowResult NOTIFY showResultChanged FINAL)
    Q_PROPERTY(bool anonymous READ anonymous WRITE setAnonymous NOTIFY anonymousChanged FINAL)
    Q_PROPERTY(qreal weight READ weight WRITE setWeight NOTIFY weightChanged FINAL)
    Q_PROPERTY(int votes READ votes WRITE setVotes NOTIFY votesChanged FINAL)
    Q_PROPERTY(int percent READ percent WRITE setPercent NOTIFY percentChanged FINAL)
    Q_PROPERTY(QVariantList faces READ faces WRITE setFaces NOTIFY facesChanged FINAL)
    Q_PROPERTY(qreal trailingWidth READ trailingWidth WRITE setTrailingWidth NOTIFY trailingWidthChanged FINAL)

public:
    enum Mark { Tick, CheckBox, Radio };
    Q_ENUM(Mark)

    struct Parts {
        QRectF mark;
        QRectF text;
        QRectF faces;
        QRectF result;
    };

    explicit PollOptionItem(QQuickItem* parent = nullptr);
    ~PollOptionItem() override = default;

    const Parts& layoutParts() const { return m_parts; }
    QString resultText() const;
    bool contains(const QPointF& point) const override;

    QString text() const { return m_text; }
    void setText(const QString& text) { assign(m_text, text, &PollOptionItem::textChanged); }
    Mark mark() const { return m_mark; }
    void setMark(Mark mark);
    bool checked() const { return m_checked; }
    void setChecked(bool checked) { assign(m_checked, checked, &PollOptionItem::checkedChanged); }
    bool compact() const { return m_compact; }
    void setCompact(bool compact) { assign(m_compact, compact, &PollOptionItem::compactChanged); }
    bool added() const { return m_added; }
    void setAdded(bool added) { assign(m_added, added, &PollOptionItem::addedChanged); }
    bool showResult() const { return m_showResult; }
    void setShowResult(bool show) { assign(m_showResult, show, &PollOptionItem::showResultChanged); }
    bool anonymous() const { return m_anonymous; }
    void setAnonymous(bool anonymous) { assign(m_anonymous, anonymous, &PollOptionItem::anonymousChanged); }
    qreal weight() const { return m_weight; }
    void setWeight(qreal weight) { assign(m_weight, weight, &PollOptionItem::weightChanged); }
    int votes() const { return m_votes; }
    void setVotes(int votes) { assign(m_votes, votes, &PollOptionItem::votesChanged); }
    int percent() const { return m_percent; }
    void setPercent(int percent) { assign(m_percent, percent, &PollOptionItem::percentChanged); }
    QVariantList faces() const { return m_faces; }
    void setFaces(const QVariantList& faces) { assign(m_faces, faces, &PollOptionItem::facesChanged); }
    qreal trailingWidth() const { return m_trailingWidth; }
    void setTrailingWidth(qreal width) { assign(m_trailingWidth, width, &PollOptionItem::trailingWidthChanged); }

signals:
    void textChanged();
    void markChanged();
    void checkedChanged();
    void compactChanged();
    void addedChanged();
    void showResultChanged();
    void anonymousChanged();
    void weightChanged();
    void votesChanged();
    void percentChanged();
    void facesChanged();
    void trailingWidthChanged();

protected:
    void measure() override;
    Access access() const override {
        return {m_mark == Radio ? QAccessible::RadioButton : QAccessible::CheckBox, m_text, true, m_checked};
    }
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    qsizetype shownFaces() const { return m_showResult && !m_anonymous ? m_faces.size() : 0; }
    void placeFaces();

    QList<AvatarItem*> m_avatars;
    Parts m_parts;
    QString m_text;
    QVariantList m_faces;
    qreal m_weight{0.0};
    qreal m_trailingWidth{0.0};
    int m_votes{0};
    int m_percent{-1};
    Mark m_mark{Tick};
    bool m_checked{false};
    bool m_compact{false};
    bool m_added{false};
    bool m_showResult{false};
    bool m_anonymous{false};
};

}
