#include "views/label_views.h"

#include "network/label_manager.h"

namespace Zalos::Core::Views {

namespace {

QStringList codePoints(const QString& text) {
    QStringList out;
    qsizetype i = 0;
    while (i < text.size()) {
        const qsizetype n = text.at(i).isHighSurrogate() && i + 1 < text.size() && text.at(i + 1).isLowSurrogate() ? 2 : 1;
        out << text.mid(i, n);
        i += n;
    }
    return out;
}

QString initialsOf(const QString& raw) {
    const QString text = raw.trimmed().normalized(QString::NormalizationForm_C);
    if (text.isEmpty()) return QStringLiteral("#");
    const QStringList words = text.simplified().split(QLatin1Char(' '));
    if (words.size() == 1) return codePoints(words.first()).mid(0, 2).join(QString()).toUpper();
    const QString first = codePoints(words.first()).value(0);
    const QString last = codePoints(words.last()).value(0);
    return (first + last).toUpper();
}

}

LabelView::LabelView(QObject* parent) : QObject(parent) {}

void LabelView::apply(const QVariantMap& map) {
    m_id = map.value(QStringLiteral("id")).toInt();
    m_text = map.value(QStringLiteral("text")).toString();
    m_color = map.value(QStringLiteral("color")).toString();
    m_emoji = map.value(QStringLiteral("emoji")).toString();
    m_count = map.value(QStringLiteral("count")).toInt();
    m_dotColor = QColor(m_color);
    m_initials = initialsOf(m_text);
    emit changed();
}

LabelRowsView::LabelRowsView(Network::LabelManager* source, QObject* parent) : QObject(parent), m_source(source) {
    if (m_source) connect(m_source, &Network::LabelManager::labelsChanged, this, &LabelRowsView::refresh);
    refresh();
}

QQmlListProperty<LabelView> LabelRowsView::rows() {
    return m_rows.qmlProperty(this);
}

LabelView* LabelRowsView::labelById(int id) const {
    for (LabelView* row : m_rows.active) {
        if (row->id() == id) return row;
    }
    return nullptr;
}

void LabelRowsView::refresh() {
    if (!m_source) return;
    const QVariantList labels = m_source->labels();
    m_rows.resize(this, labels.size());
    m_rows.shrink(16);
    for (qsizetype i = 0; i < labels.size(); ++i) m_rows[i]->apply(labels.at(i).toMap());
    ++m_revision;
    emit changed();
}

ConversationMenuState::ConversationMenuState(QObject* parent) : QObject(parent) {}

void ConversationMenuState::apply(const Snapshot& snapshot) {
    m_state = snapshot;
    emit changed();
}

ConversationBulkState::ConversationBulkState(QObject* parent) : QObject(parent) {}

void ConversationBulkState::apply(const Snapshot& snapshot) {
    m_state = snapshot;
    emit changed();
}

ShortcutKeysView::ShortcutKeysView(QObject* parent) : QObject(parent) {}

void ShortcutKeysView::apply(const QStringList& keys) {
    m_sequences.clear();
    m_sequences.reserve(keys.size());
    for (const QString& key : keys) m_sequences << key;
    m_primary = keys.isEmpty() ? QString() : keys.first();
    emit changed();
}

}
