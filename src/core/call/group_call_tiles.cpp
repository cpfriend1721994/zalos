#include "group_call_tiles.h"

#include <QTimer>

#include <utility>

namespace Zalos::Core::Call {

namespace {

constexpr qint64 kSpeakerHoldMs = 2000;
constexpr qint64 kSpeakerSwitchGapMs = 3000;

}

GroupCallTileModel::GroupCallTileModel(QObject* parent) : RowListModel(parent) {
    m_clock.start();
    m_speakerChangeMs = -kSpeakerSwitchGapMs;
    m_speakerTimer = new QTimer(this);
    m_speakerTimer->setSingleShot(true);
    connect(m_speakerTimer, &QTimer::timeout, this, [this] { maybeSwitchSpeaker(); });
}

std::span<const Models::RowColumn> GroupCallTileModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&GroupCallTileItem::sid>("sid"),
        Models::column<&GroupCallTileItem::name>("name"),
        Models::column<&GroupCallTileItem::avatar>("avatar"),
        Models::column<&GroupCallTileItem::hasVideo>("hasVideo"),
        Models::column<&GroupCallTileItem::camOff>("camOff"),
        Models::column<&GroupCallTileItem::shared>("shared"),
        Models::column<&GroupCallTileItem::memberState>("memberState"),
        Models::column<&GroupCallTileItem::muted>("muted"),
        Models::column<&GroupCallTileItem::stripIndex>("stripIndex"),
        Models::column<&GroupCallTileItem::speaking>("speaking"),
    };
    return kColumns;
}

int GroupCallTileModel::focusSid() const {
    if (m_viewMode == QLatin1String("spotlight")) return m_pinnedSid;
    if (m_viewMode == QLatin1String("auto")) return m_presenterSid;
    if (m_viewMode == QLatin1String("speaker")) return m_speakerFocusSid;
    return 0;
}

void GroupCallTileModel::setLayoutMode(const QString& mode) {
    if (mode == QLatin1String("grid")) {
        showAll();
        return;
    }
    if (mode != QLatin1String("auto") && mode != QLatin1String("speaker")) return;
    if (m_viewMode == mode && m_pinnedSid == 0) return;
    m_viewMode = mode;
    m_pinnedSid = 0;
    m_speakerFocusSid = 0;
    applyStripAndLayout();
    maybeSwitchSpeaker();
}

void GroupCallTileModel::noteSpeaking(int sid, bool on) {
    if (sid <= 0) return;
    if (m_speakingSids.contains(sid) == on) return;
    if (on) {
        m_speakingSids.insert(sid);
        m_latestSpeakerSid = sid;
        m_latestSpeakStartMs = nowMs();
    } else {
        m_speakingSids.remove(sid);
    }
    setSpeakingFlag(sid, on);
    if (on) maybeSwitchSpeaker();
}

void GroupCallTileModel::setSpeakingFlag(int sid, bool on) {
    for (int row = 0; row < m_items.size(); ++row) {
        if (m_items.at(row).sid != sid) continue;
        if (m_items.at(row).speaking == on) return;
        m_items[row].speaking = on;
        emit dataChanged(index(row), index(row), {SpeakingRole});
        return;
    }
}

bool GroupCallTileModel::hasTile(int sid) const {
    for (const GroupCallTileItem& item : m_items) {
        if (item.sid == sid) return true;
    }
    return false;
}

void GroupCallTileModel::maybeSwitchSpeaker() {
    if (m_viewMode != QLatin1String("speaker")) return;
    const int target = m_latestSpeakerSid;
    if (target <= 0 || target == m_speakerFocusSid || !m_speakingSids.contains(target) || !hasTile(target)) {
        m_speakerTimer->stop();
        return;
    }
    const qint64 now = nowMs();
    const qint64 readyAt = qMax(m_latestSpeakStartMs + kSpeakerHoldMs, m_speakerChangeMs + kSpeakerSwitchGapMs);
    if (now < readyAt) {
        m_speakerTimer->start(static_cast<int>(readyAt - now));
        return;
    }
    m_speakerTimer->stop();
    m_speakerFocusSid = target;
    m_speakerChangeMs = now;
    applyStripAndLayout();
}

void GroupCallTileModel::pinTile(int sid) {
    if (sid == 0) return;
    bool found = false;
    for (const GroupCallTileItem& item : std::as_const(m_items)) {
        if (item.sid == sid) {
            found = true;
            break;
        }
    }
    if (!found) return;
    if (m_viewMode == QLatin1String("spotlight") && m_pinnedSid == sid) return;
    m_pinnedSid = sid;
    m_viewMode = QStringLiteral("spotlight");
    applyStripAndLayout();
}

void GroupCallTileModel::showAll() {
    if (m_viewMode == QLatin1String("grid") && m_pinnedSid == 0) return;
    m_viewMode = QStringLiteral("grid");
    m_pinnedSid = 0;
    applyStripAndLayout();
}

void GroupCallTileModel::applyStripAndLayout() {
    const int curFocusSid = focusSid();
    const bool curSpotlight = (curFocusSid != 0);
    int stripCounter = 0;
    for (int row = 0; row < m_items.size(); ++row) {
        const bool isStrip = curSpotlight && m_items.at(row).sid != curFocusSid;
        const int nextStrip = isStrip ? stripCounter++ : 0;
        if (m_items.at(row).stripIndex != nextStrip) {
            m_items[row].stripIndex = nextStrip;
            emit dataChanged(index(row), index(row), {StripIndexRole});
        }
    }
    emit layoutChanged();
    updateFeatured();
}

void GroupCallTileModel::updateFeatured() {
    int nextIndex = 0;
    int nextSid = 0;
    bool nextHasVideo = false;
    if (!m_items.isEmpty()) {
        const int curFocusSid = focusSid();
        int picked = -1;
        if (curFocusSid != 0) {
            for (int i = 0; i < m_items.size(); ++i) {
                if (m_items.at(i).sid == curFocusSid) {
                    picked = i;
                    break;
                }
            }
        }
        if (picked < 0) {
            for (int i = 0; i < m_items.size(); ++i) {
                if (m_items.at(i).shared) {
                    picked = i;
                    break;
                }
            }
        }
        if (picked < 0) {
            for (int i = 0; i < m_items.size(); ++i) {
                if (m_items.at(i).hasVideo) {
                    picked = i;
                    break;
                }
            }
        }
        if (picked < 0) picked = 0;
        nextIndex = picked;
        nextSid = m_items.at(picked).sid;
        nextHasVideo = m_items.at(picked).hasVideo;
    }
    if (m_featuredIndex == nextIndex && m_featuredSid == nextSid && m_featuredHasVideo == nextHasVideo) return;
    m_featuredIndex = nextIndex;
    m_featuredSid = nextSid;
    m_featuredHasVideo = nextHasVideo;
    emit featuredChanged();
}

void GroupCallTileModel::setTiles(QVector<GroupCallTileItem> next) {
    const QString prevViewMode = m_viewMode;
    const int prevPinnedSid = m_pinnedSid;
    const int prevPresenterSid = m_presenterSid;
    const int prevFocusSid = focusSid();

    int presenter = 0;
    bool pinnedFound = false;
    for (const GroupCallTileItem& item : std::as_const(next)) {
        if (item.shared && presenter == 0) presenter = item.sid;
        if (item.sid == m_pinnedSid) pinnedFound = true;
    }

    if (next.isEmpty()) {
        m_pinnedSid = 0;
        m_viewMode = QStringLiteral("auto");
        m_presenterSid = 0;
        m_speakerTimer->stop();
    } else {
        if (presenter != 0 && presenter != m_presenterSid) {
            m_pinnedSid = 0;
            m_viewMode = QStringLiteral("auto");
        }
        m_presenterSid = presenter;
        if (!pinnedFound && m_pinnedSid != 0) {
            m_pinnedSid = 0;
            m_viewMode = QStringLiteral("auto");
        }
    }

    QSet<int> present;
    for (const GroupCallTileItem& item : std::as_const(next)) present.insert(item.sid);
    QSet<int> speaking;
    for (const int sid : std::as_const(m_speakingSids)) {
        if (present.contains(sid)) speaking.insert(sid);
    }
    m_speakingSids = std::move(speaking);
    if (!present.contains(m_latestSpeakerSid)) m_latestSpeakerSid = 0;
    if (!present.contains(m_speakerFocusSid)) m_speakerFocusSid = 0;
    for (GroupCallTileItem& item : next) item.speaking = m_speakingSids.contains(item.sid);

    const int curFocusSid = focusSid();
    const bool curSpotlight = (curFocusSid != 0);
    int stripCounter = 0;
    for (GroupCallTileItem& item : next) {
        const bool isStrip = curSpotlight && item.sid != curFocusSid;
        item.stripIndex = isStrip ? stripCounter++ : 0;
    }

    applyRows(m_items, std::move(next));
    if (prevViewMode != m_viewMode || prevPinnedSid != m_pinnedSid
        || prevPresenterSid != m_presenterSid || prevFocusSid != curFocusSid) {
        emit layoutChanged();
    }
    maybeSwitchSpeaker();
    updateFeatured();
}

}
