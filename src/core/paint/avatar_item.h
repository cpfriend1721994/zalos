#pragma once

#include "drawn_item.h"
#include "scene_paint.h"

#include <QImage>
#include <QPointer>
#include <QSize>
#include <QVariantList>

#include <array>
#include <memory>
#include <optional>

class QQuickImageResponse;
class QQuickWindow;

namespace Zalos::Core::Paint {

class AvatarItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZAvatar)
    Q_PROPERTY(QString avatarUrl READ avatarUrl WRITE setAvatarUrl NOTIFY avatarUrlChanged FINAL)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(int size READ avatarSize WRITE setAvatarSize NOTIFY avatarSizeChanged FINAL)
    Q_PROPERTY(int scaledSize READ scaledSize NOTIFY scaledSizeChanged FINAL)
    Q_PROPERTY(bool isOnline READ isOnline WRITE setIsOnline NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(int memberCount READ memberCount WRITE setMemberCount NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(bool isGroup READ isGroup WRITE setIsGroup NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(bool isVerified READ isVerified WRITE setIsVerified NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(bool showStatusDot READ showStatusDot WRITE setShowStatusDot NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(bool showOfflineDot READ showOfflineDot WRITE setShowOfflineDot NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(QVariantList memberAvatars READ memberAvatars WRITE setMemberAvatars NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(QString iconName READ iconName WRITE setIconName NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(QString colorKey READ colorKey WRITE setColorKey NOTIFY appearanceChanged FINAL)

public:
    enum class PictureState : quint8 { None, Loading, Ready, Failed };

    explicit AvatarItem(QQuickItem* parent = nullptr);
    ~AvatarItem() override;

    QString avatarUrl() const { return m_picture.url; }
    void setAvatarUrl(const QString& url);
    QString name() const { return m_name; }
    void setName(const QString& name);
    int avatarSize() const { return m_size; }
    void setAvatarSize(int size);
    int scaledSize() const { return m_scaledSize; }
    bool isOnline() const { return m_online; }
    void setIsOnline(bool online);
    int memberCount() const { return m_memberCount; }
    void setMemberCount(int count);
    bool isGroup() const { return m_isGroup.value_or(m_memberCount > 0); }
    void setIsGroup(bool group);
    bool isVerified() const { return m_verified; }
    void setIsVerified(bool verified);
    bool showStatusDot() const { return m_showStatusDot; }
    void setShowStatusDot(bool show);
    bool showOfflineDot() const { return m_showOfflineDot; }
    void setShowOfflineDot(bool show);
    QVariantList memberAvatars() const { return m_memberAvatars; }
    void setMemberAvatars(const QVariantList& members);
    void setPeople(const QString& url, bool group, int count, const QVariantList& members);
    QString iconName() const { return m_iconName; }
    void setIconName(const QString& name);
    QString colorKey() const { return m_colorKey; }
    void setColorKey(const QString& key);

    bool hasImage() const { return m_picture.state == PictureState::Ready; }
    bool isLoadSlow() const { return m_loadSlow; }
    bool isRetrying() const { return m_retrying; }
    bool showsFallback() const { return !imagePending() && !hasImage(); }
    bool placeholderShown() const;
    bool isComposite() const;
    int shownMembers() const { return m_shownMembers; }
    int readyMembers() const;
    int requestedPixels() const { return m_picture.pixels; }
    int cpuImageCountForTesting() const;
    bool statusDotShown() const;
    QColor statusDotColor() const;
    QColor fallbackFillColorForTesting() const;
    QRectF badgeBox() const;

signals:
    void avatarUrlChanged();
    void avatarSizeChanged();
    void scaledSizeChanged();
    void appearanceChanged();

protected:
    bool ready() const override { return true; }
    void measure() final;
    void repaint() override { markContentDirty(); }
    void frame() override;
    bool animating() const override { return m_fade.running(); }
    void componentComplete() override;
    void timerEvent(QTimerEvent* event) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    void releaseResources() override;

private:
    static constexpr int kMaxMembers = 4;

    struct Picture {
        QString url;
        QString name;
        QPointer<QQuickImageResponse> response;
        mutable QImage image;
        QImage corner;
        QSize imageSize;
        qint64 textureKey{0};
        int pixels{0};
        PictureState state{PictureState::None};
        bool retryable{false};

        void forget();
    };

    bool isMyDocs() const;
    bool isUnnamed() const;
    bool showsVerifiedBadge() const;
    bool imagePending() const;
    bool hasWaitingPicture() const;
    int memberCells() const;
    int cellSize() const;
    QPointF cellPosition(int index) const;
    QList<ScenePaint::Cut> cellCuts(int index) const;
    QRectF badgeBoxFor(bool verified) const;
    QList<ScenePaint::Cut> badgeCuts(qreal dpr) const;
    QRect cornerPixels(const QSize& image) const;
    QColor paletteColor(const QString& key) const;

    void touch();
    void markContentDirty();
    void changePicture(const QString& url);
    void rebuildMembers();
    void loadAll();
    void load(Picture& picture, int logicalSize);
    void finish(Picture& picture, const QImage& image);
    void drop(Picture& picture);
    void resetPictureForRelease(Picture& picture);
    void pictureSettled(Picture& picture);
    void reload();
    void scheduleRetry();
    void scheduleReloadIfTextureLost();
    void reloadIfTextureLost();
    void connectWindow(QQuickWindow* win);
    void onSceneGraphInvalidated();

    bool paintPicture(QSGNode* parent, const Picture& picture, const QRectF& rect, const QList<ScenePaint::Cut>& cuts = {});
    void paintDisc(QSGNode* root, qreal dpr) const;
    void paintMembers(QSGNode* root, qreal dpr);
    void paintBadges(QSGNode* root, qreal dpr) const;

    Picture m_picture;
    std::unique_ptr<std::array<Picture, kMaxMembers>> m_members;
    QVariantList m_memberAvatars;
    QString m_name;
    QString m_iconName;
    QString m_colorKey;
    std::optional<bool> m_isGroup;
    QMetaObject::Connection m_retryRequest;
    QMetaObject::Connection m_sceneInvalidatedConn;
    QPointer<QQuickWindow> m_connectedWindow;
    QBasicTimer m_slowTimer;
    QBasicTimer m_retryTimer;
    Tween m_fade{Tween::Curve::Linear, 1.0};
    int m_size{40};
    int m_scaledSize{0};
    int m_memberCount{0};
    int m_shownMembers{0};
    int m_loadedCellSize{0};
    int m_loadedCells{0};
    int m_retryAttempt{0};
    bool m_online{false};
    bool m_verified{false};
    bool m_showStatusDot{false};
    bool m_showOfflineDot{false};
    bool m_loadSlow{false};
    bool m_retrying{false};
    bool m_contentDirty{true};
    bool m_reloadQueued{false};
};

}
