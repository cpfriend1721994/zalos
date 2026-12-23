#pragma once

#include "views/view_list_pool.h"

#include <QList>
#include <QMetaType>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Views {

class StickerEntryView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString id READ id NOTIFY changed FINAL)
    Q_PROPERTY(qint64 numericId READ numericId NOTIFY changed FINAL)
    Q_PROPERTY(qint64 cateId READ cateId NOTIFY changed FINAL)
    Q_PROPERTY(int type READ type NOTIFY changed FINAL)
    Q_PROPERTY(QString url READ url NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)

public:
    explicit StickerEntryView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString id() const { return m_id; }
    qint64 numericId() const { return m_numericId; }
    qint64 cateId() const { return m_cateId; }
    int type() const { return m_type; }
    QString url() const { return m_url; }
    QString name() const { return m_name; }

signals:
    void changed();

private:
    QString m_id;
    qint64 m_numericId{0};
    qint64 m_cateId{0};
    int m_type{0};
    QString m_url;
    QString m_name;
};

class MediaTileView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariant source READ source WRITE setSource NOTIFY changed FINAL)
    Q_PROPERTY(QString msgId READ msgId NOTIFY changed FINAL)
    Q_PROPERTY(QString messageType READ messageType NOTIFY changed FINAL)
    Q_PROPERTY(QString mediaUrl READ mediaUrl NOTIFY changed FINAL)
    Q_PROPERTY(QString animatedUrl READ animatedUrl NOTIFY changed FINAL)
    Q_PROPERTY(QString href READ href NOTIFY changed FINAL)
    Q_PROPERTY(bool isSticker READ isSticker NOTIFY changed FINAL)
    Q_PROPERTY(bool isMine READ isMine NOTIFY changed FINAL)
    Q_PROPERTY(QString senderName READ senderName NOTIFY changed FINAL)
    Q_PROPERTY(double ts READ ts NOTIFY changed FINAL)
    Q_PROPERTY(QVariant stickerInfo READ stickerInfo NOTIFY changed FINAL)
    Q_PROPERTY(QVariantMap menuInfo READ menuInfo NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList viewerItems READ viewerItems NOTIFY changed FINAL)

public:
    explicit MediaTileView(QObject* parent = nullptr);
    QVariant source() const { return m_source; }
    void setSource(const QVariant& value);
    QString msgId() const { return m_msgId; }
    QString messageType() const { return m_messageType; }
    QString mediaUrl() const { return m_mediaUrl; }
    QString animatedUrl() const { return m_animatedUrl; }
    QString href() const { return m_href; }
    bool isSticker() const { return m_isSticker; }
    bool isMine() const { return m_isMine; }
    QString senderName() const { return m_senderName; }
    double ts() const { return m_ts; }
    QVariant stickerInfo() const { return m_stickerInfo; }
    QVariantMap menuInfo() const;
    QVariantList viewerItems() const;

signals:
    void changed();

private:
    QVariant m_source;
    QString m_msgId;
    QString m_messageType;
    QString m_mediaUrl;
    QString m_animatedUrl;
    QString m_href;
    bool m_isSticker{false};
    bool m_isMine{false};
    QString m_senderName;
    double m_ts{0.0};
    QVariant m_stickerInfo;
};

struct MediaRunCell {
    Q_GADGET
    Q_PROPERTY(qreal x MEMBER x CONSTANT)
    Q_PROPERTY(qreal y MEMBER y CONSTANT)
    Q_PROPERTY(qreal width MEMBER width CONSTANT)
    Q_PROPERTY(qreal height MEMBER height CONSTANT)
    Q_PROPERTY(Zalos::Core::Views::MediaTileView* tile MEMBER tile CONSTANT)

public:
    qreal x{0.0};
    qreal y{0.0};
    qreal width{0.0};
    qreal height{0.0};
    MediaTileView* tile{nullptr};
    friend bool operator==(const MediaRunCell&, const MediaRunCell&) = default;
};

struct MediaRunLayout {
    Q_GADGET
    Q_PROPERTY(qreal width MEMBER width CONSTANT)
    Q_PROPERTY(qreal height MEMBER height CONSTANT)
    Q_PROPERTY(QList<Zalos::Core::Views::MediaRunCell> cells MEMBER cells CONSTANT)

public:
    qreal width{0.0};
    qreal height{0.0};
    QList<MediaRunCell> cells;
    friend bool operator==(const MediaRunLayout&, const MediaRunLayout&) = default;
};

class MediaRunView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariant source READ source WRITE setSource NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList tiles READ tiles NOTIFY changed FINAL)

public:
    explicit MediaRunView(QObject* parent = nullptr);
    QVariant source() const { return m_source; }
    void setSource(const QVariant& value);
    int count() const { return static_cast<int>(m_tiles.size()); }
    int revision() const { return m_revision; }
    QVariantList tiles() const;
    Q_INVOKABLE Zalos::Core::Views::MediaRunLayout flatLayoutRun(qreal availableWidth, qreal maxHeight,
                                                                 bool bubbleRight = false, int revision = 0) const;

signals:
    void changed();

private:
    QVariant m_source;
    int m_revision{0};
    PooledList<MediaTileView> m_tiles;
};

class MediaRunLayoutBox : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Views::MediaRunView* run READ run WRITE setRun NOTIFY changed FINAL)
    Q_PROPERTY(qreal availableWidth READ availableWidth WRITE setAvailableWidth NOTIFY changed FINAL)
    Q_PROPERTY(qreal maxHeight READ maxHeight WRITE setMaxHeight NOTIFY changed FINAL)
    Q_PROPERTY(bool bubbleRight READ bubbleRight WRITE setBubbleRight NOTIFY changed FINAL)
    Q_PROPERTY(int revision READ revision WRITE setRevision NOTIFY changed FINAL)
    Q_PROPERTY(qreal width READ width NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal height READ height NOTIFY layoutChanged FINAL)
    Q_PROPERTY(QList<Zalos::Core::Views::MediaRunCell> cells READ cells NOTIFY layoutChanged FINAL)

public:
    explicit MediaRunLayoutBox(QObject* parent = nullptr);
    MediaRunView* run() const { return m_run.data(); }
    void setRun(MediaRunView* value);
    qreal availableWidth() const { return m_availableWidth; }
    void setAvailableWidth(qreal value);
    qreal maxHeight() const { return m_maxHeight; }
    void setMaxHeight(qreal value);
    bool bubbleRight() const { return m_bubbleRight; }
    void setBubbleRight(bool value);
    int revision() const { return m_revision; }
    void setRevision(int value);
    qreal width() const { return m_layout.width; }
    qreal height() const { return m_layout.height; }
    QList<MediaRunCell> cells() const { return m_layout.cells; }

signals:
    void changed();
    void layoutChanged();

private:
    void recompute();

    QPointer<MediaRunView> m_run;
    qreal m_availableWidth{0.0};
    qreal m_maxHeight{0.0};
    bool m_bubbleRight{false};
    int m_revision{0};
    MediaRunLayout m_layout;
};

class MessageExtraView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariant source READ source WRITE setSource NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList fallbackStickers READ fallbackStickers WRITE setFallbackStickers NOTIFY changed FINAL)
    Q_PROPERTY(bool hasAnimatedUrl READ hasAnimatedUrl NOTIFY changed FINAL)
    Q_PROPERTY(QString animatedUrl READ animatedUrl NOTIFY changed FINAL)
    Q_PROPERTY(bool hasReminderEvent READ hasReminderEvent NOTIFY changed FINAL)
    Q_PROPERTY(QString reminderEventId READ reminderEventId NOTIFY changed FINAL)
    Q_PROPERTY(int urgency READ urgency NOTIFY changed FINAL)
    Q_PROPERTY(qreal mediaWidth READ mediaWidth NOTIFY changed FINAL)
    Q_PROPERTY(qreal mediaHeight READ mediaHeight NOTIFY changed FINAL)
    Q_PROPERTY(QString recall READ recall NOTIFY changed FINAL)
    Q_PROPERTY(QVariant stickerInfo READ stickerInfo NOTIFY changed FINAL)
    Q_PROPERTY(bool suggestStickers READ suggestStickers NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList stickers READ stickers NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList stickerViews READ stickerViews NOTIFY changed FINAL)
    Q_PROPERTY(int stickerCount READ stickerCount NOTIFY changed FINAL)
    Q_PROPERTY(QString desc READ desc NOTIFY changed FINAL)
    Q_PROPERTY(int waveCount READ waveCount NOTIFY changed FINAL)
    Q_PROPERTY(int waveNameCount READ waveNameCount NOTIFY changed FINAL)
    Q_PROPERTY(QString sharedMsgId READ sharedMsgId NOTIFY changed FINAL)
    Q_PROPERTY(QString sharedConvId READ sharedConvId NOTIFY changed FINAL)
    Q_PROPERTY(QString sharedConvName READ sharedConvName NOTIFY changed FINAL)
    Q_PROPERTY(QString sharedName READ sharedName NOTIFY changed FINAL)
    Q_PROPERTY(QString sharedAvatar READ sharedAvatar NOTIFY changed FINAL)
    Q_PROPERTY(QString callDuration READ callDuration NOTIFY changed FINAL)
    Q_PROPERTY(bool callMissed READ callMissed NOTIFY changed FINAL)
    Q_PROPERTY(bool callVideo READ callVideo NOTIFY changed FINAL)
    Q_PROPERTY(bool callGroup READ callGroup NOTIFY changed FINAL)
    Q_PROPERTY(bool callJoinable READ callJoinable NOTIFY changed FINAL)
    Q_PROPERTY(bool callJoinVideo READ callJoinVideo NOTIFY changed FINAL)
    Q_PROPERTY(QString callId READ callId NOTIFY changed FINAL)
    Q_PROPERTY(QString callHostId READ callHostId NOTIFY changed FINAL)
    Q_PROPERTY(QString bankName READ bankName NOTIFY changed FINAL)
    Q_PROPERTY(int bankBin READ bankBin NOTIFY changed FINAL)
    Q_PROPERTY(QString bankAccount READ bankAccount NOTIFY changed FINAL)
    Q_PROPERTY(QString bankHolder READ bankHolder NOTIFY changed FINAL)
    Q_PROPERTY(QString bankDesc READ bankDesc NOTIFY changed FINAL)
    Q_PROPERTY(QString contactUid READ contactUid NOTIFY changed FINAL)
    Q_PROPERTY(QString contactPhone READ contactPhone NOTIFY changed FINAL)
    Q_PROPERTY(bool contactOfficial READ contactOfficial NOTIFY changed FINAL)
    Q_PROPERTY(QString linkDesc READ linkDesc NOTIFY changed FINAL)
    Q_PROPERTY(QString linkDomain READ linkDomain NOTIFY changed FINAL)
    Q_PROPERTY(QString linkTitle READ linkTitle NOTIFY changed FINAL)
    Q_PROPERTY(bool hasCoords READ hasCoords NOTIFY changed FINAL)
    Q_PROPERTY(qreal lat READ lat NOTIFY changed FINAL)
    Q_PROPERTY(qreal lng READ lng NOTIFY changed FINAL)
    Q_PROPERTY(QString locationDesc READ locationDesc NOTIFY changed FINAL)
    Q_PROPERTY(QString locationCoords READ locationCoords NOTIFY changed FINAL)
    Q_PROPERTY(qreal voiceDurationMs READ voiceDurationMs NOTIFY changed FINAL)
    Q_PROPERTY(QString pollTextVi READ pollTextVi NOTIFY changed FINAL)
    Q_PROPERTY(QString pollTextEn READ pollTextEn NOTIFY changed FINAL)
    Q_PROPERTY(bool pollAnonActor READ pollAnonActor NOTIFY changed FINAL)

public:
    explicit MessageExtraView(QObject* parent = nullptr);
    QVariant source() const { return m_source; }
    void setSource(const QVariant& value);
    QVariantList fallbackStickers() const { return m_fallbackStickers; }
    void setFallbackStickers(const QVariantList& value);
    bool hasAnimatedUrl() const { return m_hasAnimatedUrl; }
    QString animatedUrl() const { return m_animatedUrl; }
    bool hasReminderEvent() const { return m_hasReminderEvent; }
    QString reminderEventId() const { return m_reminderEventId; }
    int urgency() const { return m_urgency; }
    qreal mediaWidth() const { return m_mediaWidth; }
    qreal mediaHeight() const { return m_mediaHeight; }
    QString recall() const { return m_recall; }
    QVariant stickerInfo() const { return m_stickerInfo; }
    bool suggestStickers() const { return m_suggestStickers; }
    QVariantList stickers() const { return m_stickers; }
    QVariantList stickerViews() const;
    int stickerCount() const { return static_cast<int>(m_stickers.size()); }
    QString desc() const { return m_desc; }
    QString callDuration() const { return m_map.value(QStringLiteral("duration")).toString(); }
    bool callMissed() const { return m_map.value(QStringLiteral("missed")).toBool(); }
    bool callVideo() const { return m_map.value(QStringLiteral("video")).toBool(); }
    bool callGroup() const { return m_map.value(QStringLiteral("group")).toBool(); }
    bool callJoinable() const { return m_map.value(QStringLiteral("joinable")).toBool(); }
    bool callJoinVideo() const { return m_map.value(QStringLiteral("joinVideo")).toBool(); }
    QString callId() const { return m_map.value(QStringLiteral("callId")).toString(); }
    QString callHostId() const { return m_map.value(QStringLiteral("hostId")).toString(); }
    QString bankName() const { return m_map.value(QStringLiteral("bankName")).toString(); }
    int bankBin() const { return m_map.value(QStringLiteral("binBank")).toInt(); }
    QString bankAccount() const { return m_map.value(QStringLiteral("accountNumber")).toString(); }
    QString bankHolder() const { return m_map.value(QStringLiteral("accountHolder")).toString(); }
    QString bankDesc() const { return m_map.value(QStringLiteral("desc")).toString(); }
    QString contactUid() const { return m_map.value(QStringLiteral("uid")).toString(); }
    QString contactPhone() const { return m_map.value(QStringLiteral("phone")).toString(); }
    bool contactOfficial() const { return m_map.value(QStringLiteral("official")).toBool(); }
    QString linkDesc() const { return m_map.value(QStringLiteral("desc")).toString(); }
    QString linkDomain() const { return m_map.value(QStringLiteral("domain")).toString(); }
    QString linkTitle() const { return m_map.value(QStringLiteral("linkTitle")).toString(); }
    bool hasCoords() const { return m_map.value(QStringLiteral("hasCoords")).toBool(); }
    qreal lat() const { return m_map.value(QStringLiteral("lat")).toDouble(); }
    qreal lng() const { return m_map.value(QStringLiteral("lng")).toDouble(); }
    QString locationDesc() const { return m_map.value(QStringLiteral("desc")).toString(); }
    QString locationCoords() const { return m_map.value(QStringLiteral("coords")).toString(); }
    qreal voiceDurationMs() const { return m_map.value(QStringLiteral("durationMs")).toDouble(); }
    QString pollTextVi() const { return m_map.value(QStringLiteral("pollTextVi")).toString(); }
    QString pollTextEn() const { return m_map.value(QStringLiteral("pollTextEn")).toString(); }
    bool pollAnonActor() const { return m_map.value(QStringLiteral("pollAnonActor")).toBool(); }
    int waveCount() const { return static_cast<int>(m_waveIds.size()); }
    int waveNameCount() const { return static_cast<int>(m_waveNames.size()); }
    QString sharedMsgId() const { return m_sharedMsgId; }
    QString sharedConvId() const { return m_sharedConvId; }
    QString sharedConvName() const { return m_sharedConvName; }
    QString sharedName() const { return m_sharedName; }
    QString sharedAvatar() const { return m_sharedAvatar; }
    Q_INVOKABLE QString waveText() const;
    Q_INVOKABLE QVariantList waveMentions() const;

signals:
    void changed();

private:
    void refresh();
    void buildWave(QString& text, QVariantList& mentions) const;

    QVariant m_source;
    QVariantList m_fallbackStickers;
    bool m_hasAnimatedUrl{false};
    QString m_animatedUrl;
    bool m_hasReminderEvent{false};
    QString m_reminderEventId;
    int m_urgency{0};
    qreal m_mediaWidth{0.0};
    qreal m_mediaHeight{0.0};
    QString m_recall;
    QVariant m_stickerInfo;
    bool m_suggestStickers{false};
    QVariantList m_waveIds;
    QVariantList m_waveNames;
    QVariantList m_stickers;
    PooledList<StickerEntryView> m_stickerViews;
    QString m_desc;
    QString m_sharedMsgId;
    QString m_sharedConvId;
    QString m_sharedConvName;
    QString m_sharedName;
    QString m_sharedAvatar;
    QVariantMap m_map;
};

}

Q_DECLARE_METATYPE(Zalos::Core::Views::MediaRunCell)
Q_DECLARE_METATYPE(Zalos::Core::Views::MediaRunLayout)
