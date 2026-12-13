#pragma once

#include "views/view_list_pool.h"

#include <QList>
#include <QObject>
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

class MediaRunView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariant source READ source WRITE setSource NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(qreal baseWidth READ baseWidth NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList tiles READ tiles NOTIFY changed FINAL)

public:
    explicit MediaRunView(QObject* parent = nullptr);
    QVariant source() const { return m_source; }
    void setSource(const QVariant& value);
    int count() const { return static_cast<int>(m_tiles.size()); }
    qreal baseWidth() const;
    QVariantList tiles() const;

signals:
    void changed();

private:
    QVariant m_source;
    PooledList<MediaTileView> m_tiles;
};

class MessageExtraView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariant source READ source WRITE setSource NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList fallbackStickers READ fallbackStickers WRITE setFallbackStickers NOTIFY changed FINAL)
    Q_PROPERTY(bool hasAnimatedUrl READ hasAnimatedUrl NOTIFY changed FINAL)
    Q_PROPERTY(QString animatedUrl READ animatedUrl NOTIFY changed FINAL)
    Q_PROPERTY(bool hasReminderEvent READ hasReminderEvent NOTIFY changed FINAL)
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

public:
    explicit MessageExtraView(QObject* parent = nullptr);
    QVariant source() const { return m_source; }
    void setSource(const QVariant& value);
    QVariantList fallbackStickers() const { return m_fallbackStickers; }
    void setFallbackStickers(const QVariantList& value);
    bool hasAnimatedUrl() const { return m_hasAnimatedUrl; }
    QString animatedUrl() const { return m_animatedUrl; }
    bool hasReminderEvent() const { return m_hasReminderEvent; }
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
};

}
