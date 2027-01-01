#include "avatar_item.h"

#include "scene_paint.h"

#include "base/image_failures.h"
#include "platform/avatar_image_provider.h"
#include "platform/text_utils.h"
#include "platform/theme_manager.h"

#include <QHash>
#include <QJSValue>
#include <QQmlEngine>
#include <QQuickAsyncImageProvider>
#include <QQuickWindow>
#include <QSGNode>
#include <QTimerEvent>
#include <QUrl>

#include <memory>
#include <utility>

namespace Zalos::Core::Paint {

using Platform::ThemeManager;
using Platform::AvatarImageProvider;
using Platform::TextUtils;

namespace {

constexpr int kSlowLoadMs = 120;
constexpr int kAvatarFadeMs = 150;
constexpr int kMaxRetries = 5;
constexpr int kRetriesBeforeFallback = 2;
constexpr std::array<int, 4> kRetryDelaysMs{2000, 5000, 15000, 30000};

struct AvatarNode : QSGTransformNode {
    QSGOpacityNode* fade{nullptr};
};

QQmlEngine* engineOf(const QQuickItem* item) {
    for (const QQuickItem* at = item; at; at = at->parentItem()) {
        if (QQmlEngine* engine = qmlEngine(at)) return engine;
    }
    return item && item->window() ? qmlEngine(item->window()) : nullptr;
}

const TextUtils& textUtils() {
    if (!TextUtils::s_instance) new TextUtils();
    return *TextUtils::s_instance;
}

QVariantMap memberMap(const QVariant& value) {
    if (value.metaType() == QMetaType::fromType<QJSValue>()) return value.value<QJSValue>().toVariant().toMap();
    return value.toMap();
}

QImage imageOf(const QQuickImageResponse* response) {
    const std::unique_ptr<QQuickTextureFactory> factory(response->textureFactory());
    return factory ? factory->image() : QImage();
}

}

AvatarItem::AvatarItem(QQuickItem* parent) : DrawnItem(parent) {
    AvatarItem::measure();
    connectWindow(window());
}

AvatarItem::~AvatarItem() {
    drop(m_picture);
    if (m_members) {
        for (Picture& member : *m_members) drop(member);
    }
}

void AvatarItem::markContentDirty() {
    m_contentDirty = true;
    update();
}

void AvatarItem::touch() {
    emit appearanceChanged();
    markContentDirty();
}

void AvatarItem::frame() {
    update();
}

void AvatarItem::changePicture(const QString& url) {
    m_picture.url = url;
    m_picture.image = QImage();
    m_picture.imageSize = {};
    m_picture.textureKey = 0;
    m_picture.state = PictureState::None;
    m_retryTimer.stop();
    m_fade.jump(1.0);
    m_retrying = false;
    m_retryAttempt = 0;
    m_loadSlow = false;
    if (url.isEmpty()) m_slowTimer.stop();
    else m_slowTimer.start(kSlowLoadMs, this);
    load(m_picture, m_scaledSize);
}

void AvatarItem::setAvatarUrl(const QString& url) {
    if (m_picture.url == url) return;
    changePicture(url);
    rebuildMembers();
    emit avatarUrlChanged();
    markContentDirty();
}

void AvatarItem::setPeople(const QString& url, bool group, int count, const QVariantList& members) {
    const bool newPicture = m_picture.url != url;
    const bool newPeople = m_isGroup != group || m_memberCount != count || m_memberAvatars != members;
    if (!newPicture && !newPeople) return;
    m_isGroup = group;
    m_memberCount = count;
    m_memberAvatars = members;
    if (newPicture) changePicture(url);
    rebuildMembers();
    if (newPicture) emit avatarUrlChanged();
    if (newPeople) emit appearanceChanged();
    markContentDirty();
}

void AvatarItem::setName(const QString& name) {
    if (m_name == name) return;
    m_name = name;
    touch();
}

void AvatarItem::setAvatarSize(int size) {
    assign(m_size, size, &AvatarItem::avatarSizeChanged);
}

void AvatarItem::setIsOnline(bool online) {
    if (m_online == online) return;
    m_online = online;
    touch();
}

void AvatarItem::setMemberCount(int count) {
    if (m_memberCount == count) return;
    m_memberCount = count;
    rebuildMembers();
    touch();
}

void AvatarItem::setIsGroup(bool group) {
    if (m_isGroup == group) return;
    m_isGroup = group;
    rebuildMembers();
    touch();
}

void AvatarItem::setIsVerified(bool verified) {
    if (m_verified == verified) return;
    m_verified = verified;
    touch();
}

void AvatarItem::setShowStatusDot(bool show) {
    if (m_showStatusDot == show) return;
    m_showStatusDot = show;
    touch();
}

void AvatarItem::setShowOfflineDot(bool show) {
    if (m_showOfflineDot == show) return;
    m_showOfflineDot = show;
    touch();
}

void AvatarItem::setMemberAvatars(const QVariantList& members) {
    if (m_memberAvatars == members) return;
    m_memberAvatars = members;
    rebuildMembers();
    touch();
}

void AvatarItem::setIconName(const QString& name) {
    if (m_iconName == name) return;
    m_iconName = name;
    touch();
}

void AvatarItem::measure() {
    const int scaled = ScenePaint::dp(m_size);
    if (m_scaledSize == scaled) return;
    m_scaledSize = scaled;
    setImplicitSize(scaled, scaled);
    emit scaledSizeChanged();
    markContentDirty();
    loadAll();
}

bool AvatarItem::isMyDocs() const {
    return !isGroup() && m_name == QLatin1String("My Documents");
}

bool AvatarItem::isUnnamed() const {
    return m_name.isEmpty() || textUtils().isPlaceholderName(m_name);
}

bool AvatarItem::showsVerifiedBadge() const {
    return (m_verified || isMyDocs()) && !isGroup();
}

bool AvatarItem::isComposite() const {
    return isGroup() && m_picture.url.isEmpty() && !m_memberAvatars.isEmpty();
}

bool AvatarItem::imagePending() const {
    return !m_picture.url.isEmpty() && m_retryAttempt < kRetriesBeforeFallback
        && (m_retrying || m_picture.state == PictureState::Loading || m_picture.state == PictureState::None);
}

bool AvatarItem::placeholderShown() const {
    if (isComposite()) return false;
    if (hasImage()) return m_loadSlow && m_fade.running();
    return !imagePending() || m_loadSlow;
}

bool AvatarItem::statusDotShown() const {
    return m_showStatusDot && (m_online || m_showOfflineDot) && !isGroup() && !showsVerifiedBadge();
}

QColor AvatarItem::statusDotColor() const {
    const auto* theme = ThemeManager::s_instance;
    if (!theme) return m_online ? QColor(Qt::green) : QColor(Qt::gray);
    return m_online ? theme->successColor() : theme->inactiveSubtleColor();
}

int AvatarItem::readyMembers() const {
    if (!m_members) return 0;
    int ready = 0;
    for (int i = 0; i < m_shownMembers; ++i) ready += (*m_members)[size_t(i)].state == PictureState::Ready ? 1 : 0;
    return ready;
}

int AvatarItem::cpuImageCountForTesting() const {
    int count = m_picture.image.isNull() ? 0 : 1;
    if (m_members) {
        for (int i = 0; i < m_shownMembers; ++i) {
            if (!(*m_members)[size_t(i)].image.isNull()) ++count;
        }
    }
    return count;
}

bool AvatarItem::hasWaitingPicture() const {
    if (m_picture.state == PictureState::None && !m_picture.url.isEmpty()) return true;
    if (m_members) {
        for (int i = 0; i < m_shownMembers; ++i) {
            const Picture& member = (*m_members)[size_t(i)];
            if (member.state == PictureState::None && !member.url.isEmpty()) return true;
        }
    }
    return false;
}

QColor AvatarItem::paletteColor(const QString& key) const {
    static constexpr std::array<QRgb, 7> kPalette{0xFF0284C7, 0xFF059669, 0xFFEA580C, 0xFFDC2626, 0xFF7C3AED, 0xFF2563EB, 0xFF0D9488};
    if (key.isEmpty()) return ThemeManager::s_instance ? ThemeManager::s_instance->inputFillHoverColor() : QColor(Qt::gray);
    const int index = textUtils().paletteIndex(key);
    return QColor::fromRgb(kPalette[index >= 0 && index < int(kPalette.size()) ? size_t(index) : kPalette.size() - 1]);
}

int AvatarItem::memberCells() const {
    return m_shownMembers + (m_memberCount > kMaxMembers ? 1 : 0);
}

int AvatarItem::cellSize() const {
    return qRound(m_scaledSize * (memberCells() <= 2 ? 0.62 : 0.54));
}

QPointF AvatarItem::cellPosition(int index) const {
    const int cells = memberCells();
    const qreal far = m_scaledSize - cellSize();
    if (cells <= 2) return index == 0 ? QPointF(0.0, 0.0) : QPointF(far, far);
    if (cells == 3) return index == 0 ? QPointF(far / 2.0, 0.0) : QPointF(index == 1 ? 0.0 : far, far);
    return {index % 2 == 0 ? 0.0 : far, index < 2 ? 0.0 : far};
}

void AvatarItem::rebuildMembers() {
    const int total = int(m_memberAvatars.size());
    const int wanted = isGroup() && m_picture.url.isEmpty() ? qMin(m_memberCount > kMaxMembers ? kMaxMembers - 1 : kMaxMembers, total) : 0;
    m_shownMembers = wanted;
    if (wanted == 0) {
        if (m_members) {
            for (Picture& member : *m_members) drop(member);
            m_members.reset();
        }
        return;
    }
    if (!m_members) m_members = std::make_unique<std::array<Picture, kMaxMembers>>();
    const int side = cellSize();
    const bool resized = std::exchange(m_loadedCellSize, side) != side;
    for (int i = 0; i < kMaxMembers; ++i) {
        Picture& member = (*m_members)[size_t(i)];
        const QVariantMap map = i < wanted ? memberMap(m_memberAvatars.at(i)) : QVariantMap();
        member.name = map.value(QStringLiteral("name")).toString();
        const QString url = map.value(QStringLiteral("avatar")).toString();
        if (member.url == url && !resized) continue;
        member.url = url;
        load(member, side);
    }
}

void AvatarItem::loadAll() {
    load(m_picture, m_scaledSize);
    if (!m_members) return;
    m_loadedCellSize = cellSize();
    for (int i = 0; i < m_shownMembers; ++i) load((*m_members)[size_t(i)], m_loadedCellSize);
}

void AvatarItem::drop(Picture& picture) {
    if (QQuickImageResponse* response = picture.response.data()) {
        picture.response.clear();
        disconnect(response, nullptr, this, nullptr);
        response->cancel();
        response->deleteLater();
    }
    picture.image = QImage();
    picture.imageSize = {};
    picture.textureKey = 0;
}

void AvatarItem::resetPictureForRelease(Picture& picture) {
    picture.image = QImage();
    picture.imageSize = {};
    picture.textureKey = 0;
    if (!picture.url.isEmpty() && picture.state == PictureState::Ready) {
        picture.state = PictureState::None;
    }
}

void AvatarItem::load(Picture& picture, int logicalSize) {
    if (!isComponentComplete()) return;
    const int pixels = qMax(1, qRound(logicalSize * ScenePaint::pixelRatio(this)));
    drop(picture);
    picture.retryable = false;
    if (picture.url.isEmpty()) {
        picture.state = PictureState::None;
        return;
    }
    QQmlEngine* engine = engineOf(this);
    if (!engine) {
        picture.state = PictureState::None;
        return;
    }
    auto* base = engine->imageProvider(QStringLiteral("avatar"));
    if (!base) {
        finish(picture, QImage());
        return;
    }
    picture.pixels = pixels;
    picture.state = PictureState::Loading;
    const QString id = QString::fromLatin1(QUrl::toPercentEncoding(picture.url));
    if (base->imageType() == QQmlImageProviderBase::ImageResponse) {
        QQuickImageResponse* response = static_cast<QQuickAsyncImageProvider*>(base)->requestImageResponse(id, QSize(pixels, pixels));
        picture.response = response;
        connect(response, &QQuickImageResponse::finished, this, [this, response, &picture]() {
            if (picture.response != response) return;
            picture.response.clear();
            const QImage image = response->errorString().isEmpty() ? imageOf(response) : QImage();
            response->deleteLater();
            finish(picture, image);
        });
        return;
    }
    QSize size;
    finish(picture, static_cast<QQuickImageProvider*>(base)->requestImage(id, &size, QSize(pixels, pixels)));
}

void AvatarItem::finish(Picture& picture, const QImage& image) {
    picture.image = image;
    picture.imageSize = image.size();
    picture.textureKey = image.isNull() ? 0 : image.cacheKey();
    picture.state = image.isNull() ? PictureState::Failed : PictureState::Ready;
    pictureSettled(picture);
    markContentDirty();
}

void AvatarItem::pictureSettled(Picture& picture) {
    const bool main = &picture == &m_picture;
    if (picture.state == PictureState::Ready) {
        if (!main) return;
        m_slowTimer.stop();
        m_retryTimer.stop();
        m_retrying = false;
        m_retryAttempt = 0;
        if (m_loadSlow) {
            m_fade.jump(0.0);
            run(m_fade, 1.0, kAvatarFadeMs);
        }
        return;
    }
    picture.retryable = ImageFailures::isTransient(picture.url);
    if (main) {
        m_slowTimer.stop();
        m_retrying = picture.retryable;
        if (picture.retryable) m_loadSlow = true;
    }
    if (picture.retryable) scheduleRetry();
}

void AvatarItem::scheduleRetry() {
    m_retrying = true;
    if (!m_retryRequest) {
        m_retryRequest = connect(ImageRetry::instance(), &ImageRetry::requested, this, [this]() {
            m_retryAttempt = 0;
            if (m_retrying) reload();
        });
    }
    if (m_retryTimer.isActive() || m_retryAttempt >= kMaxRetries) return;
    m_retryTimer.start(kRetryDelaysMs[size_t(qMin(m_retryAttempt, int(kRetryDelaysMs.size()) - 1))], this);
}

void AvatarItem::reload() {
    m_retryTimer.stop();
    if (!m_picture.url.isEmpty()) load(m_picture, m_scaledSize);
    if (m_members) {
        for (int i = 0; i < m_shownMembers; ++i) {
            Picture& member = (*m_members)[size_t(i)];
            if (member.retryable) load(member, cellSize());
        }
    }
    markContentDirty();
}

void AvatarItem::componentComplete() {
    DrawnItem::componentComplete();
    connectWindow(window());
    loadAll();
    if (imagePending()) m_slowTimer.start(kSlowLoadMs, this);
}

void AvatarItem::timerEvent(QTimerEvent* event) {
    if (event->timerId() == m_slowTimer.timerId()) {
        m_slowTimer.stop();
        if (imagePending()) m_loadSlow = true;
        markContentDirty();
        return;
    }
    if (event->timerId() == m_retryTimer.timerId()) {
        m_retryTimer.stop();
        if (!m_retrying || (!isComposite() && m_picture.state != PictureState::Failed)) return;
        ++m_retryAttempt;
        reload();
        return;
    }
    DrawnItem::timerEvent(event);
}

void AvatarItem::scheduleReloadIfTextureLost() {
    if (m_reloadQueued) return;
    m_reloadQueued = true;
    QMetaObject::invokeMethod(this, &AvatarItem::reloadIfTextureLost, Qt::QueuedConnection);
}

void AvatarItem::reloadIfTextureLost() {
    m_reloadQueued = false;
    if (!isComponentComplete() || !window()) return;
    const auto needsReload = [](const Picture& picture) {
        return !picture.url.isEmpty()
               && ((picture.state == PictureState::Ready && picture.image.isNull())
                   || picture.state == PictureState::None);
    };
    if (needsReload(m_picture)) load(m_picture, m_scaledSize);
    if (m_members) {
        for (int i = 0; i < m_shownMembers; ++i) {
            Picture& member = (*m_members)[size_t(i)];
            if (needsReload(member)) load(member, cellSize());
        }
    }
}

void AvatarItem::connectWindow(QQuickWindow* win) {
    if (m_connectedWindow == win && m_sceneInvalidatedConn) return;
    disconnect(m_sceneInvalidatedConn);
    m_sceneInvalidatedConn = {};
    m_connectedWindow = win;
    if (!win) return;
    m_sceneInvalidatedConn = connect(win, &QQuickWindow::sceneGraphInvalidated, this,
                                     &AvatarItem::onSceneGraphInvalidated, Qt::QueuedConnection);
}

void AvatarItem::onSceneGraphInvalidated() {
    resetPictureForRelease(m_picture);
    if (m_members) {
        for (int i = 0; i < m_shownMembers; ++i) {
            resetPictureForRelease((*m_members)[size_t(i)]);
        }
    }
    m_contentDirty = true;
    if (isVisible() && window() && window()->isVisible()) {
        loadAll();
        update();
    }
}

void AvatarItem::releaseResources() {
    DrawnItem::releaseResources();
    resetPictureForRelease(m_picture);
    if (m_members) {
        for (int i = 0; i < m_shownMembers; ++i) {
            resetPictureForRelease((*m_members)[size_t(i)]);
        }
    }
    markContentDirty();
}

void AvatarItem::itemChange(ItemChange change, const ItemChangeData& value) {
    DrawnItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged) {
        if (value.boolValue && hasWaitingPicture()) loadAll();
        return;
    }
    if (change != ItemDevicePixelRatioHasChanged && change != ItemSceneChange) return;
    if (change == ItemSceneChange) {
        connectWindow(value.window);
        if (!value.window) {
            m_contentDirty = true;
            return;
        }
    }
    m_contentDirty = true;
    const int pixels = qMax(1, qRound(m_scaledSize * ScenePaint::pixelRatio(this)));
    const bool stale = m_picture.state != PictureState::None && m_picture.pixels != pixels;
    const int cellPixels = qMax(1, qRound(cellSize() * ScenePaint::pixelRatio(this)));
    bool membersStale = false;
    if (m_members) {
        for (int i = 0; i < m_shownMembers; ++i) {
            const Picture& member = (*m_members)[size_t(i)];
            if (!member.url.isEmpty() && member.state != PictureState::None && member.pixels != cellPixels) {
                membersStale = true;
                break;
            }
        }
    }
    if (stale || hasWaitingPicture() || membersStale) loadAll();
}

bool AvatarItem::paintPicture(QSGNode* parent, const Picture& picture, const QRectF& rect) {
    if (picture.state != PictureState::Ready) return false;
    if (!picture.image.isNull()) {
        if (ScenePaint::addImage(parent, window(), picture.image, rect)) {
            picture.image = QImage();
            return true;
        }
        return false;
    }
    if (ScenePaint::addCachedTexture(parent, window(), picture.textureKey, picture.imageSize, rect)) {
        return true;
    }
    scheduleReloadIfTextureLost();
    return false;
}

void AvatarItem::paintDisc(QSGNode* root, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const bool fallback = showsFallback();
    QColor fill = theme ? theme->cardBackgroundColor() : QColor(Qt::lightGray);
    if (fallback) {
        if (isMyDocs()) fill = QColor(0x00, 0x68, 0xFF);
        else if (isUnnamed() || !m_iconName.isEmpty()) fill = theme ? theme->accentColor() : QColor(0x00, 0x68, 0xFF);
        else fill = paletteColor(m_name);
    }
    const QRectF box = boundingRect();
    ScenePaint::addBox(root, window(), box, {.fill = fill, .radius = box.width() / 2.0}, dpr);
    if (!fallback) return;
    const QString initials = textUtils().avatarInitials(m_name);
    if (!isGroup() && !isMyDocs() && !isUnnamed() && m_iconName.isEmpty() && !initials.isEmpty()) {
        const int pixels = qMax(9, int(m_scaledSize * (initials.size() > 1 ? 0.36 : 0.42)));
        const ScenePaint::TextLine line(initials, ScenePaint::uiFont(pixels, QFont::DemiBold));
        ScenePaint::addCenteredText(root, window(), line, box, Qt::white);
        return;
    }
    const QString icon = !m_iconName.isEmpty() ? m_iconName
                       : isMyDocs()            ? QStringLiteral("my_docs")
                       : isGroup()             ? QStringLiteral("group")
                                               : QStringLiteral("user");
    const qreal side = qMax(12, m_scaledSize / 2);
    ScenePaint::addIcon(root, window(), icon, Qt::white, QRectF(ScenePaint::centered(box, QSizeF(side, side)), QSizeF(side, side)), dpr);
}

void AvatarItem::paintMembers(QSGNode* root, qreal dpr) {
    if (!m_members) return;
    const auto* theme = ThemeManager::s_instance;
    const QColor surface = theme ? theme->surfaceColor() : QColor(Qt::white);
    const QColor card = theme ? theme->cardBackgroundColor() : QColor(Qt::lightGray);
    const int cell = cellSize();
    const QSizeF cellBox(cell, cell);
    for (int i = 0; i < m_shownMembers; ++i) {
        const Picture& member = (*m_members)[size_t(i)];
        const QRectF box(cellPosition(i), cellBox);
        const bool unnamed = member.name.isEmpty();
        const bool pending = !member.url.isEmpty() && member.state != PictureState::Ready && !member.retryable
                             && member.state != PictureState::Failed;
        const QColor fill = pending   ? card
                          : unnamed   ? (theme && theme->isDarkMode() ? QColor(0x4A, 0x53, 0x61) : QColor(0xB8, 0xC1, 0xCC))
                                      : paletteColor(member.name);
        ScenePaint::addBox(root, window(), box, {.fill = fill, .radius = cell / 2.0, .border = surface, .borderWidth = 1.0}, dpr);
        if (member.state == PictureState::Ready) {
            if (!paintPicture(root, member, box.adjusted(1.0, 1.0, -1.0, -1.0))) {
                if (unnamed) {
                    const qreal side = qMax(8, int(cell * 0.6));
                    ScenePaint::addIcon(root, window(), QStringLiteral("user"), Qt::white,
                                        QRectF(ScenePaint::centered(box, QSizeF(side, side)), QSizeF(side, side)), dpr);
                } else {
                    const ScenePaint::TextLine line(textUtils().avatarInitials(member.name).left(1),
                                                    ScenePaint::uiFont(qMax(7, int(cell * 0.45)), QFont::DemiBold));
                    ScenePaint::addCenteredText(root, window(), line, box, Qt::white);
                }
            }
        } else if (member.state == PictureState::None && !member.url.isEmpty()) {
            if (isComponentComplete() && isVisible()) scheduleReloadIfTextureLost();
        } else if (!pending && unnamed) {
            const qreal side = qMax(8, int(cell * 0.6));
            ScenePaint::addIcon(root, window(), QStringLiteral("user"), Qt::white,
                                QRectF(ScenePaint::centered(box, QSizeF(side, side)), QSizeF(side, side)), dpr);
        } else if (!pending) {
            const ScenePaint::TextLine line(textUtils().avatarInitials(member.name).left(1),
                                            ScenePaint::uiFont(qMax(7, int(cell * 0.45)), QFont::DemiBold));
            ScenePaint::addCenteredText(root, window(), line, box, Qt::white);
        }
    }
    if (m_memberCount <= kMaxMembers) return;
    const QRectF box(cellPosition(kMaxMembers - 1), cellBox);
    ScenePaint::addBox(root, window(), box, {.fill = card, .radius = cell / 2.0, .border = surface, .borderWidth = 1.0}, dpr);
    const bool capped = m_memberCount > 99;
    const ScenePaint::TextLine line(capped ? QStringLiteral("99+") : QString::number(m_memberCount),
                                    ScenePaint::uiFont(qMax(7, int(cell * (capped ? 0.32 : 0.42)))));
    ScenePaint::addCenteredText(root, window(), line, box,
                        theme ? theme->secondaryTextColor() : QColor(Qt::darkGray));
}

void AvatarItem::paintBadges(QSGNode* root, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const QColor surface = theme ? theme->surfaceColor() : QColor(Qt::white);
    if (statusDotShown()) {
        const qreal side = qMax(ScenePaint::dp(11), qRound(m_scaledSize * 0.35));
        const int gap = m_scaledSize >= ScenePaint::dp(40) ? ScenePaint::dp(4) : ScenePaint::dp(3);
        const int inner = qRound(qMax<qreal>(ScenePaint::dp(6), side - gap) / side * 1000.0);
        const qreal overhang = qRound(side * 0.15);
        const QRectF box(width() - side + overhang, height() - side + overhang, side, side);
        ScenePaint::addImage(root, window(), ScenePaint::dotImage(surface, statusDotColor(), inner, qRound(side * dpr)), box);
    }
    if (!showsVerifiedBadge()) return;
    const int side = qMax(ScenePaint::dp(14), qRound(m_scaledSize * 0.36));
    const qreal overhang = qRound(side * 0.12);
    const QRectF box(width() - side + overhang, height() - side + overhang, side, side);
    const auto layer = [&](const QString& icon, const QColor& color, int px) {
        ScenePaint::addIcon(root, window(), icon, color, QRectF(ScenePaint::centered(box, QSizeF(px, px)), QSizeF(px, px)), dpr);
    };
    layer(QStringLiteral("dot"), surface, side);
    layer(QStringLiteral("verified_badge"), QColor(0xF5, 0x93, 0x00), qMax(12, side - 2));
    layer(QStringLiteral("verified_check"), Qt::white, qMax(10, qRound((side - 2) * 0.78)));
}

QSGNode* AvatarItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    if (width() <= 0.0 || height() <= 0.0 || !window()) {
        delete oldNode;
        m_contentDirty = true;
        return nullptr;
    }
    auto* root = static_cast<AvatarNode*>(oldNode);
    if (!root || m_contentDirty) {
        const std::unique_ptr<QSGNode> replaced(root);
        root = new AvatarNode;
        const qreal dpr = ScenePaint::pixelRatio(this);
        const bool showedPlaceholder = placeholderShown();
        if (showedPlaceholder) paintDisc(root, dpr);
        if (hasImage()) {
            if (!m_picture.imageSize.isEmpty()) {
                auto* fade = new QSGOpacityNode;
                fade->setOpacity(m_fade.value());
                const QSizeF fitted = QSizeF(m_picture.imageSize).scaled(size(), Qt::KeepAspectRatio);
                const QRectF target(ScenePaint::centered(boundingRect(), fitted), fitted);
                if (paintPicture(fade, m_picture, target)) {
                    root->appendChildNode(fade);
                    root->fade = fade;
                } else {
                    delete fade;
                    if (!showedPlaceholder) paintDisc(root, dpr);
                }
            } else if (!showedPlaceholder) {
                paintDisc(root, dpr);
            }
        } else if (m_picture.state == PictureState::None && !m_picture.url.isEmpty()) {
            if (!showedPlaceholder) paintDisc(root, dpr);
            if (isComponentComplete() && isVisible()) scheduleReloadIfTextureLost();
        }
        if (isComposite()) paintMembers(root, dpr);
        paintBadges(root, dpr);
        m_contentDirty = false;
        return root;
    }
    if (root->fade) root->fade->setOpacity(m_fade.value());
    return root;
}

}
