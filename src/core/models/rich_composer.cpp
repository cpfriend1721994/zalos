#include "rich_composer.h"

#include "html_paste.h"
#include "message_splitter.h"

#include <QColor>
#include <QCoreApplication>
#include <QFont>
#include <QGuiApplication>
#include <QHash>
#include <QInputMethod>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QQuickTextDocument>
#include <QSet>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>

#include <algorithm>
#include <functional>
#include <tuple>
#include <utility>

namespace Zalos::Core::Models {

namespace {

constexpr int kColorProp = QTextFormat::UserProperty + 1;
constexpr int kSizeProp = QTextFormat::UserProperty + 2;
constexpr int kSmallPx = 12;
constexpr int kBigPx = 18;
constexpr int kGiantPx = 24;
constexpr int kMaxIndentLevel = 5;
constexpr int kMentionHistory = 500;

std::pair<int, int> clampedSpan(const QTextDocument* doc, int start, int end) {
    const int max = doc->characterCount() - 1;
    return {qBound(0, qMin(start, end), max), qBound(0, qMax(start, end), max)};
}

QList<QTextBlock> blocksIn(const QTextDocument* doc, int start, int end) {
    QList<QTextBlock> blocks;
    for (QTextBlock b = doc->findBlock(start); b.isValid(); b = b.next()) {
        blocks << b;
        if (b.position() + b.length() > end) break;
    }
    return blocks;
}

int parseIndentLevel(const QString& st) {
    if (!st.startsWith(QLatin1String("ind_"))) return 0;
    bool ok = false;
    const int n = st.mid(4).toInt(&ok);
    if (!ok || n <= 0) return 0;
    const int level = n >= 10 ? (n + 5) / 10 : n;
    return qBound(1, level, kMaxIndentLevel);
}

int blockIndent(const QTextBlock& b) {
    if (!b.isValid() || b.textList()) return 0;
    return qBound(0, b.blockFormat().indent(), kMaxIndentLevel);
}

void clearBlockStyle(const QTextBlock& b) {
    if (QTextList* l = b.textList()) l->remove(b);
    QTextBlockFormat bf = b.blockFormat();
    bf.setIndent(0);
    QTextCursor(b).setBlockFormat(bf);
}

QStringList keysOf(const QTextCharFormat& f) {
    QStringList keys;
    if (f.fontWeight() >= QFont::Bold) keys << QStringLiteral("b");
    if (f.fontItalic()) keys << QStringLiteral("i");
    if (f.fontUnderline()) keys << QStringLiteral("u");
    if (f.fontStrikeOut()) keys << QStringLiteral("s");
    const QString color = f.stringProperty(kColorProp);
    if (!color.isEmpty()) keys << color;
    const QString size = f.stringProperty(kSizeProp);
    if (!size.isEmpty()) keys << size;
    return keys;
}

void setKey(QTextCharFormat& f, const QString& st, bool on) {
    if (st == QLatin1String("b")) f.setFontWeight(on ? QFont::Bold : QFont::Normal);
    else if (st == QLatin1String("i")) f.setFontItalic(on);
    else if (st == QLatin1String("u")) f.setFontUnderline(on);
    else if (st == QLatin1String("s")) f.setFontStrikeOut(on);
    else if (st.startsWith(QLatin1String("c_"))) {
        if (on && st.size() == 8) {
            f.setProperty(kColorProp, st);
            f.setForeground(QColor(QLatin1Char('#') + st.mid(2)));
        } else {
            f.clearProperty(kColorProp);
            f.clearForeground();
        }
    } else if (st.startsWith(QLatin1String("f_"))) {
        if (on && (st == QLatin1String("f_13") || st == QLatin1String("f_18") || st == QLatin1String("f_20"))) {
            f.setProperty(kSizeProp, st);
            f.setProperty(QTextFormat::FontPixelSize,
                          st == QLatin1String("f_13") ? kSmallPx : (st == QLatin1String("f_20") ? kGiantPx : kBigPx));
        } else {
            f.clearProperty(kSizeProp);
            f.clearProperty(QTextFormat::FontPixelSize);
        }
    }
}

void forEachPiece(QTextDocument* doc, int start, int end,
                  const std::function<void(int from, int to, const QTextCharFormat&)>& fn) {
    for (QTextBlock b = doc->findBlock(start); b.isValid() && b.position() < end; b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (frag.position() >= end) return;
            const int from = qMax(start, frag.position());
            const int to = qMin(end, frag.position() + frag.length());
            if (from < to) fn(from, to, frag.charFormat());
        }
    }
}

bool allHave(QTextDocument* doc, int start, int end, const QString& st) {
    bool any = false, all = true;
    forEachPiece(doc, start, end, [&](int, int, const QTextCharFormat& f) {
        any = true;
        if (!keysOf(f).contains(st)) all = false;
    });
    return any && all;
}

QSet<QString> sharedKeys(QTextDocument* doc, int start, int end) {
    QSet<QString> shared;
    bool first = true;
    forEachPiece(doc, start, end, [&](int, int, const QTextCharFormat& f) {
        const QStringList keys = keysOf(f);
        const QSet<QString> pieceKeys(keys.cbegin(), keys.cend());
        if (first) {
            shared = pieceKeys;
            first = false;
        } else {
            shared.intersect(pieceKeys);
        }
    });
    return shared;
}

QString listKey(const QTextBlock& b) {
    const QTextList* list = b.textList();
    if (!list) return {};
    return list->format().style() == QTextListFormat::ListDecimal ? QStringLiteral("lst_2") : QStringLiteral("lst_1");
}

class MentionHighlighter : public QSyntaxHighlighter {
public:
    MentionHighlighter(QTextDocument* document, const QList<MentionTracker::Tag>& mentions, const QColor& color)
        : QSyntaxHighlighter(document), m_mentions(mentions), m_color(color) {}

protected:
    void highlightBlock(const QString& text) override {
        if (m_mentions.isEmpty() || !m_color.isValid() || text.isEmpty()) return;
        const int base = currentBlock().position();
        const int limit = base + int(text.size());
        auto it = std::lower_bound(m_mentions.cbegin(), m_mentions.cend(), base,
                                   [](const MentionTracker::Tag& tag, int pos) { return tag.pos < pos; });
        QTextCharFormat format;
        format.setForeground(m_color);
        for (; it != m_mentions.cend() && it->end <= limit; ++it) setFormat(it->pos - base, it->end - it->pos, format);
    }

private:
    const QList<MentionTracker::Tag>& m_mentions;
    const QColor& m_color;
};

}

const QStringList& RichComposer::colorStyles() {
    static const QStringList colors{"c_db342e", "c_f27806", "c_f7b503", "c_15a85f"};
    return colors;
}

bool RichComposer::isKnownStyle(const QString& st) {
    static const QStringList simple{"b", "i", "u", "s", "f_13", "f_18", "f_20", "lst_1", "lst_2"};
    return simple.contains(st) || colorStyles().contains(st) || parseIndentLevel(st) > 0;
}

RichComposer::RichComposer(QObject* parent) : QObject(parent) {}

RichComposer::~RichComposer() {
    delete m_highlighter.data();
}

void RichComposer::attach(QQuickTextDocument* document, QObject* textEditItem) {
    if (m_item && m_item != textEditItem) {
        m_item->removeEventFilter(this);
    }
    m_item = textEditItem;
    if (m_item) {
        m_item->removeEventFilter(this);
        m_item->installEventFilter(this);
    }
    attachDocument(document ? document->textDocument() : nullptr);
}

void RichComposer::attachDocument(QTextDocument* document) {
    if (m_document) disconnect(m_document, nullptr, this, nullptr);
    delete m_highlighter.data();
    m_document = document;
    m_mentions.clear();
    m_liveMentions.clear();
    m_mentionHistory.clear();
    if (m_document) {
        m_undoSteps = m_document->availableUndoSteps();
        m_newCommand = false;
        connect(m_document, &QTextDocument::undoCommandAdded, this, [this]() { m_newCommand = true; });
        connect(m_document, &QTextDocument::contentsChange, this, &RichComposer::onContentsChange);
        if (!m_pendingMentions.isEmpty()) setMentions(std::exchange(m_pendingMentions, {}));
    }
    refresh(0, 0);
}

int RichComposer::plainLength() const {
    return m_document ? m_document->characterCount() - 1 : 0;
}

void RichComposer::repaintMentions() {
    if (!m_document) return;
    if (!m_highlighter) {
        if (m_mentions.isEmpty()) return;
        m_highlighter = new MentionHighlighter(m_document, m_liveMentions, m_mentionColor);
    }
    m_highlighter->rehighlight();
}

void RichComposer::setMentionColor(const QColor& color) {
    if (m_mentionColor == color) return;
    m_mentionColor = color;
    if (m_highlighter) m_highlighter->rehighlight();
}

bool RichComposer::insertMention(const QString& uid, const QString& name, int start, int end) {
    QTextDocument* doc = document();
    const QString label = MentionTracker::labelFor(name);
    if (!doc || uid.isEmpty() || label.isEmpty()) return false;
    const int from = qBound(0, start, plainLength());
    replaceRange(from, end, label + QLatin1Char(' '));
    const QString text = doc->toPlainText();
    m_mentions.add(uid, from, label, text);
    noteMentionState(text);
    if (m_highlighter) m_highlighter->rehighlightBlock(doc->findBlock(from));
    else repaintMentions();
    return true;
}

void RichComposer::replaceRange(int start, int end, const QString& text) {
    QTextDocument* doc = document();
    if (!doc) return;
    const int from = qBound(0, start, plainLength());
    const int to = qBound(from, end, plainLength());
    QTextCursor c(doc);
    c.setPosition(from);
    if (to > from) c.setPosition(from + 1);
    const QTextCharFormat format = c.charFormat();
    c.setPosition(from);
    c.setPosition(to, QTextCursor::KeepAnchor);
    c.beginEditBlock();
    c.removeSelectedText();
    if (!text.isEmpty()) c.insertText(text, format);
    c.endEditBlock();
}

int RichComposer::revision() const {
    return m_document ? m_document->revision() : -1;
}

void RichComposer::paste(const QString& text, const QVariantList& styles) {
    QTextDocument* doc = document();
    if (!doc || text.isEmpty()) return;
    flushPreedit();
    const int before = plainLength();
    const int start = m_item ? qBound(0, m_item->property("selectionStart").toInt(), before) : before;
    const int end = m_item ? qBound(start, m_item->property("selectionEnd").toInt(), before) : before;
    if (before - (end - start) + text.size() > MessageSplitter::kMaxComposerChars) {
        emit limitExceeded();
        return;
    }
    if (styles.isEmpty() || styles.size() > HtmlPaste::kMaxStyles) replaceRange(start, end, text);
    else insertStyled(start, end, text, styles);
    const int cursor = plainLength() - (before - end);
    if (m_item) m_item->setProperty("cursorPosition", cursor);
    refresh(cursor, cursor);
}

void RichComposer::insertStyled(int start, int end, const QString& text, const QVariantList& styles) {
    const auto isBlockStyle = [](const QVariantMap& style) {
        const QString st = style.value(QStringLiteral("st")).toString();
        return st.startsWith(QLatin1String("lst_")) || st.startsWith(QLatin1String("ind_"));
    };
    const bool hasBlockStyles = std::any_of(styles.cbegin(), styles.cend(), [&isBlockStyle](const QVariant& v) { return isBlockStyle(v.toMap()); });
    const QStringList lines = text.split(QLatin1Char('\n'));
    const qsizetype last = lines.size() - 1;
    QTextCursor c(document());
    c.beginEditBlock();
    c.setPosition(start);
    c.setPosition(end, QTextCursor::KeepAnchor);
    c.removeSelectedText();
    const bool headShared = !c.atBlockStart();
    const bool tailShared = !c.atBlockEnd();
    const QTextBlockFormat host = c.blockFormat();
    for (qsizetype i = 0; i <= last; ++i) {
        if (i > 0) c.insertBlock(!hasBlockStyles || (tailShared && i == last) ? host : QTextBlockFormat(), QTextCharFormat());
        if (!lines.at(i).isEmpty()) c.insertText(lines.at(i), QTextCharFormat());
    }
    if (hasBlockStyles && !headShared && (last > 0 || !tailShared)) clearBlockStyle(document()->findBlock(start));
    const int headEnd = int(lines.constFirst().size());
    const int tailStart = int(text.size() - lines.constLast().size());
    QVariantList placed;
    placed.reserve(styles.size());
    for (const QVariant& v : styles) {
        QVariantMap style = v.toMap();
        const int at = style.value(QStringLiteral("start")).toInt();
        if (isBlockStyle(style) && ((headShared && at <= headEnd) || (tailShared && at >= tailStart))) continue;
        style.insert(QStringLiteral("start"), start + at);
        placed.append(style);
    }
    addStyles(placed);
    c.endEditBlock();
}

void RichComposer::setMentions(const QVariantList& mentions) {
    if (!m_document) {
        m_pendingMentions = mentions;
        return;
    }
    if (mentions.isEmpty() && m_mentions.isEmpty() && m_mentionHistory.isEmpty()) return;
    const QString text = m_document->toPlainText();
    m_mentionHistory.clear();
    m_mentions.reset(text, mentions);
    noteMentionState(text);
    repaintMentions();
}

void RichComposer::clearMentions() {
    setMentions({});
}

QVariantList RichComposer::mentionsFor(const QString& text) const {
    return m_mentions.mentionsFor(text);
}

void RichComposer::beginMentionCopy(const QString& text) {
    m_mentionCopy = m_mentions;
    m_mentionCopy.follow(text, int(text.size()));
}

void RichComposer::followMentionCopy(const QString& text, int cursor) {
    m_mentionCopy.follow(text, cursor);
}

void RichComposer::noteMentionState(const QString& text) {
    m_liveMentions = m_mentions.liveTags();
    if (m_mentions.isEmpty() && m_mentionHistory.isEmpty()) return;
    const int steps = m_document->availableUndoSteps();
    const size_t hash = qHash(text);
    m_mentionHistory.removeIf([steps, hash](const MentionState& s) { return s.undoSteps == steps && s.textHash == hash; });
    if (m_mentionHistory.size() >= kMentionHistory) m_mentionHistory.removeFirst();
    m_mentionHistory.append(MentionState{steps, hash, m_mentions.tags()});
}

void RichComposer::trackMentions(int position, int removed, int added) {
    const int steps = m_document->availableUndoSteps();
    const bool replayed = steps < m_undoSteps || (steps > m_undoSteps && !m_newCommand);
    m_undoSteps = steps;
    m_newCommand = false;
    if (steps == 0 && !m_document->isRedoAvailable()) m_mentionHistory.clear();
    if (m_mentions.isEmpty() && m_mentionHistory.isEmpty()) return;
    const QString text = m_document->toPlainText();
    if (replayed) {
        const size_t hash = qHash(text);
        for (const MentionState& state : std::as_const(m_mentionHistory)) {
            if (state.undoSteps != steps || state.textHash != hash) continue;
            m_mentions.setTags(state.tags, text);
            m_liveMentions = m_mentions.liveTags();
            return;
        }
    }
    m_mentions.edit(position, removed, added, text);
    noteMentionState(text);
}

QVariantList RichComposer::mentionCopyFor(const QString& text) const {
    return m_mentionCopy.mentionsFor(text);
}

void RichComposer::onContentsChange(int position, int removed, int added) {
    QTextDocument* doc = document();
    if (doc) trackMentions(position, removed, added);
    if (!doc || added <= removed || doc->characterCount() - 1 <= MessageSplitter::kMaxComposerChars) return;
    const int revision = doc->revision();
    QPointer<QTextDocument> guard(doc);
    QMetaObject::invokeMethod(this, [this, guard, revision, position, added]() {
        if (!guard || guard != m_document || guard->revision() != revision) return;
        if (guard->characterCount() - 1 <= MessageSplitter::kMaxComposerChars) return;
        const int end = qMin(position + added, guard->characterCount() - 1);
        if (end <= position) return;
        QTextCursor c(guard.data());
        c.setPosition(position);
        c.setPosition(end, QTextCursor::KeepAnchor);
        c.removeSelectedText();
        emit limitExceeded();
    }, Qt::QueuedConnection);
}

void RichComposer::flushPreedit() {
    const QString preBefore = m_item ? m_item->property("preeditText").toString() : QString();
    if (auto* im = QGuiApplication::inputMethod()) {
        im->commit();
    }
    const QString preAfter = m_item ? m_item->property("preeditText").toString() : QString();
    if (m_item && !preAfter.isEmpty()) {
        m_inFilter = true;
        QInputMethodEvent ev;
        ev.setCommitString(preAfter);
        QCoreApplication::sendEvent(m_item, &ev);
        m_inFilter = false;
        m_flushedPreedit = preAfter;
        m_flushedTimer.start();
        if (auto* im = QGuiApplication::inputMethod()) im->reset();
    } else if (!preBefore.isEmpty()) {
        m_flushedPreedit = preBefore;
        m_flushedTimer.start();
    }
}

void RichComposer::resetPreedit() {
    if (m_item && !m_item->property("preeditText").toString().isEmpty()) {
        m_inFilter = true;
        QInputMethodEvent ev;
        QCoreApplication::sendEvent(m_item, &ev);
        m_inFilter = false;
    }
    if (auto* im = QGuiApplication::inputMethod()) {
        im->reset();
    }
}

void RichComposer::setCtrlEnterSends(bool enabled) {
    m_ctrlEnterSends = enabled;
}

bool RichComposer::sendsOnKey(int key, int modifiers) const {
    if (key != Qt::Key_Return && key != Qt::Key_Enter) return false;
    if ((modifiers & Qt::ShiftModifier) != 0) return false;
    if ((modifiers & Qt::ControlModifier) != 0) return true;
    return !m_ctrlEnterSends;
}

QString RichComposer::actionForKey(int key, int modifiers) const {
    if (modifiers == Qt::NoModifier) {
        if (key == Qt::Key_PageUp) return QStringLiteral("page_up");
        if (key == Qt::Key_PageDown) return QStringLiteral("page_down");
    }
    const bool shift = (modifiers & Qt::ShiftModifier) != 0;
    const bool others = (modifiers & (Qt::AltModifier | Qt::MetaModifier)) != 0;
    if ((modifiers & Qt::ControlModifier) == 0) return key == Qt::Key_Insert && shift && !others ? QStringLiteral("paste") : QString();
    switch (key) {
    case Qt::Key_V:
        if (others) return {};
        return shift ? QStringLiteral("paste_plain") : QStringLiteral("paste");
    case Qt::Key_B: return QStringLiteral("b");
    case Qt::Key_I: return QStringLiteral("i");
    case Qt::Key_U: return QStringLiteral("u");
    case Qt::Key_X: return shift ? QStringLiteral("s") : QString();
    case Qt::Key_N: return shift ? QStringLiteral("clear") : QString();
    case Qt::Key_Z: return shift ? QStringLiteral("redo") : QStringLiteral("undo");
    case Qt::Key_Y: return QStringLiteral("redo");
    default: return {};
    }
}

bool RichComposer::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_item && event && event->type() == QEvent::ShortcutOverride) {
        const auto* key = static_cast<QKeyEvent*>(event);
        if (actionForKey(key->key(), key->modifiers().toInt()) == QLatin1String("paste_plain")) {
            event->accept();
            return true;
        }
    }
    if (!m_inFilter && watched == m_item && event && event->type() == QEvent::InputMethod) {
        auto* imEv = static_cast<QInputMethodEvent*>(event);
        const QString commit = imEv->commitString();
        const QString preedit = imEv->preeditString();
        if (!m_flushedPreedit.isEmpty() && m_flushedTimer.isValid() && m_flushedTimer.elapsed() < 150
            && (!m_document || m_document->isEmpty()) && preedit.isEmpty()
            && commit.trimmed() == m_flushedPreedit.trimmed()) {
            m_flushedPreedit.clear();
            return true;
        }
        const bool sendsOnCommit = sendsOnKey(Qt::Key_Return, static_cast<int>(QGuiApplication::keyboardModifiers()));
        if (sendsOnCommit && (commit.endsWith(QLatin1Char('\n')) || commit.endsWith(QLatin1Char('\r')))) {
            QString stripped = commit;
            while (stripped.endsWith(QLatin1Char('\n')) || stripped.endsWith(QLatin1Char('\r'))) {
                stripped.chop(1);
            }
            if (!stripped.contains(QLatin1Char('\n')) && !stripped.contains(QLatin1Char('\r'))) {
                if (!stripped.isEmpty() || !preedit.isEmpty()) {
                    m_inFilter = true;
                    QInputMethodEvent clean(preedit, imEv->attributes());
                    if (!stripped.isEmpty()) {
                        clean.setCommitString(stripped, imEv->replacementStart(), imEv->replacementLength());
                    }
                    QCoreApplication::sendEvent(m_item, &clean);
                    m_inFilter = false;
                    if (!stripped.isEmpty()) {
                        m_flushedPreedit = stripped;
                        m_flushedTimer.start();
                    }
                }
                QMetaObject::invokeMethod(this, [this]() { emit submitRequested(); }, Qt::QueuedConnection);
                return true;
            }
        }
    }
    return QObject::eventFilter(watched, event);
}

bool RichComposer::perform(const QString& action, int start, int end) {
    if (action == QLatin1String("undo") || action == QLatin1String("redo")) {
        if (m_item) QMetaObject::invokeMethod(m_item.data(), action == QLatin1String("undo") ? "undo" : "redo");
    } else if (action.startsWith(QLatin1String("lst_"))) {
        toggleList(action, start, end);
    } else if (action == QLatin1String("ind_inc") || action == QLatin1String("ind_dec")) {
        changeIndent(action == QLatin1String("ind_inc") ? 1 : -1, start, end);
    } else if (action == QLatin1String("clear")) {
        clearFormatting(start, end);
    } else {
        return apply(action, start, end);
    }
    return true;
}

bool RichComposer::apply(const QString& st, int start, int end) {
    QTextDocument* doc = document();
    if (!doc) return false;
    QTextCursor c(doc);
    std::tie(start, end) = clampedSpan(doc, start, end);
    if (start == end) {
        c.setPosition(start);
        c.select(QTextCursor::WordUnderCursor);
        if (!c.hasSelection() && start > 0) {
            c.setPosition(start - 1);
            c.select(QTextCursor::WordUnderCursor);
        }
        if (!c.hasSelection()) return false;
        start = c.selectionStart();
        end = c.selectionEnd();
    }
    bool on = true;
    if (st == QLatin1String("c_") || st == QLatin1String("f_")) on = false;
    else if (allHave(doc, start, end, st)) on = false;
    const bool exclusiveColor = st.startsWith(QLatin1String("c_"));
    const bool exclusiveSize = st.startsWith(QLatin1String("f_"));

    QList<std::pair<std::pair<int, int>, QTextCharFormat>> pieces;
    forEachPiece(doc, start, end, [&](int from, int to, const QTextCharFormat& f) {
        QTextCharFormat next = f;
        if (exclusiveColor) setKey(next, QStringLiteral("c_"), false);
        if (exclusiveSize) setKey(next, QStringLiteral("f_"), false);
        if (on || (!exclusiveColor && !exclusiveSize)) setKey(next, st, on);
        pieces.append({{from, to}, next});
    });
    c.beginEditBlock();
    for (const auto& p : std::as_const(pieces)) {
        QTextCursor pc(doc);
        pc.setPosition(p.first.first);
        pc.setPosition(p.first.second, QTextCursor::KeepAnchor);
        pc.setCharFormat(p.second);
    }
    c.endEditBlock();
    refresh(start, end);
    return true;
}

void RichComposer::toggleList(const QString& st, int start, int end) {
    QTextDocument* doc = document();
    if (!doc || (st != QLatin1String("lst_1") && st != QLatin1String("lst_2"))) return;
    std::tie(start, end) = clampedSpan(doc, start, end);
    const QList<QTextBlock> blocks = blocksIn(doc, start, end);
    if (blocks.isEmpty()) return;
    const bool remove = listKey(blocks.first()) == st;
    QTextCursor c(doc);
    c.beginEditBlock();
    for (const QTextBlock& b : blocks) clearBlockStyle(b);
    if (!remove) {
        QTextCursor first(blocks.first());
        QTextListFormat lf;
        lf.setStyle(st == QLatin1String("lst_2") ? QTextListFormat::ListDecimal : QTextListFormat::ListDisc);
        lf.setIndent(1);
        QTextList* list = first.createList(lf);
        for (int i = 1; i < blocks.size(); ++i) list->add(blocks.at(i));
    }
    c.endEditBlock();
    refresh(start, end);
}

void RichComposer::changeIndent(int delta, int start, int end) {
    QTextDocument* doc = document();
    if (!doc || delta == 0) return;
    std::tie(start, end) = clampedSpan(doc, start, end);
    const QList<QTextBlock> blocks = blocksIn(doc, start, end);
    if (blocks.isEmpty()) return;
    QTextCursor c(doc);
    c.beginEditBlock();
    for (const QTextBlock& b : blocks) {
        if (QTextList* l = b.textList()) l->remove(b);
        QTextCursor bc(b);
        QTextBlockFormat bf = b.blockFormat();
        bf.setIndent(qBound(0, bf.indent() + delta, kMaxIndentLevel));
        bc.setBlockFormat(bf);
    }
    c.endEditBlock();
    refresh(start, end);
}

void RichComposer::clearFormatting(int start, int end) {
    QTextDocument* doc = document();
    if (!doc) return;
    if (start == end) {
        start = 0;
        end = doc->characterCount() - 1;
    }
    std::tie(start, end) = clampedSpan(doc, start, end);
    QTextCursor c(doc);
    c.beginEditBlock();
    c.setPosition(start);
    c.setPosition(end, QTextCursor::KeepAnchor);
    c.setCharFormat(QTextCharFormat());
    for (QTextBlock b = doc->findBlock(start); b.isValid() && b.position() <= end; b = b.next()) clearBlockStyle(b);
    c.endEditBlock();
    refresh(start, start);
}

void RichComposer::refresh(int start, int end) {
    QVariantMap state{{"b", false}, {"i", false}, {"u", false}, {"s", false},
                      {"color", QString()}, {"size", QString()}, {"list", QString()}, {"indent", 0}};
    if (QTextDocument* doc = document()) {
        const int max = doc->characterCount() - 1;
        auto [s, e] = clampedSpan(doc, start, end);
        if (s == e && s > 0) s -= 1;
        if (s < e) {
            const QSet<QString> shared = sharedKeys(doc, s, e);
            for (const QString& key : {QStringLiteral("b"), QStringLiteral("i"), QStringLiteral("u"), QStringLiteral("s")})
                state.insert(key, shared.contains(key));
            for (const QString& color : colorStyles())
                if (shared.contains(color)) state.insert("color", color);
            for (const QString& size : {QStringLiteral("f_13"), QStringLiteral("f_18"), QStringLiteral("f_20")})
                if (shared.contains(size)) state.insert("size", size);
        }
        const QTextBlock blk = doc->findBlock(qBound(0, start, max));
        state.insert("list", listKey(blk));
        state.insert("indent", blockIndent(blk));
    }
    if (state == m_active) return;
    m_active = state;
    emit activeChanged();
}

QVariantList RichComposer::styles() const {
    return exportStyles(document());
}

QVariantList RichComposer::exportStyles(const QTextDocument* document) {
    struct StyleSpan {
        int start{0};
        int len{0};
        QString st;
    };
    QVector<StyleSpan> spans;
    if (!document) return {};
    QHash<QString, std::pair<int, int>> open;
    auto flush = [&spans](const QString& st, const std::pair<int, int>& r) {
        if (r.second > r.first) spans.append(StyleSpan{r.first, r.second - r.first, st});
    };
    for (QTextBlock b = document->begin(); b.isValid(); b = b.next()) {
        const QString list = listKey(b);
        if (!list.isEmpty() && b.length() > 1) flush(list, {b.position(), b.position() + b.length() - 1});
        const int indent = blockIndent(b);
        if (indent > 0 && b.length() > 1) {
            flush(QStringLiteral("ind_%1").arg(indent * 10), {b.position(), b.position() + b.length() - 1});
        }
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            const int from = frag.position();
            const int to = from + frag.length();
            const QStringList keys = keysOf(frag.charFormat());
            for (auto o = open.begin(); o != open.end();) {
                if (!keys.contains(o.key()) || o->second != from) {
                    flush(o.key(), *o);
                    o = open.erase(o);
                } else {
                    ++o;
                }
            }
            for (const QString& k : keys) {
                auto o = open.find(k);
                if (o == open.end()) open.insert(k, {from, to});
                else o->second = to;
            }
        }
    }
    for (auto o = open.cbegin(); o != open.cend(); ++o) flush(o.key(), *o);
    std::sort(spans.begin(), spans.end(), [](const StyleSpan& a, const StyleSpan& b) {
        return a.start != b.start ? a.start < b.start : a.st < b.st;
    });
    QVariantList out;
    out.reserve(spans.size());
    for (const StyleSpan& s : spans) {
        out.append(QVariantMap{{"start", s.start}, {"len", s.len}, {"st", s.st}});
    }
    return out;
}

void RichComposer::applyStyles(QTextDocument* document, const QVariantList& styles) {
    if (!document) return;
    RichComposer helper;
    helper.attachDocument(document);
    helper.addStyles(styles);
}

void RichComposer::restoreStyles(const QVariantList& styles) {
    QTextDocument* doc = document();
    if (!doc) return;
    clearFormatting(0, 0);
    addStyles(styles);
    doc->clearUndoRedoStacks();
    m_undoSteps = doc->availableUndoSteps();
    m_newCommand = false;
    refresh(plainLength(), plainLength());
}

void RichComposer::addStyles(const QVariantList& styles) {
    QTextDocument* document = m_document.data();
    if (!document) return;
    QVariantList tokens;
    int openList = -1;
    for (const QVariant& v : styles) {
        const QVariantMap m = v.toMap();
        const QString joined = m.value("st").toString();
        for (const QStringView token : QStringView(joined).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            QVariantMap one = m;
            const QString st = token.trimmed().toString();
            one.insert(QStringLiteral("st"), st);
            if (st.startsWith(QLatin1String("lst_"))) {
                const int start = one.value("start").toInt();
                if (openList >= 0) {
                    QVariantMap list = tokens.at(openList).toMap();
                    const int from = list.value("start").toInt();
                    if (list.value("st").toString() == st && from + list.value("len").toInt() + 1 == start) {
                        list.insert(QStringLiteral("len"), start + one.value("len").toInt() - from);
                        tokens[openList] = list;
                        continue;
                    }
                }
                openList = int(tokens.size());
            }
            tokens.append(one);
        }
    }
    for (const QVariant& v : std::as_const(tokens)) {
        const QVariantMap m = v.toMap();
        const QString st = m.value("st").toString();
        const int start = m.value("start").toInt();
        const int end = start + m.value("len").toInt();
        if (end <= start || !isKnownStyle(st)) continue;
        if (st.startsWith(QLatin1String("lst_"))) {
            toggleList(st, start, end);
        } else if (const int level = parseIndentLevel(st); level > 0) {
            for (QTextBlock b = document->findBlock(start); b.isValid(); b = b.next()) {
                if (QTextList* l = b.textList()) l->remove(b);
                QTextCursor bc(b);
                QTextBlockFormat bf = b.blockFormat();
                bf.setIndent(level);
                bc.setBlockFormat(bf);
                if (b.position() + b.length() > end) break;
            }
        } else {
            QTextCursor c(document);
            QList<std::pair<std::pair<int, int>, QTextCharFormat>> pieces;
            forEachPiece(document, start, end, [&](int from, int to, const QTextCharFormat& f) {
                QTextCharFormat next = f;
                setKey(next, st, true);
                pieces.append({{from, to}, next});
            });
            for (const auto& p : std::as_const(pieces)) {
                c.setPosition(p.first.first);
                c.setPosition(p.first.second, QTextCursor::KeepAnchor);
                c.setCharFormat(p.second);
            }
        }
    }
}

}
