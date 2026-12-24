#pragma once

#include <QElapsedTimer>
#include <QSet>
#include <QString>
#include <QVector>
#include <QtQml/qqmlregistration.h>

#include "models/row_list_model.h"

class QTimer;

namespace Zalos::Core::Call {

struct GroupCallTileItem {
    QString id;
    int sid{0};
    QString name;
    QString avatar;
    bool hasVideo{false};
    bool camOff{false};
    bool shared{false};
    QString memberState;
    bool muted{false};
    int stripIndex{0};
    bool speaking{false};
};

class GroupCallTileModel : public Models::RowListModel {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(int featuredIndex READ featuredIndex NOTIFY featuredChanged FINAL)
    Q_PROPERTY(int featuredSid READ featuredSid NOTIFY featuredChanged FINAL)
    Q_PROPERTY(bool featuredHasVideo READ featuredHasVideo NOTIFY featuredChanged FINAL)
    Q_PROPERTY(QString viewMode READ viewMode NOTIFY layoutChanged FINAL)
    Q_PROPERTY(int pinnedSid READ pinnedSid NOTIFY layoutChanged FINAL)
    Q_PROPERTY(int presenterSid READ presenterSid NOTIFY layoutChanged FINAL)
    Q_PROPERTY(int focusSid READ focusSid NOTIFY layoutChanged FINAL)
    Q_PROPERTY(bool spotlight READ spotlight NOTIFY layoutChanged FINAL)

public:
    enum Roles {
        SidRole = Qt::UserRole + 1,
        NameRole,
        AvatarRole,
        HasVideoRole,
        CamOffRole,
        SharedRole,
        MemberStateRole,
        MutedRole,
        StripIndexRole,
        SpeakingRole
    };

    explicit GroupCallTileModel(QObject* parent = nullptr);

    int featuredIndex() const { return m_featuredIndex; }
    int featuredSid() const { return m_featuredSid; }
    bool featuredHasVideo() const { return m_featuredHasVideo; }
    QString viewMode() const { return m_viewMode; }
    int pinnedSid() const { return m_pinnedSid; }
    int presenterSid() const { return m_presenterSid; }
    int focusSid() const;
    bool spotlight() const { return focusSid() != 0; }

    Q_INVOKABLE void pinTile(int sid);
    Q_INVOKABLE void showAll();
    Q_INVOKABLE void setLayoutMode(const QString& mode);

    void setTiles(QVector<GroupCallTileItem> next);
    void noteSpeaking(int sid, bool on);

signals:
    void featuredChanged();
    void layoutChanged();

private:
    int rowTotal() const override { return int(m_items.size()); }
    const void* rowAt(int row) const override { return &m_items.at(row); }
    std::span<const Models::RowColumn> columns() const override;

    void updateFeatured();
    void applyStripAndLayout();
    void maybeSwitchSpeaker();
    void setSpeakingFlag(int sid, bool on);
    bool hasTile(int sid) const;
    qint64 nowMs() const { return m_clock.elapsed(); }

    QVector<GroupCallTileItem> m_items;
    QString m_viewMode{QStringLiteral("auto")};
    int m_pinnedSid{0};
    int m_presenterSid{0};
    int m_featuredIndex{0};
    int m_featuredSid{0};
    bool m_featuredHasVideo{false};
    QSet<int> m_speakingSids;
    int m_latestSpeakerSid{0};
    qint64 m_latestSpeakStartMs{0};
    int m_speakerFocusSid{0};
    qint64 m_speakerChangeMs{0};
    QElapsedTimer m_clock;
    QTimer* m_speakerTimer{nullptr};
};

}
