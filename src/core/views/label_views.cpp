#include "views/label_views.h"

#include "network/label_manager.h"

namespace Zalos::Core::Views {

namespace {

template <typename T>
qsizetype listCount(QQmlListProperty<T>* property) {
    return static_cast<QList<T*>*>(property->data)->size();
}

template <typename T>
T* listAt(QQmlListProperty<T>* property, qsizetype index) {
    return static_cast<QList<T*>*>(property->data)->at(index);
}

template <typename T>
void resizeObjects(QList<T*>& items, QObject* parent, qsizetype count) {
    while (items.size() > count) items.takeLast();
    while (items.size() < count) items.append(new T(parent));
}

QColor withAlpha(const QColor& color, double alpha) {
    return QColor::fromRgbF(static_cast<float>(color.redF()), static_cast<float>(color.greenF()),
                            static_cast<float>(color.blueF()), static_cast<float>(alpha));
}

QColor blendTowardWhite(const QColor& color, double factor) {
    const double t = qBound(0.0, factor, 1.0);
    return QColor::fromRgbF(
        static_cast<float>(color.redF() + (1.0 - color.redF()) * t),
        static_cast<float>(color.greenF() + (1.0 - color.greenF()) * t),
        static_cast<float>(color.blueF() + (1.0 - color.blueF()) * t));
}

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
    m_dotLighter = m_dotColor.lighter(112);
    const double lum = 0.299 * m_dotColor.redF() + 0.587 * m_dotColor.greenF() + 0.114 * m_dotColor.blueF();
    m_dotOnDark = lum < 0.30 ? blendTowardWhite(m_dotColor, 0.38) : m_dotColor;
    m_dotOnRail = lum < 0.45 ? blendTowardWhite(m_dotColor, 0.26) : m_dotColor;
    m_dotFillStrong = withAlpha(m_dotColor, 0.42);
    m_dotFillSoft = withAlpha(m_dotColor, 0.28);
    m_dotFillClear = withAlpha(m_dotColor, 0.0);
    m_lightDot = lum > 0.62;
    m_initials = initialsOf(m_text);
    emit changed();
}

LabelRowsView::LabelRowsView(Network::LabelManager* source, QObject* parent) : QObject(parent), m_source(source) {
    if (m_source) connect(m_source, &Network::LabelManager::labelsChanged, this, &LabelRowsView::refresh);
    refresh();
}

QQmlListProperty<LabelView> LabelRowsView::rows() {
    return QQmlListProperty<LabelView>(this, &m_rows, &listCount<LabelView>, &listAt<LabelView>);
}

LabelView* LabelRowsView::labelById(int id) const {
    for (LabelView* row : m_rows) {
        if (row->id() == id) return row;
    }
    return nullptr;
}

void LabelRowsView::refresh() {
    if (!m_source) return;
    const QVariantList labels = m_source->labels();
    resizeObjects(m_rows, this, labels.size());
    for (qsizetype i = 0; i < labels.size(); ++i) m_rows[i]->apply(labels.at(i).toMap());
    ++m_revision;
    emit changed();
}

ConversationMenuState::ConversationMenuState(QObject* parent) : QObject(parent) {}

void ConversationMenuState::apply(const QVariantMap& map) {
    m_pinned = map.value(QStringLiteral("pinned")).toBool();
    m_muted = map.value(QStringLiteral("muted")).toBool();
    m_unread = map.value(QStringLiteral("unread")).toBool();
    m_labelId = map.value(QStringLiteral("labelId")).toInt();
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
