#pragma once

#include "pressable_item.h"

#include <QBasicTimer>
#include <QString>

namespace Zalos::Core::Paint {

class IconButtonItem;
class TypingDotsItem;

class ReactionPillItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ChatReactionPill)
    Q_PROPERTY(QString reaction READ reaction WRITE setReaction NOTIFY reactionChanged FINAL)
    Q_PROPERTY(bool detailsOpen READ detailsOpen WRITE setDetailsOpen NOTIFY detailsOpenChanged FINAL)

public:
    explicit ReactionPillItem(QQuickItem* parent = nullptr);
    ~ReactionPillItem() override = default;

    QString reaction() const { return m_reaction; }
    void setReaction(const QString& reaction) { assign(m_reaction, reaction, &ReactionPillItem::reactionChanged); }
    bool detailsOpen() const { return m_detailsOpen; }
    void setDetailsOpen(bool open);

signals:
    void reactionChanged();
    void detailsOpenChanged();
    void detailsRequested();

protected:
    void activate() override { emit detailsRequested(); }
    void componentComplete() override;
    void measure() override;
    void stateChanged() override;
    void frame() override;
    bool animating() const override { return m_pop.running(); }
    void timerEvent(QTimerEvent* event) override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    QString m_reaction;
    QBasicTimer m_dwell;
    Tween m_pop{Tween::Curve::OutBack, 1.0};
    bool m_detailsOpen{false};
};

class UnreadBarItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ChatUnreadBar)

public:
    explicit UnreadBarItem(QQuickItem* parent = nullptr);
    ~UnreadBarItem() override = default;

protected:
    void measure() override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
};

class TypingPillItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ChatTypingPill)
    Q_PROPERTY(bool typing READ typing WRITE setTyping NOTIFY typingChanged FINAL)
    Q_PROPERTY(bool animated READ animated WRITE setAnimated NOTIFY animatedChanged FINAL)
    Q_PROPERTY(QString status READ status WRITE setStatus NOTIFY statusChanged FINAL)

public:
    explicit TypingPillItem(QQuickItem* parent = nullptr);
    ~TypingPillItem() override = default;

    bool typing() const { return m_typing; }
    void setTyping(bool typing);
    bool animated() const { return m_animated; }
    void setAnimated(bool animated);
    QString status() const { return m_status; }
    void setStatus(const QString& status) { assign(m_status, status, &TypingPillItem::statusChanged); }

signals:
    void typingChanged();
    void animatedChanged();
    void statusChanged();

protected:
    void measure() override;
    void frame() override { applyFade(); }
    bool animating() const override { return m_fade.running(); }
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    QString label() const;
    void applyFade();

    TypingDotsItem* m_dots{nullptr};
    QString m_status;
    Tween m_fade;
    bool m_typing{false};
    bool m_animated{true};
};

class ReplyBarItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ChatReplyBar)
    Q_PROPERTY(QString senderName READ senderName WRITE setSenderName NOTIFY senderNameChanged FINAL)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)

public:
    explicit ReplyBarItem(QQuickItem* parent = nullptr);
    ~ReplyBarItem() override = default;

    QString senderName() const { return m_senderName; }
    void setSenderName(const QString& name) { assign(m_senderName, name, &ReplyBarItem::senderNameChanged); }
    QString text() const { return m_text; }
    void setText(const QString& text) { assign(m_text, text, &ReplyBarItem::textChanged); }

signals:
    void senderNameChanged();
    void textChanged();
    void jumpRequested();
    void cancelRequested();

protected:
    void activate() override { emit jumpRequested(); }
    void measure() override;
    void stateChanged() override {}
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    IconButtonItem* m_close{nullptr};
    QString m_senderName;
    QString m_text;
};

}
