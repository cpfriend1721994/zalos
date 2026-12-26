#pragma once

#include "base/wheel_steps.h"
#include "views/view_list_pool.h"

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QQmlListProperty>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include "models/row_list_model.h"

namespace Zalos::Core::Views {

class EmojiCellView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString glyph READ glyph NOTIFY changed FINAL)
    Q_PROPERTY(QString code READ code NOTIFY changed FINAL)
    Q_PROPERTY(QString insertText READ insertText NOTIFY changed FINAL)
    Q_PROPERTY(QString icon READ icon NOTIFY changed FINAL)

public:
    explicit EmojiCellView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString glyph() const { return m_glyph; }
    QString code() const { return m_code; }
    QString insertText() const { return m_insertText; }
    QString icon() const { return m_icon; }

signals:
    void changed();

private:
    QString m_glyph;
    QString m_code;
    QString m_insertText;
    QString m_icon;
};

class EmojiRowView : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool isHeader READ isHeader NOTIFY changed FINAL)
    Q_PROPERTY(QString nameVi READ nameVi NOTIFY changed FINAL)
    Q_PROPERTY(QString nameEn READ nameEn NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::EmojiCellView> cells READ cells NOTIFY changed FINAL)

public:
    explicit EmojiRowView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    bool isHeader() const { return m_isHeader; }
    QString nameVi() const { return m_nameVi; }
    QString nameEn() const { return m_nameEn; }
    QQmlListProperty<EmojiCellView> cells();
    int cellCount() const { return static_cast<int>(m_cells.size()); }
    QString insertTextAt(int col) const;

signals:
    void changed();

private:
    bool m_isHeader{false};
    QString m_nameVi;
    QString m_nameEn;
    PooledList<EmojiCellView> m_cells;
};

class EmojiRowList : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList source READ source WRITE setSource NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::EmojiRowView> rows READ rows NOTIFY changed FINAL)

public:
    explicit EmojiRowList(QObject* parent = nullptr);
    QVariantList source() const { return m_source; }
    void setSource(const QVariantList& value);
    QQmlListProperty<EmojiRowView> rows();
    Q_INVOKABLE int cellCountAt(int row) const;
    Q_INVOKABLE QString insertTextAt(int row, int col) const;
    Q_INVOKABLE int nextContentRow(int start, int step) const;

signals:
    void changed();

private:
    QVariantList m_source;
    PooledList<EmojiRowView> m_rows;
};

class StickerCategoryView : public QObject {
    Q_OBJECT
    Q_PROPERTY(int packId READ packId NOTIFY changed FINAL)
    Q_PROPERTY(QString iconUrl READ iconUrl NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)

public:
    explicit StickerCategoryView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    int packId() const { return m_packId; }
    QString iconUrl() const { return m_iconUrl; }
    QString name() const { return m_name; }

signals:
    void changed();

private:
    int m_packId{-1};
    QString m_iconUrl;
    QString m_name;
};

class StickerCategoryList : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList source READ source WRITE setSource NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::StickerCategoryView> categories READ categories NOTIFY changed FINAL)

public:
    explicit StickerCategoryList(QObject* parent = nullptr);
    QVariantList source() const { return m_source; }
    void setSource(const QVariantList& value);
    QQmlListProperty<StickerCategoryView> categories();

signals:
    void changed();

private:
    QVariantList m_source;
    PooledList<StickerCategoryView> m_categories;
};

class StickerInfoView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariant source READ source WRITE setSource NOTIFY changed FINAL)
    Q_PROPERTY(QString url READ url NOTIFY changed FINAL)
    Q_PROPERTY(QString animatedUrl READ animatedUrl NOTIFY changed FINAL)
    Q_PROPERTY(QString spriteUrl READ spriteUrl NOTIFY changed FINAL)
    Q_PROPERTY(int frames READ frames NOTIFY changed FINAL)
    Q_PROPERTY(int duration READ duration NOTIFY changed FINAL)

public:
    explicit StickerInfoView(QObject* parent = nullptr);
    QVariant source() const { return m_source; }
    void setSource(const QVariant& value);
    QString url() const { return m_url; }
    QString animatedUrl() const { return m_animatedUrl; }
    QString spriteUrl() const { return m_spriteUrl; }
    int frames() const { return m_frames; }
    int duration() const { return m_duration; }

signals:
    void changed();

private:
    QVariant m_source;
    QString m_url;
    QString m_animatedUrl;
    QString m_spriteUrl;
    int m_frames{1};
    int m_duration{100};
};

class ImageViewerEntry : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString url READ url NOTIFY changed FINAL)
    Q_PROPERTY(QString thumb READ thumb NOTIFY changed FINAL)
    Q_PROPERTY(bool isVideo READ isVideo NOTIFY changed FINAL)
    Q_PROPERTY(bool isAnimated READ isAnimated NOTIFY changed FINAL)
    Q_PROPERTY(QString senderName READ senderName NOTIFY changed FINAL)
    Q_PROPERTY(bool isMine READ isMine NOTIFY changed FINAL)
    Q_PROPERTY(double ts READ ts NOTIFY changed FINAL)

public:
    explicit ImageViewerEntry(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString url() const { return m_url; }
    QString thumb() const { return m_thumb; }
    bool isVideo() const { return m_isVideo; }
    bool isAnimated() const { return m_isAnimated; }
    QString senderName() const { return m_senderName; }
    bool isMine() const { return m_isMine; }
    double ts() const { return m_ts; }

signals:
    void changed();

private:
    QString m_url;
    QString m_thumb;
    bool m_isVideo{false};
    bool m_isAnimated{false};
    QString m_senderName;
    bool m_isMine{false};
    double m_ts{0.0};
};

class ImageViewerEntries : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)

public:
    explicit ImageViewerEntries(QObject* parent = nullptr);
    QVariantList items() const;
    int count() const { return static_cast<int>(m_items.size()); }
    Q_INVOKABLE Zalos::Core::Views::ImageViewerEntry* at(int index) const;
    Q_INVOKABLE QVariantList saveItems(const QList<int>& indexes) const;
    Q_INVOKABLE void assign(const QVariant& list);
    Q_INVOKABLE void assignDrawing(const QString& url);
    Q_INVOKABLE void clear();

signals:
    void changed();

private:
    PooledList<ImageViewerEntry> m_items;
};

class ImageViewerState : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool open READ isOpen NOTIFY openChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::ImageViewerEntries* entries READ entries CONSTANT FINAL)
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged FINAL)
    Q_PROPERTY(int index READ index WRITE setIndex NOTIFY indexChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(QString currentUrl READ currentUrl NOTIFY currentUrlChanged FINAL)
    Q_PROPERTY(QString currentSenderName READ currentSenderName NOTIFY currentSenderNameChanged FINAL)
    Q_PROPERTY(bool currentIsMine READ currentIsMine NOTIFY currentIsMineChanged FINAL)
    Q_PROPERTY(double currentTs READ currentTs NOTIFY currentTsChanged FINAL)
    Q_PROPERTY(bool currentIsVideo READ currentIsVideo NOTIFY currentIsVideoChanged FINAL)
    Q_PROPERTY(bool currentIsAnimated READ currentIsAnimated NOTIFY currentIsAnimatedChanged FINAL)
    Q_PROPERTY(bool selectionMode READ selectionMode NOTIFY selectionModeChanged FINAL)
    Q_PROPERTY(bool composing READ composing NOTIFY composingChanged FINAL)
    Q_PROPERTY(QString draftUrl READ draftUrl NOTIFY draftUrlChanged FINAL)
    Q_PROPERTY(QList<int> selectedIndexes READ selectedIndexes NOTIFY selectedIndexesChanged FINAL)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectedIndexesChanged FINAL)

public:
    static constexpr qint64 kSwipeStepMs = 250;

    explicit ImageViewerState(QObject* parent = nullptr);
    bool isOpen() const { return m_open; }
    ImageViewerEntries* entries() const { return m_entries; }
    QVariantList items() const { return m_entries->items(); }
    int index() const { return m_index; }
    void setIndex(int value);
    int count() const { return m_count; }
    QString currentUrl() const { return m_currentUrl; }
    QString currentSenderName() const { return m_currentSenderName; }
    bool currentIsMine() const { return m_currentIsMine; }
    double currentTs() const { return m_currentTs; }
    bool currentIsVideo() const { return m_currentIsVideo; }
    bool currentIsAnimated() const { return m_currentIsAnimated; }
    bool selectionMode() const { return m_selectionMode; }
    bool composing() const { return m_composing; }
    QString draftUrl() const { return m_draftUrl; }
    QList<int> selectedIndexes() const { return m_selectedIndexes; }
    int selectedCount() const { return static_cast<int>(m_selectedIndexes.size()); }

    Q_INVOKABLE int wheelStep(int angle, int pixel, int phase);
    Q_INVOKABLE bool isSelected(int row) const;
    Q_INVOKABLE void toggleSelected(int row);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void setSelectionMode(bool on);
    Q_INVOKABLE void setComposingBackground(const QString& url);
    Q_INVOKABLE void openDrawing(const QString& blankUrl);
    Q_INVOKABLE void show(const QVariant& list, int start);
    Q_INVOKABLE void showDraft(const QString& url);
    Q_INVOKABLE void close();

signals:
    void openChanged();
    void itemsChanged();
    void indexChanged();
    void countChanged();
    void currentUrlChanged();
    void currentSenderNameChanged();
    void currentIsMineChanged();
    void currentTsChanged();
    void currentIsVideoChanged();
    void currentIsAnimatedChanged();
    void selectionModeChanged();
    void composingChanged();
    void draftUrlChanged();
    void selectedIndexesChanged();
    void drawingReady(const QString& filePath);

private:
    void showAt(int start);
    void syncCurrent();
    void setOpen(bool value);
    void setComposing(bool value);
    void setDraftUrl(const QString& value);
    void setSelectedIndexes(const QList<int>& value);
    void setCurrentUrl(const QString& value);
    void setCurrentSenderName(const QString& value);
    void setCurrentIsMine(bool value);
    void setCurrentTs(double value);
    void setCurrentIsVideo(bool value);
    void setCurrentIsAnimated(bool value);

    ImageViewerEntries* m_entries;
    WheelSteps m_wheel{kSwipeStepMs};
    QList<int> m_selectedIndexes;
    QString m_currentUrl;
    QString m_currentSenderName;
    QString m_draftUrl;
    double m_currentTs{0.0};
    int m_index{0};
    int m_count{0};
    bool m_open{false};
    bool m_currentIsMine{false};
    bool m_currentIsVideo{false};
    bool m_currentIsAnimated{false};
    bool m_selectionMode{false};
    bool m_composing{false};
};

class AnnotationStroke : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString type READ type NOTIFY changed FINAL)
    Q_PROPERTY(QString color READ color NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(int pointCount READ pointCount NOTIFY changed FINAL)
    Q_PROPERTY(qreal x READ x NOTIFY changed FINAL)
    Q_PROPERTY(qreal y READ y NOTIFY changed FINAL)
    Q_PROPERTY(qreal w READ w NOTIFY changed FINAL)
    Q_PROPERTY(qreal h READ h NOTIFY changed FINAL)
    Q_PROPERTY(qreal x1 READ x1 NOTIFY changed FINAL)
    Q_PROPERTY(qreal y1 READ y1 NOTIFY changed FINAL)
    Q_PROPERTY(qreal x2 READ x2 NOTIFY changed FINAL)
    Q_PROPERTY(qreal y2 READ y2 NOTIFY changed FINAL)

public:
    explicit AnnotationStroke(QObject* parent = nullptr);
    void start(const QString& type, const QString& color, qreal posX, qreal posY);
    void startText(const QString& color, const QString& text, qreal posX, qreal posY);
    QString type() const { return m_type; }
    QString color() const { return m_color; }
    QString text() const { return m_text; }
    int pointCount() const { return static_cast<int>(m_points.size()); }
    qreal x() const { return m_x; }
    qreal y() const { return m_y; }
    qreal w() const { return m_w; }
    qreal h() const { return m_h; }
    qreal x1() const { return m_x1; }
    qreal y1() const { return m_y1; }
    qreal x2() const { return m_x2; }
    qreal y2() const { return m_y2; }
    Q_INVOKABLE qreal pointX(int index) const { return m_points.value(index).x(); }
    Q_INVOKABLE qreal pointY(int index) const { return m_points.value(index).y(); }
    Q_INVOKABLE void addPoint(qreal posX, qreal posY);
    Q_INVOKABLE void dragRect(qreal posX, qreal posY);
    Q_INVOKABLE void dragArrow(qreal posX, qreal posY);

signals:
    void changed();

private:
    QString m_type;
    QString m_color;
    QString m_text;
    QList<QPointF> m_points;
    qreal m_startX{0.0};
    qreal m_startY{0.0};
    qreal m_x{0.0};
    qreal m_y{0.0};
    qreal m_w{0.0};
    qreal m_h{0.0};
    qreal m_x1{0.0};
    qreal m_y1{0.0};
    qreal m_x2{0.0};
    qreal m_y2{0.0};
};

class AnnotationStrokes : public QObject {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)

public:
    explicit AnnotationStrokes(QObject* parent = nullptr);
    int count() const { return static_cast<int>(m_strokes.size()); }
    Q_INVOKABLE Zalos::Core::Views::AnnotationStroke* at(int index) const;
    Q_INVOKABLE Zalos::Core::Views::AnnotationStroke* startStroke(const QString& type, const QString& color, qreal posX, qreal posY);
    Q_INVOKABLE void appendText(const QString& color, const QString& text, qreal posX, qreal posY);
    Q_INVOKABLE void append(Zalos::Core::Views::AnnotationStroke* stroke);
    Q_INVOKABLE void removeLast();
    Q_INVOKABLE void clear();

signals:
    void changed();

private:
    PooledList<AnnotationStroke> m_strokes;
};

class GifGridModel : public Models::RowListModel {
    Q_OBJECT
    Q_PROPERTY(QVariantList source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)

public:
    enum Role {
        GifIdRole = Qt::UserRole + 1,
        PreviewRole,
        UrlRole,
        GifWidthRole,
        GifHeightRole,
    };

    explicit GifGridModel(QObject* parent = nullptr);

    QVariantList source() const { return m_source; }
    void setSource(const QVariantList& value);
    bool active() const { return m_active; }
    void setActive(bool active);

signals:
    void sourceChanged();
    void activeChanged();

private:
    int rowTotal() const override { return m_active ? int(m_items.size()) : 0; }
    const void* rowAt(int row) const override { return &m_items.at(row); }
    std::span<const Models::RowColumn> columns() const override;

    struct Entry {
        QString gifId;
        QString preview;
        QString url;
        int width{0};
        int height{0};
    };

    QVariantList m_source;
    QList<Entry> m_items;
    bool m_active{true};
};

class StickerGridModel : public Models::RowListModel {
    Q_OBJECT
    Q_PROPERTY(QVariantList source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)

public:
    enum Role {
        StickerIdRole = Qt::UserRole + 1,
        CateIdRole,
        StickerTypeRole,
        UrlRole,
        AnimatedUrlRole,
        SpriteUrlRole,
        FramesRole,
        DurationRole,
        StickerTextRole,
        StickerDataRole,
    };

    explicit StickerGridModel(QObject* parent = nullptr);

    QVariantList source() const { return m_source; }
    void setSource(const QVariantList& value);
    bool active() const { return m_active; }
    void setActive(bool active);

signals:
    void sourceChanged();
    void activeChanged();

private:
    int rowTotal() const override { return m_active ? int(m_items.size()) : 0; }
    const void* rowAt(int row) const override { return &m_items.at(row); }
    std::span<const Models::RowColumn> columns() const override;

    struct Entry {
        QString stickerId;
        int cateId{0};
        int stickerType{0};
        QString url;
        QString animatedUrl;
        QString spriteUrl;
        int frames{1};
        int duration{100};
        QString stickerText;
        QVariantMap raw;
    };

    QVariantList m_source;
    QList<Entry> m_items;
    bool m_active{true};
};

class KikiChatModel : public Models::RowListModel {
    Q_OBJECT

public:
    enum Role {
        IsUserRole = Qt::UserRole + 1,
        TextRole,
        IsNoticeRole,
        TemplateTitleRole,
    };

    explicit KikiChatModel(QObject* parent = nullptr);

    Q_INVOKABLE void clear();

private:
    int rowTotal() const override { return int(m_entries.size()); }
    const void* rowAt(int row) const override { return &m_entries.at(row); }
    std::span<const Models::RowColumn> columns() const override;

    struct Entry {
        bool isUser{false};
        QString text;
        bool isNotice{false};
        QString templateTitle;
    };

    QList<Entry> m_entries;
};

class ChatSearchHitModel : public Models::RowListModel {
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
    Q_PROPERTY(QStringList msgIds READ msgIds NOTIFY hitsChanged FINAL)

public:
    enum Role {
        MsgIdRole = Qt::UserRole + 1,
        AvatarRole,
        SenderNameRole,
        TextRole,
        TsRole,
    };

    explicit ChatSearchHitModel(QObject* parent = nullptr);

    bool active() const { return m_active; }
    void setActive(bool active);
    QStringList msgIds() const { return m_msgIds; }
    Q_INVOKABLE void setHitsReversed(const QVariantList& hits);
    Q_INVOKABLE void clear();

signals:
    void activeChanged();
    void hitsChanged();

private:
    int rowTotal() const override { return m_active ? int(m_hits.size()) : 0; }
    const void* rowAt(int row) const override { return &m_hits.at(row); }
    std::span<const Models::RowColumn> columns() const override;

    struct Entry {
        QString msgId;
        QString avatar;
        QString senderName;
        QString text;
        qreal ts{0.0};
    };

    QList<Entry> m_hits;
    QStringList m_msgIds;
    bool m_active{false};
};

}
