#pragma once

#include <QtQml/qqmlregistration.h>

#include "mention_tracker.h"

#include <QColor>
#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <QQuickTextDocument>
#include <QSyntaxHighlighter>
#include <QTextDocument>

namespace Zalos::Core::Models {

class RichComposer : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QVariantMap active READ active NOTIFY activeChanged FINAL)

public:
    static const QStringList& colorStyles();
    static bool isKnownStyle(const QString& st);

    explicit RichComposer(QObject* parent = nullptr);
    ~RichComposer() override;

    QVariantMap active() const { return m_active; }

    Q_INVOKABLE void attach(QQuickTextDocument* document, QObject* textEditItem = nullptr);
    void attachDocument(QTextDocument* document);

    Q_INVOKABLE void flushPreedit();
    Q_INVOKABLE void resetPreedit();
    Q_INVOKABLE bool perform(const QString& action, int start, int end);
    bool apply(const QString& st, int start, int end);
    void toggleList(const QString& st, int start, int end);
    void changeIndent(int delta, int start, int end);
    Q_INVOKABLE void clearFormatting(int start, int end);
    Q_INVOKABLE void refresh(int start, int end);
    QVariantList styles() const;
    void restoreStyles(const QVariantList& styles);
    Q_INVOKABLE bool sendsOnKey(int key, int modifiers) const;
    Q_INVOKABLE QString actionForKey(int key, int modifiers) const;
    void setCtrlEnterSends(bool enabled);

    bool insertMention(const QString& uid, const QString& name, int start, int end);
    void replaceRange(int start, int end, const QString& text);
    void paste(const QString& text, const QVariantList& styles = {});
    int revision() const;
    void setMentions(const QVariantList& mentions);
    void clearMentions();
    QVariantList mentionsFor(const QString& text) const;
    void setMentionColor(const QColor& color);
    int plainLength() const;

    Q_INVOKABLE void beginMentionCopy(const QString& text);
    Q_INVOKABLE void followMentionCopy(const QString& text, int cursor);
    QVariantList mentionCopyFor(const QString& text) const;

    static QVariantList exportStyles(const QTextDocument* document);
    static void applyStyles(QTextDocument* document, const QVariantList& styles);

    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void activeChanged();
    void submitRequested();
    void limitExceeded();

private:
    struct MentionState {
        int undoSteps{0};
        size_t textHash{0};
        QList<MentionTracker::Tag> tags;
    };

    QTextDocument* document() const { return m_document.data(); }
    void addStyles(const QVariantList& styles);
    void insertStyled(int start, int end, const QString& text, const QVariantList& styles);
    void onContentsChange(int position, int removed, int added);
    void repaintMentions();
    void trackMentions(int position, int removed, int added);
    void noteMentionState(const QString& text);

    QPointer<QTextDocument> m_document;
    QPointer<QObject> m_item;
    QPointer<QSyntaxHighlighter> m_highlighter;
    MentionTracker m_mentions;
    MentionTracker m_mentionCopy;
    QList<MentionTracker::Tag> m_liveMentions;
    QList<MentionState> m_mentionHistory;
    int m_undoSteps{0};
    bool m_newCommand{false};
    QVariantList m_pendingMentions;
    QColor m_mentionColor;
    QVariantMap m_active;
    QString m_flushedPreedit;
    QElapsedTimer m_flushedTimer;
    bool m_inFilter{false};
    bool m_ctrlEnterSends{false};
};

}
