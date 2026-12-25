#include "app_preferences.h"

#include "platform/app_settings.h"
#include "platform/sound_engine.h"
#include "platform/theme_manager.h"
#include "platform/window_frame.h"
#include "zalo_client_internal.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QScreen>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include <algorithm>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {

constexpr int kOpacitySaveDelayMs = 300;
constexpr qreal kMinOpacity = 0.05;
constexpr qreal kMaxOpacity = 0.90;

constexpr std::initializer_list<const char*> kMessageSides{"right", "left"};
constexpr std::initializer_list<const char*> kBackgroundModes{"none", "avatar", "custom"};
constexpr std::initializer_list<const char*> kFolderStyles{"classic", "squircle", "outline", "glass"};
constexpr std::initializer_list<const char*> kFolderBadges{"tag", "initials", "folder"};
constexpr std::initializer_list<const char*> kLabelStyles{"icon", "pill"};
constexpr std::initializer_list<const char*> kSendKeys{"enter", "ctrlEnter"};
constexpr std::initializer_list<const char*> kMapProviders{"google", "apple", "osm", "here", "waze", "vietmap"};

bool isOneOf(const QString& value, std::initializer_list<const char*> options) {
    return std::any_of(options.begin(), options.end(), [&value](const char* option) { return value == QLatin1String(option); });
}

QString oneOf(const QString& value, std::initializer_list<const char*> options) {
    return isOneOf(value, options) ? value : QString::fromLatin1(*options.begin());
}

bool isReactionKey(const QString& key) {
    return std::any_of(std::begin(kReactions), std::end(kReactions), [&key](const auto& r) { return key == QLatin1String(r.key); });
}

}

AppPreferences::AppPreferences(QObject* parent) : QObject(parent) {
    load();
}

template <typename T>
void AppPreferences::assign(T& field, const T& value, const char* key, Notify notify) {
    if (field == value) return;
    field = value;
    Platform::AppSettings::setValue(QLatin1String(key), field);
    emit (this->*notify)();
}

void AppPreferences::load() {
    Platform::AppSettings::Scope settings;
    const auto flag = [&settings](const char* key, bool fallback) { return settings.value(QLatin1String(key), fallback).toBool(); };
    const auto choice = [&settings](const char* key, std::initializer_list<const char*> options) {
        return oneOf(settings.value(QLatin1String(key)).toString(), options);
    };
    const auto sound = [&settings](const char* key, const char* kind, const char* fallback) {
        const QString value = settings.value(QLatin1String(key), QLatin1String(fallback)).toString();
        return Platform::SoundEngine::isValidKey(QLatin1String(kind), value) ? value : QString::fromLatin1(fallback);
    };
    m_notifyNewMessage = flag("settings/notifyNewMessage", true);
    m_notifyReactions = flag("settings/notifyReactions", true);
    m_notifyFriendRequests = flag("settings/notifyFriendRequests", true);
    m_notifySound = flag("settings/notifySound", false);
    m_notifyWhileOpen = flag("settings/notifyWhileOpen", false);
    m_antiPeeking = flag("settings/antiPeeking", false);
    m_hideStrangers = flag("settings/hideStrangers", false);
    m_openLastChat = flag("settings/openLastChat", false);
    m_rememberScrollPosition = flag("settings/rememberScrollPosition", true);
    m_ownMessageSide = choice("settings/ownMessageSide", kMessageSides);
    m_showLabelFolders = flag("settings/showLabelFolders", false);
    m_labelFolderStyle = choice("settings/labelFolderStyle", kFolderStyles);
    m_labelFolderBadge = choice("settings/labelFolderBadge", kFolderBadges);
    m_labelFolderShowCount = flag("settings/labelFolderShowCount", false);
    m_conversationLabelStyle = choice("settings/conversationLabelStyle", kLabelStyles);
    m_composerToolsOnTop = flag("settings/composerToolsOnTop", !flag("settings/composerCompact", true));
    m_sendKey = choice("settings/sendKey", kSendKeys);
    m_mapProvider = choice("settings/mapProvider", kMapProviders);
    m_showBusinessButton = flag("settings/showBusinessButton", true);
    m_showKikiButton = flag("settings/showKikiButton", true);
    m_startHiddenInTray = flag("settings/startHiddenInTray", false);
    m_closeToTray = flag("settings/closeToTray", true);
    m_trayMonochrome = flag("settings/trayMonochrome", false);
    m_blockTyping = flag("privacy/blockTyping", false);
    m_blockDelivered = flag("privacy/blockDelivered", false);
    m_blockSeen = flag("privacy/blockSeen", false);
    m_selectedRingtone = sound("sound/selectedRingtone", "ringtone", "classic");
    m_selectedRingback = sound("sound/selectedRingback", "ringback", "classic");
    m_selectedNotiSound = sound("sound/selectedNotiSound", "notification", "pop");

    const QLatin1String legacyBackground("settings/useAvatarAsChatBackground");
    if (settings.contains(QLatin1String("settings/chatBackgroundMode"))) {
        m_chatBackgroundMode = choice("settings/chatBackgroundMode", kBackgroundModes);
    } else {
        m_chatBackgroundMode = settings.value(legacyBackground, false).toBool() ? QStringLiteral("avatar") : QStringLiteral("none");
        settings.setValue(QLatin1String("settings/chatBackgroundMode"), m_chatBackgroundMode);
    }
    settings.remove(legacyBackground);
    m_chatBackgroundOpacity = qBound(kMinOpacity, settings.value(QLatin1String("settings/chatBackgroundOpacity"), kMaxOpacity).toReal(), kMaxOpacity);
    m_chatBackgroundImage = settings.value(QLatin1String("settings/chatBackgroundImage")).toString();
    if (!m_chatBackgroundImage.isEmpty() && !QFileInfo::exists(m_chatBackgroundImage)) m_chatBackgroundImage.clear();
    if (m_chatBackgroundMode == QLatin1String("custom") && m_chatBackgroundImage.isEmpty()) m_chatBackgroundMode = QStringLiteral("none");

    const QString reaction = settings.value(QLatin1String("settings/defaultReaction")).toString();
    m_defaultReaction = isReactionKey(reaction) ? reaction : QStringLiteral("like");
    m_interfaceScale = normalizeInterfaceScale(settings.value(QLatin1String("appearance/interfaceScale"), 100).toInt());
    m_customWindowFrame = Platform::WindowFrame::customFrameEnabled();
    m_startupCustomWindowFrame = m_customWindowFrame;
}

void AppPreferences::setNotifyNewMessage(bool value) {
    assign(m_notifyNewMessage, value, "settings/notifyNewMessage", &AppPreferences::notifyNewMessageChanged);
}

void AppPreferences::setNotifyReactions(bool value) {
    assign(m_notifyReactions, value, "settings/notifyReactions", &AppPreferences::notifyReactionsChanged);
}

void AppPreferences::setNotifyFriendRequests(bool value) {
    assign(m_notifyFriendRequests, value, "settings/notifyFriendRequests", &AppPreferences::notifyFriendRequestsChanged);
}

void AppPreferences::setNotifySound(bool value) {
    assign(m_notifySound, value, "settings/notifySound", &AppPreferences::notifySoundChanged);
}

void AppPreferences::setNotifyWhileOpen(bool value) {
    assign(m_notifyWhileOpen, value, "settings/notifyWhileOpen", &AppPreferences::notifyWhileOpenChanged);
}

void AppPreferences::setAntiPeeking(bool value) {
    assign(m_antiPeeking, value, "settings/antiPeeking", &AppPreferences::antiPeekingChanged);
}

void AppPreferences::setHideStrangers(bool value) {
    assign(m_hideStrangers, value, "settings/hideStrangers", &AppPreferences::hideStrangersChanged);
}

void AppPreferences::setOpenLastChat(bool value) {
    assign(m_openLastChat, value, "settings/openLastChat", &AppPreferences::openLastChatChanged);
}

void AppPreferences::setRememberScrollPosition(bool value) {
    assign(m_rememberScrollPosition, value, "settings/rememberScrollPosition", &AppPreferences::rememberScrollPositionChanged);
}

void AppPreferences::setOwnMessageSide(const QString& value) {
    assign(m_ownMessageSide, oneOf(value, kMessageSides), "settings/ownMessageSide", &AppPreferences::ownMessageSideChanged);
}

void AppPreferences::setShowLabelFolders(bool value) {
    assign(m_showLabelFolders, value, "settings/showLabelFolders", &AppPreferences::showLabelFoldersChanged);
}

void AppPreferences::setLabelFolderStyle(const QString& value) {
    if (!isOneOf(value, kFolderStyles)) return;
    assign(m_labelFolderStyle, value, "settings/labelFolderStyle", &AppPreferences::labelFolderStyleChanged);
}

void AppPreferences::setLabelFolderBadge(const QString& value) {
    if (!isOneOf(value, kFolderBadges)) return;
    assign(m_labelFolderBadge, value, "settings/labelFolderBadge", &AppPreferences::labelFolderBadgeChanged);
}

void AppPreferences::setLabelFolderShowCount(bool value) {
    assign(m_labelFolderShowCount, value, "settings/labelFolderShowCount", &AppPreferences::labelFolderShowCountChanged);
}

void AppPreferences::setConversationLabelStyle(const QString& value) {
    if (!isOneOf(value, kLabelStyles)) return;
    assign(m_conversationLabelStyle, value, "settings/conversationLabelStyle", &AppPreferences::conversationLabelStyleChanged);
}

void AppPreferences::setComposerToolsOnTop(bool value) {
    assign(m_composerToolsOnTop, value, "settings/composerToolsOnTop", &AppPreferences::composerToolsOnTopChanged);
}

void AppPreferences::setSendKey(const QString& value) {
    assign(m_sendKey, oneOf(value, kSendKeys), "settings/sendKey", &AppPreferences::sendKeyChanged);
}

void AppPreferences::setMapProvider(const QString& value) {
    assign(m_mapProvider, oneOf(value, kMapProviders), "settings/mapProvider", &AppPreferences::mapProviderChanged);
}

void AppPreferences::setShowBusinessButton(bool value) {
    assign(m_showBusinessButton, value, "settings/showBusinessButton", &AppPreferences::showBusinessButtonChanged);
}

void AppPreferences::setShowKikiButton(bool value) {
    assign(m_showKikiButton, value, "settings/showKikiButton", &AppPreferences::showKikiButtonChanged);
}

void AppPreferences::setStartHiddenInTray(bool value) {
    assign(m_startHiddenInTray, value, "settings/startHiddenInTray", &AppPreferences::startHiddenInTrayChanged);
}

void AppPreferences::setCloseToTray(bool value) {
    assign(m_closeToTray, value, "settings/closeToTray", &AppPreferences::closeToTrayChanged);
}

void AppPreferences::setTrayMonochrome(bool value) {
    assign(m_trayMonochrome, value, "settings/trayMonochrome", &AppPreferences::trayMonochromeChanged);
}

void AppPreferences::setBlockTyping(bool value) {
    assign(m_blockTyping, value, "privacy/blockTyping", &AppPreferences::blockTypingChanged);
}

void AppPreferences::setBlockDelivered(bool value) {
    assign(m_blockDelivered, value, "privacy/blockDelivered", &AppPreferences::blockDeliveredChanged);
}

void AppPreferences::setBlockSeen(bool value) {
    assign(m_blockSeen, value, "privacy/blockSeen", &AppPreferences::blockSeenChanged);
}

void AppPreferences::setSelectedRingtone(const QString& value) {
    assign(m_selectedRingtone, value, "sound/selectedRingtone", &AppPreferences::soundsChanged);
}

void AppPreferences::setSelectedRingback(const QString& value) {
    assign(m_selectedRingback, value, "sound/selectedRingback", &AppPreferences::soundsChanged);
}

void AppPreferences::setSelectedNotiSound(const QString& value) {
    assign(m_selectedNotiSound, value, "sound/selectedNotiSound", &AppPreferences::soundsChanged);
}

void AppPreferences::setChatBackgroundMode(const QString& value) {
    assign(m_chatBackgroundMode, oneOf(value, kBackgroundModes), "settings/chatBackgroundMode", &AppPreferences::chatBackgroundModeChanged);
}

void AppPreferences::setChatBackgroundOpacity(qreal value) {
    const qreal bounded = qBound(kMinOpacity, value, kMaxOpacity);
    if (qFuzzyCompare(m_chatBackgroundOpacity, bounded)) return;
    m_chatBackgroundOpacity = bounded;
    if (!m_opacitySaveTimer) {
        m_opacitySaveTimer = new QTimer(this);
        m_opacitySaveTimer->setSingleShot(true);
        m_opacitySaveTimer->setInterval(kOpacitySaveDelayMs);
        connect(m_opacitySaveTimer, &QTimer::timeout, this, &AppPreferences::saveOpacity);
        connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() {
            if (m_opacitySaveTimer->isActive()) saveOpacity();
        });
    }
    m_opacitySaveTimer->start();
    emit chatBackgroundOpacityChanged();
}

void AppPreferences::saveOpacity() {
    m_opacitySaveTimer->stop();
    Platform::AppSettings::setValue(QStringLiteral("settings/chatBackgroundOpacity"), m_chatBackgroundOpacity);
}

void AppPreferences::setChatBackgroundImage(const QString& value) {
    const QString source = value.startsWith(QLatin1String("file:")) ? QUrl(value).toLocalFile() : value;
    if (source.isEmpty() || !QFileInfo::exists(source)) return;

    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    const QString previous = m_chatBackgroundImage;
    QString target = QFileInfo(source).absoluteFilePath();
    if (previous.isEmpty() || target != QFileInfo(previous).absoluteFilePath()) {
        const QString suffix = QFileInfo(source).suffix().toLower();
        target = dir + QStringLiteral("/background-") + QString::number(QDateTime::currentMSecsSinceEpoch()) + QLatin1Char('.')
                 + (suffix.isEmpty() ? QStringLiteral("png") : suffix);
        if (!QFile::copy(source, target)) return;
        if (!previous.isEmpty() && QFileInfo(previous).absolutePath() == QFileInfo(target).absolutePath()) QFile::remove(previous);
    }
    assign(m_chatBackgroundImage, target, "settings/chatBackgroundImage", &AppPreferences::chatBackgroundImageChanged);
    setChatBackgroundMode(QStringLiteral("custom"));
}

void AppPreferences::clearChatBackgroundImage() {
    if (!m_chatBackgroundImage.isEmpty()) QFile::remove(m_chatBackgroundImage);
    if (m_chatBackgroundMode == QLatin1String("custom")) setChatBackgroundMode(QStringLiteral("none"));
    assign(m_chatBackgroundImage, QString(), "settings/chatBackgroundImage", &AppPreferences::chatBackgroundImageChanged);
}

void AppPreferences::setDefaultReaction(const QString& value) {
    if (!isReactionKey(value)) return;
    assign(m_defaultReaction, value, "settings/defaultReaction", &AppPreferences::defaultReactionChanged);
}

bool AppPreferences::defaultReactionIsCustom() const {
    for (const QVariant& option : defaultReactionOptions()) {
        if (option.toMap().value(QStringLiteral("key")).toString() == m_defaultReaction) return false;
    }
    return true;
}

QString AppPreferences::defaultReactionEmoji() const {
    for (const auto& r : kReactions) {
        if (m_defaultReaction == QLatin1String(r.key)) return QString::fromUtf8(r.emoji);
    }
    return QStringLiteral("👍");
}

QVariantList AppPreferences::defaultReactionPickerRows() const {
    QVariantList rows;
    const QVariantList options = defaultReactionOptions();
    rows.reserve(options.size());
    for (const QVariant& option : options) {
        const QVariantMap map = option.toMap();
        rows.append(QVariantMap{
            {QStringLiteral("reactionKey"), map.value(QStringLiteral("key")).toString()},
            {QStringLiteral("reactionEmoji"), map.value(QStringLiteral("emoji")).toString()}
        });
    }
    return rows;
}

QVariantList AppPreferences::defaultReactionOptions() const {
    static constexpr const char* kCuratedKeys[] = {
        "like", "heart", "haha", "cool", "tears_of_joy", "big_laugh", "wink", "handclap"
    };
    QVariantList list;
    for (const char* k : kCuratedKeys) {
        for (const auto& r : kReactions) {
            if (QLatin1String(r.key) == QLatin1String(k)) {
                list.append(QVariantMap{
                    {QStringLiteral("key"), QString::fromLatin1(r.key)},
                    {QStringLiteral("emoji"), QString::fromUtf8(r.emoji)}
                });
                break;
            }
        }
    }
    return list;
}

int AppPreferences::normalizeInterfaceScale(int percent) {
    return Platform::ThemeManager::normalizeScalePercent(percent);
}

void AppPreferences::setInterfaceScale(int value) {
    assign(m_interfaceScale, normalizeInterfaceScale(value), "appearance/interfaceScale", &AppPreferences::interfaceScaleChanged);
}

int AppPreferences::stepInterfaceScale(int delta) {
    const int dir = delta > 0 ? 1 : (delta < 0 ? -1 : 0);
    const int next = std::clamp(m_interfaceScale + dir * Platform::ThemeManager::kInterfaceScaleStep,
                                Platform::ThemeManager::kMinInterfaceScale,
                                Platform::ThemeManager::kMaxInterfaceScale);
    setInterfaceScale(next);
    return m_interfaceScale;
}

int AppPreferences::resetInterfaceScale() {
    setInterfaceScale(100);
    return m_interfaceScale;
}

void AppPreferences::setCustomWindowFrame(bool value) {
    if (m_customWindowFrame == value) return;
    m_customWindowFrame = value;
    Platform::WindowFrame::setCustomFrameEnabled(value);
    emit customWindowFrameChanged();
}

QVariantMap AppPreferences::windowGeometry() const {
    Platform::AppSettings::Scope settings;
    const bool hasPos = settings.contains(QStringLiteral("window/x"))
                        && settings.contains(QStringLiteral("window/y"));
    int x = settings.value(QStringLiteral("window/x"), -1).toInt();
    int y = settings.value(QStringLiteral("window/y"), -1).toInt();
    int w = qMax(480, settings.value(QStringLiteral("window/width"), 1040).toInt());
    int h = qMax(440, settings.value(QStringLiteral("window/height"), 680).toInt());
    const bool maximized = settings.value(QStringLiteral("window/maximized"), false).toBool();

    QScreen* screen = nullptr;
    const QList<QScreen*> screens = QGuiApplication::screens();
    if (hasPos && !screens.isEmpty()) {
        const QRect saved(x, y, w, h);
        screen = QGuiApplication::screenAt(saved.center());
        if (!screen) {
            for (QScreen* s : screens) {
                if (s && s->availableGeometry().intersects(saved)) {
                    screen = s;
                    break;
                }
            }
        }
    }
    if (!screen) screen = QGuiApplication::primaryScreen();
    if (screen) {
        const QRect avail = screen->availableGeometry();
        if (avail.isValid()) {
            w = qBound(qMin(480, avail.width()), w, avail.width());
            h = qBound(qMin(440, avail.height()), h, avail.height());
            if (hasPos) {
                x = qBound(avail.left(), x, avail.right() - w + 1);
                y = qBound(avail.top(), y, avail.bottom() - h + 1);
            }
        }
    }

    QVariantMap map;
    map[QStringLiteral("x")] = x;
    map[QStringLiteral("y")] = y;
    map[QStringLiteral("hasPosition")] = hasPos && screen != nullptr;
    map[QStringLiteral("width")] = w;
    map[QStringLiteral("height")] = h;
    map[QStringLiteral("maximized")] = maximized;
    return map;
}

void AppPreferences::saveWindowGeometry(int x, int y, int width, int height, bool maximized) {
    Platform::AppSettings::Scope settings;
    if (!maximized && width > 0 && height > 0) {
        settings.setValue(QStringLiteral("window/x"), x);
        settings.setValue(QStringLiteral("window/y"), y);
        settings.setValue(QStringLiteral("window/width"), width);
        settings.setValue(QStringLiteral("window/height"), height);
    }
    settings.setValue(QStringLiteral("window/maximized"), maximized);
}

}
