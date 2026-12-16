#include "models/cloud_items_model.h"
#include "models/text_fold.h"

#include <QDateTime>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Models {

namespace {

const QStringList kTabKeys{QStringLiteral("all"), QStringLiteral("media"), QStringLiteral("video"),
                           QStringLiteral("file"), QStringLiteral("link"), QStringLiteral("voice"),
                           QStringLiteral("map"), QStringLiteral("bank")};

constexpr double kEpochFloorMs = 946684800000.0;

QVector<QVariantMap> toMaps(const QVariantList& list) {
    QVector<QVariantMap> out;
    out.reserve(list.size());
    for (const QVariant& item : list) out.append(item.toMap());
    return out;
}

QString displayTitle(const QVariantMap& m) {
    const QString title = m.value(QStringLiteral("title")).toString();
    return title.isEmpty() ? m.value(QStringLiteral("url")).toString() : title;
}

QString timeTextOf(const QVariantMap& m) {
    const QString timeStr = m.value(QStringLiteral("timeStr")).toString();
    if (!timeStr.isEmpty()) return timeStr;
    const double ts = m.value(QStringLiteral("ts")).toDouble();
    if (ts <= 0.0 || ts < kEpochFloorMs) return {};
    return QDateTime::fromMSecsSinceEpoch(qint64(ts)).toString(QStringLiteral("dd/MM/yyyy HH:mm"));
}

}

CloudItemsModel::CloudItemsModel(Provider provider, QObject* parent)
    : QAbstractListModel(parent), m_provider(std::move(provider)) {}

int CloudItemsModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : int(m_view.size());
}

QVariant CloudItemsModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= m_view.size()) return {};
    const QVariantMap& m = m_source.at(m_view.at(index.row()));
    switch (role) {
    case MsgIdRole: return m.value(QStringLiteral("msgId")).toString();
    case ItemTypeRole: return m.value(QStringLiteral("itemType")).toString();
    case TitleRole: return m.value(QStringLiteral("title")).toString();
    case UrlRole: return m.value(QStringLiteral("url")).toString();
    case ThumbRole: return m.value(QStringLiteral("thumb")).toString();
    case IsVideoRole: return m.value(QStringLiteral("isVideo")).toBool();
    case FileSizeRole: return m.value(QStringLiteral("fileSize")).toDouble();
    case BinBankRole: return m.value(QStringLiteral("binBank")).toInt();
    case LabelRole: return displayTitle(m);
    case TimeTextRole: return timeTextOf(m);
    case DayKeyRole: return groupedByDay() ? m.value(QStringLiteral("dayKey")).toString() : QString();
    case PickedRole: return m_selected.contains(m.value(QStringLiteral("msgId")).toString());
    default: return {};
    }
}

QHash<int, QByteArray> CloudItemsModel::roleNames() const {
    return {
        {MsgIdRole, "msgId"},
        {ItemTypeRole, "itemType"},
        {TitleRole, "title"},
        {UrlRole, "url"},
        {ThumbRole, "thumb"},
        {IsVideoRole, "isVideo"},
        {FileSizeRole, "fileSize"},
        {BinBankRole, "binBank"},
        {LabelRole, "label"},
        {TimeTextRole, "timeText"},
        {DayKeyRole, "dayKey"},
        {PickedRole, "picked"}
    };
}

void CloudItemsModel::setActiveTab(int tab) {
    const int clamped = std::clamp(tab, 0, int(kTabKeys.size()) - 1);
    if (clamped == m_activeTab) return;
    m_activeTab = clamped;
    refresh();
}

void CloudItemsModel::setSortMode(int mode) {
    if (mode == m_sortMode) return;
    m_sortMode = mode;
    rebuildView();
}

void CloudItemsModel::setSearchText(const QString& text) {
    if (text == m_searchText) return;
    m_searchText = text;
    rebuildView();
}

void CloudItemsModel::refresh() {
    const QVector<QVariantMap> all = toMaps(m_provider(QStringLiteral("all")));
    QList<int> counts(kTabKeys.size(), 0);
    counts[0] = int(all.size());
    for (const QVariantMap& m : all) {
        const int idx = kTabKeys.indexOf(m.value(QStringLiteral("itemType")).toString());
        if (idx > 0) ++counts[idx];
    }
    m_tabCounts = counts;
    emit countsChanged();

    setSource(m_activeTab == 0 ? all : toMaps(m_provider(kTabKeys.at(m_activeTab))));

    QStringList kept;
    for (const QVariantMap& m : std::as_const(m_source)) {
        const QString id = m.value(QStringLiteral("msgId")).toString();
        if (m_selected.contains(id)) kept.append(id);
    }
    m_selected = kept;
    emit selectionChanged();

    rebuildView();
}

void CloudItemsModel::reset() {
    m_activeTab = 0;
    m_sortMode = 0;
    m_searchText.clear();
    m_selected.clear();
    m_menuTargets.clear();
    emit menuChanged();
    refresh();
}

void CloudItemsModel::toggleSelected(const QString& msgId) {
    if (msgId.isEmpty()) return;
    if (m_selected.contains(msgId)) m_selected.removeAll(msgId);
    else m_selected.append(msgId);
    notifySelectionChanged();
}

void CloudItemsModel::prepareMenu(const QString& msgId) {
    m_menuTargets = m_selected.contains(msgId) ? m_selected : QStringList{msgId};
    emit menuChanged();
}

QVariantMap CloudItemsModel::rowAt(int row) const {
    if (row < 0 || row >= m_view.size()) return {};
    const QVariantMap& m = m_source.at(m_view.at(row));
    return {
        {QStringLiteral("msgId"), m.value(QStringLiteral("msgId"))},
        {QStringLiteral("itemType"), m.value(QStringLiteral("itemType"))},
        {QStringLiteral("title"), m.value(QStringLiteral("title"))},
        {QStringLiteral("url"), m.value(QStringLiteral("url"))}
    };
}

void CloudItemsModel::clearSelection() {
    if (m_selected.isEmpty()) return;
    m_selected.clear();
    notifySelectionChanged();
}

void CloudItemsModel::dropItems(const QStringList& msgIds) {
    if (msgIds.isEmpty()) return;
    QVector<QVariantMap> kept;
    kept.reserve(m_source.size());
    bool removed = false;
    for (const QVariantMap& m : std::as_const(m_source)) {
        if (!msgIds.contains(m.value(QStringLiteral("msgId")).toString())) {
            kept.append(m);
            continue;
        }
        removed = true;
        m_tabCounts[0] = std::max(0, m_tabCounts.at(0) - 1);
        const int idx = kTabKeys.indexOf(m.value(QStringLiteral("itemType")).toString());
        if (idx > 0) m_tabCounts[idx] = std::max(0, m_tabCounts.at(idx) - 1);
    }
    const qsizetype selectedBefore = m_selected.size();
    const qsizetype menuBefore = m_menuTargets.size();
    for (const QString& id : msgIds) {
        m_selected.removeAll(id);
        m_menuTargets.removeAll(id);
    }
    if (m_menuTargets.size() != menuBefore) emit menuChanged();
    if (!removed) {
        if (m_selected.size() != selectedBefore) notifySelectionChanged();
        return;
    }
    emit countsChanged();
    setSource(std::move(kept));
    if (m_selected.size() != selectedBefore) emit selectionChanged();
    rebuildView();
}

void CloudItemsModel::setSource(QVector<QVariantMap> source) {
    m_source = std::move(source);
    m_titleRank.clear();
    m_keys.clear();
    m_keys.reserve(m_source.size());
    for (const QVariantMap& m : std::as_const(m_source)) {
        m_keys.append({foldForSearch(m.value(QStringLiteral("title")).toString()),
                       foldForSearch(m.value(QStringLiteral("url")).toString()),
                       m.value(QStringLiteral("ts")).toDouble(), m.value(QStringLiteral("fileSize")).toDouble()});
    }
}

const QVector<int>& CloudItemsModel::titleRanks() {
    if (m_titleRank.size() == m_source.size()) return m_titleRank;
    QVector<QString> titles;
    titles.reserve(m_source.size());
    for (const QVariantMap& m : std::as_const(m_source)) titles.append(m.value(QStringLiteral("title")).toString());
    QVector<int> order(m_source.size());
    for (int i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(),
                     [&titles](int a, int b) { return QString::localeAwareCompare(titles.at(a), titles.at(b)) < 0; });
    m_titleRank.resize(m_source.size());
    for (int pos = 0; pos < order.size(); ++pos) m_titleRank[order.at(pos)] = pos;
    return m_titleRank;
}

void CloudItemsModel::rebuildView() {
    const QString needle = foldForSearch(m_searchText.trimmed());
    QVector<int> next;
    next.reserve(m_source.size());
    for (int i = 0; i < m_keys.size(); ++i) {
        const SourceKeys& k = m_keys.at(i);
        if (!needle.isEmpty() && !k.foldedTitle.contains(needle) && !k.foldedUrl.contains(needle)) continue;
        next.append(i);
    }

    const QVector<SourceKeys>& keys = m_keys;
    switch (m_sortMode) {
    case 0:
        std::stable_sort(next.begin(), next.end(), [&keys](int a, int b) { return keys.at(a).ts > keys.at(b).ts; });
        break;
    case 1:
        std::stable_sort(next.begin(), next.end(), [&keys](int a, int b) { return keys.at(a).ts < keys.at(b).ts; });
        break;
    case 2: {
        const QVector<int>& rank = titleRanks();
        std::sort(next.begin(), next.end(), [&rank](int a, int b) { return rank.at(a) < rank.at(b); });
        break;
    }
    case 4:
        std::stable_sort(next.begin(), next.end(),
                         [&keys](int a, int b) { return keys.at(a).fileSize < keys.at(b).fileSize; });
        break;
    default:
        std::stable_sort(next.begin(), next.end(),
                         [&keys](int a, int b) { return keys.at(a).fileSize > keys.at(b).fileSize; });
        break;
    }

    beginResetModel();
    m_view = std::move(next);
    endResetModel();
    emit viewChanged();
}

void CloudItemsModel::notifySelectionChanged() {
    if (rowCount() > 0) emit dataChanged(index(0), index(rowCount() - 1), {PickedRole});
    emit selectionChanged();
}

}
