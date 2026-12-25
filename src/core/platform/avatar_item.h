#pragma once

#include <QBasicTimer>
#include <QElapsedTimer>
#include <QImage>
#include <QPointer>
#include <QQuickItem>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <memory>
#include <optional>

class QQuickImageResponse;

namespace Zalos::Core::Platform {

class AvatarItem : public QQuickItem {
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
    QString iconName() const { return m_iconName; }
    void setIconName(const QString& name);

    bool hasImage() const { return m_picture.state == PictureState::Ready; }
    bool isLoadSlow() const { return m_loadSlow; }
    bool isRetrying() const { return m_retrying; }
    bool showsFallback() const { return !imagePending() && !hasImage(); }
    bool placeholderShown() const;
    bool isComposite() const;
    int shownMembers() const { return m_shownMembers; }
    int readyMembers() const;
    QSize pictureSize() const { return m_picture.image.size(); }
    int requestedPixels() const { return m_picture.pixels; }
    bool statusDotShown() const;
    QColor statusDotColor() const;

signals:
    void avatarUrlChanged();
    void avatarSizeChanged();
    void scaledSizeChanged();
    void appearanceChanged();

protected:
    void componentComplete() override;
    void timerEvent(QTimerEvent* event) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    static constexpr int kMaxMembers = 4;

    struct Picture {
        QString url;
        QString name;
        QPointer<QQuickImageResponse> response;
        QImage image;
        int pixels{0};
        PictureState state{PictureState::None};
        bool retryable{false};
    };

    bool isMyDocs() const;
    bool isUnnamed() const;
    bool showsVerifiedBadge() const;
    bool imagePending() const;
    int memberCells() const;
    int cellSize() const;
    QPointF cellPosition(int index) const;
    QColor paletteColor(const QString& key) const;

    void touch();
    void applyScaledSize();
    void rebuildMembers();
    void loadAll();
    void load(Picture& picture, int logicalSize);
    void finish(Picture& picture, const QImage& image);
    void drop(Picture& picture);
    void pictureSettled(Picture& picture);
    void reload();
    void scheduleRetry();
    qreal fadeOpacity() const;

    void paintDisc(QSGNode* root, qreal dpr) const;
    void paintMembers(QSGNode* root, qreal dpr) const;
    void paintBadges(QSGNode* root, qreal dpr) const;

    Picture m_picture;
    std::array<Picture, kMaxMembers> m_members;
    QVariantList m_memberAvatars;
    QString m_name;
    QString m_iconName;
    std::optional<bool> m_isGroup;
    QMetaObject::Connection m_retryRequest;
    QBasicTimer m_slowTimer;
    QBasicTimer m_retryTimer;
    QBasicTimer m_fadeTimer;
    QElapsedTimer m_fadeClock;
    int m_size{40};
    int m_scaledSize{0};
    int m_memberCount{0};
    int m_shownMembers{0};
    int m_retryAttempt{0};
    bool m_online{false};
    bool m_verified{false};
    bool m_showStatusDot{false};
    bool m_showOfflineDot{false};
    bool m_loadSlow{false};
    bool m_retrying{false};
};

}
