#include "zalo_client_internal.h"
#include "call/call_bridge.h"
#include "fs/file_utils.h"
#include "models/rich_composer.h"
#include "platform/app_settings.h"
#include "platform/background_portal.h"
#include "platform/desktop_entry.h"
#include "platform/multimedia_support.h"
#include "platform/render_profile.h"
#include "platform/sound_engine.h"
#include "platform/system_tray.h"
#include "platform/theme_manager.h"
#include "platform/ui_state.h"
#include "platform/vulkan_probe.h"
#include "platform/window_frame.h"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTimer>
#include <QUrl>
#include <algorithm>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {
constexpr int kOpacitySaveDelayMs = 300;
}

void ZaloClient::setNotifyNewMessage(bool val) {
    if (m_notifyNewMessage != val) {
        m_notifyNewMessage = val;
        setPref(QStringLiteral("settings/notifyNewMessage"), m_notifyNewMessage, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setAntiPeeking(bool val) {
    if (m_antiPeeking == val) return;
    m_antiPeeking = val;
    setPref(QStringLiteral("settings/antiPeeking"), m_antiPeeking, &ZaloClient::settingsChanged);
}

void ZaloClient::setHideStrangers(bool val) {
    if (m_hideStrangers == val) return;
    m_hideStrangers = val;
    m_conversationModel->setHideStrangers(val);
    setPref(QStringLiteral("settings/hideStrangers"), m_hideStrangers, &ZaloClient::settingsChanged);
    rebuildContacts();
}

void ZaloClient::setRememberScrollPosition(bool val) {
    if (m_rememberScrollPosition == val) return;
    m_rememberScrollPosition = val;
    if (!val) {
        m_scrollAnchors.clear();
        m_scrollAnchorOrder.clear();
    }
    setPref(QStringLiteral("settings/rememberScrollPosition"), m_rememberScrollPosition, &ZaloClient::settingsChanged);
}

void ZaloClient::setNotifySound(bool val) {
    if (m_notifySound != val) {
        m_notifySound = val;
        setPref(QStringLiteral("settings/notifySound"), m_notifySound, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setNotifyWhileOpen(bool val) {
    if (m_notifyWhileOpen != val) {
        m_notifyWhileOpen = val;
        setPref(QStringLiteral("settings/notifyWhileOpen"), m_notifyWhileOpen, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setOwnMessageSide(const QString& side) {
    const QString normalized = side == QLatin1String("left") ? side : QStringLiteral("right");
    if (m_ownMessageSide == normalized) return;
    m_ownMessageSide = normalized;
    setPref(QStringLiteral("settings/ownMessageSide"), m_ownMessageSide, &ZaloClient::settingsChanged);
}

void ZaloClient::setChatBackgroundMode(const QString& mode) {
    const QString normalized = mode == QLatin1String("avatar") || mode == QLatin1String("custom")
                                  ? mode : QStringLiteral("none");
    if (m_chatBackgroundMode != normalized) {
        m_chatBackgroundMode = normalized;
        setPref(QStringLiteral("settings/chatBackgroundMode"), m_chatBackgroundMode, &ZaloClient::settingsChanged);
        emit currentConversationBackgroundChanged();
        if (m_chatBackgroundMode == QLatin1String("avatar") && !currentConversationIsGroup()) requestFullAvatar(m_currentConvId);
        emit callBackgroundAvatarChanged();
    }
}

void ZaloClient::setChatBackgroundOpacity(qreal opacity) {
    const qreal bounded = qBound(0.05, opacity, 0.90);
    if (!qFuzzyCompare(m_chatBackgroundOpacity, bounded)) {
        m_chatBackgroundOpacity = bounded;
        if (!m_opacitySaveTimer) {
            m_opacitySaveTimer = new QTimer(this);
            m_opacitySaveTimer->setSingleShot(true);
            m_opacitySaveTimer->setInterval(kOpacitySaveDelayMs);
            connect(m_opacitySaveTimer, &QTimer::timeout, this, &ZaloClient::saveChatBackgroundOpacity);
            connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() {
                if (m_opacitySaveTimer->isActive()) saveChatBackgroundOpacity();
            });
        }
        m_opacitySaveTimer->start();
        emit chatBackgroundOpacityChanged();
    }
}

void ZaloClient::saveChatBackgroundOpacity() {
    m_opacitySaveTimer->stop();
    Platform::AppSettings::setValue(QStringLiteral("settings/chatBackgroundOpacity"), m_chatBackgroundOpacity);
}

QString ZaloClient::currentConversationBackground() const {
    if (m_chatBackgroundMode == QLatin1String("avatar")) {
        if (!currentConversationIsGroup()) {
            const QString full = fullAvatarOf(m_currentConvId);
            if (!full.isEmpty()) return full;
        }
        return m_currentConvAvatar;
    }
    if (m_chatBackgroundMode == QLatin1String("custom") && !m_chatBackgroundImage.isEmpty())
        return QUrl::fromLocalFile(m_chatBackgroundImage).toString();
    return QString();
}

QString ZaloClient::callBackgroundAvatar() const {
    if (m_chatBackgroundMode != QLatin1String("avatar") || !m_calls) return {};
    const QString avatar = m_calls->peerAvatar();
    if (avatar.isEmpty()) return {};
    const QString full = fullAvatarOf(m_calls->peerUid());
    return full.isEmpty() ? avatar : full;
}

void ZaloClient::setChatBackgroundImage(const QString& urlOrPath) {
    const QString source = urlOrPath.startsWith(QLatin1String("file:"))
                              ? QUrl(urlOrPath).toLocalFile() : urlOrPath;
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

    m_chatBackgroundImage = target;
    m_chatBackgroundMode = QStringLiteral("custom");
    saveSession();
    emit settingsChanged();
    emit chatBackgroundImageChanged();
    emit currentConversationBackgroundChanged();
}

void ZaloClient::clearChatBackgroundImage() {
    bool changed = false;
    if (!m_chatBackgroundImage.isEmpty()) {
        QFile::remove(m_chatBackgroundImage);
        m_chatBackgroundImage.clear();
        changed = true;
        emit chatBackgroundImageChanged();
    }
    if (m_chatBackgroundMode == QLatin1String("custom")) {
        m_chatBackgroundMode = QStringLiteral("none");
        changed = true;
    }
    if (changed) {
        saveSession();
        emit settingsChanged();
        emit currentConversationBackgroundChanged();
    }
}

void ZaloClient::setShowLabelFolders(bool val) {
    if (m_showLabelFolders != val) {
        m_showLabelFolders = val;
        setPref(QStringLiteral("settings/showLabelFolders"), m_showLabelFolders, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setLabelFolderStyle(const QString& style) {
    if (style != QLatin1String("classic") && style != QLatin1String("squircle")
        && style != QLatin1String("outline") && style != QLatin1String("glass")) {
        return;
    }
    if (m_labelFolderStyle != style) {
        m_labelFolderStyle = style;
        setPref(QStringLiteral("settings/labelFolderStyle"), m_labelFolderStyle, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setLabelFolderBadge(const QString& badge) {
    if (badge != QLatin1String("initials") && badge != QLatin1String("folder")
        && badge != QLatin1String("tag")) {
        return;
    }
    if (m_labelFolderBadge != badge) {
        m_labelFolderBadge = badge;
        setPref(QStringLiteral("settings/labelFolderBadge"), m_labelFolderBadge, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setConversationLabelStyle(const QString& style) {
    if (style != QLatin1String("icon") && style != QLatin1String("pill")) return;
    if (m_conversationLabelStyle != style) {
        m_conversationLabelStyle = style;
        setPref(QStringLiteral("settings/conversationLabelStyle"), m_conversationLabelStyle, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setLabelFolderShowCount(bool val) {
    if (m_labelFolderShowCount != val) {
        m_labelFolderShowCount = val;
        setPref(QStringLiteral("settings/labelFolderShowCount"), m_labelFolderShowCount, &ZaloClient::settingsChanged);
    }
}

QString ZaloClient::currentDeviceSummary() const {
    const QString os = QSysInfo::prettyProductName().trimmed();
    const QString host = QSysInfo::machineHostName().trimmed();
    if (!os.isEmpty() && !host.isEmpty()) return os + QStringLiteral(" · ") + host;
    if (!os.isEmpty()) return os;
    if (!host.isEmpty()) return host;
    return QStringLiteral("Linux");
}

void ZaloClient::setComposerCompact(bool val) {
    if (m_composerCompact != val) {
        m_composerCompact = val;
        setPref(QStringLiteral("settings/composerCompact"), m_composerCompact, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setSendKey(const QString& key) {
    const QString normalized = key == QLatin1String("ctrlEnter") ? key : QStringLiteral("enter");
    if (m_sendKey == normalized) return;
    m_sendKey = normalized;
    m_composer->setCtrlEnterSends(m_sendKey == QLatin1String("ctrlEnter"));
    setPref(QStringLiteral("settings/sendKey"), m_sendKey, &ZaloClient::settingsChanged);
    emit composerSendHintChanged();
}

QString ZaloClient::composerSendHint() const {
    if (m_sendKey == QLatin1String("ctrlEnter")) {
        return L("Nhấn Ctrl+Enter để gửi, Enter để xuống dòng", "Press Ctrl+Enter to send, Enter for new line");
    }
    return L("Nhấn Enter để gửi, Shift + Enter để xuống dòng", "Press Enter to send, Shift + Enter for new line");
}

void ZaloClient::setMapProvider(const QString& provider) {
    const QString normalized = (provider == QLatin1String("google") || provider == QLatin1String("apple")
                                || provider == QLatin1String("osm") || provider == QLatin1String("here")
                                || provider == QLatin1String("waze") || provider == QLatin1String("vietmap"))
                               ? provider : QStringLiteral("google");
    if (m_mapProvider != normalized) {
        m_mapProvider = normalized;
        setPref(QStringLiteral("settings/mapProvider"), m_mapProvider, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setShowBusinessButton(bool val) {
    if (m_showBusinessButton != val) {
        m_showBusinessButton = val;
        if (!val) m_ui->closeBusinessTools();
        setPref(QStringLiteral("settings/showBusinessButton"), m_showBusinessButton, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setShowKikiButton(bool val) {
    if (m_showKikiButton != val) {
        m_showKikiButton = val;
        if (!val && m_currentNavigationTab == QLatin1String("kiki")) {
            setCurrentNavigationTab(QStringLiteral("messages"));
        }
        setPref(QStringLiteral("settings/showKikiButton"), m_showKikiButton, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setHardwareAcceleration(bool val) {
    if (m_hardwareAcceleration == val) return;
    m_hardwareAcceleration = val;
    if (val) m_hardwareAccelerationFailed = false;
    Platform::RenderGuard::setHardwareAccelerationEnabled(val);
    emit settingsChanged();
}

void ZaloClient::setRenderBackendChoice(const QString& choice) {
    const QString normalized = choice == QLatin1String("vulkan") ? choice : QStringLiteral("opengl");
    if (m_renderBackendChoice == normalized) return;
    m_renderBackendChoice = normalized;
    Platform::RenderGuard::setBackendChoice(normalized);
    emit settingsChanged();
}

bool ZaloClient::s_vulkanProbeDisabled = false;

void ZaloClient::disableVulkanProbeForTesting() {
    s_vulkanProbeDisabled = true;
}

void ZaloClient::finishVulkanProbe(int issue) {
    using Platform::VulkanProbe::Issue;
    m_vulkanProbeRunning = false;
    const int support = issue == static_cast<int>(Issue::None) ? 1 : -1;
    if (support < 0 && issue != static_cast<int>(Issue::CheckFailed)) setRenderBackendChoice(QStringLiteral("opengl"));
    if (m_vulkanSupport == support && m_vulkanIssue == issue) return;
    m_vulkanSupport = support;
    m_vulkanIssue = issue;
    emit vulkanSupportChanged();
}

void ZaloClient::probeVulkanSupport() {
    using Platform::VulkanProbe::Issue;
    if (m_vulkanProbeRunning || m_vulkanSupport > 0) return;
#if !QT_CONFIG(vulkan)
    finishVulkanProbe(static_cast<int>(Issue::NotBuilt));
#else
    if (s_vulkanProbeDisabled) {
        finishVulkanProbe(static_cast<int>(Issue::CheckFailed));
        return;
    }
    const QString platform = QGuiApplication::platformName();
    if (Platform::VulkanProbe::cachedVerdict(platform) > 0) {
        finishVulkanProbe(static_cast<int>(Issue::None));
        return;
    }
    m_vulkanProbeRunning = true;
    auto* proc = new QProcess(this);
    proc->setProcessChannelMode(QProcess::MergedChannels);
    auto* timer = new QTimer(proc);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, proc, [proc]() { proc->kill(); });
    connect(proc, &QProcess::finished, this, [this, proc, platform](int code, QProcess::ExitStatus status) {
        const Issue issue = status == QProcess::NormalExit ? Platform::VulkanProbe::issueFromExitCode(code) : Issue::CheckFailed;
        Platform::VulkanProbe::storeVerdict(platform, issue == Issue::None);
        finishVulkanProbe(static_cast<int>(issue));
        proc->deleteLater();
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        finishVulkanProbe(static_cast<int>(Issue::CheckFailed));
        proc->deleteLater();
    });
    timer->start(8000);
    proc->start(QCoreApplication::applicationFilePath(), {QStringLiteral("--probe-vulkan"), platform});
#endif
}

void ZaloClient::showRendererFallbackNotice(const QString& kind) {
    showNotice(kind == QLatin1String("crash")
                   ? L("Lần trước Zalos gặp sự cố khi vẽ bằng card đồ họa nên đã chuyển về chế độ thường (không dùng GPU).",
                       "Zalos ran into a problem drawing with the graphics card last time, so it switched back to normal mode (no GPU).")
                   : L("Máy này không dùng được Vulkan nên Zalos đã chuyển về chế độ thường (không dùng GPU).",
                       "Vulkan is not available on this machine, so Zalos switched back to normal mode (no GPU)."));
}

bool ZaloClient::defaultReactionIsCustom() const {
    for (const QVariant& option : defaultReactionOptions()) {
        if (option.toMap().value(QStringLiteral("key")).toString() == m_defaultReaction) return false;
    }
    return true;
}

QString ZaloClient::defaultReactionEmoji() const {
    for (const auto& r : kReactions) {
        if (m_defaultReaction == QLatin1String(r.key)) return QString::fromUtf8(r.emoji);
    }
    return QStringLiteral("👍");
}

void ZaloClient::setDefaultReaction(const QString& key) {
    bool valid = false;
    for (const auto& r : kReactions) {
        if (key == QLatin1String(r.key)) {
            valid = true;
            break;
        }
    }
    if (!valid || m_defaultReaction == key) return;
    m_defaultReaction = key;
    setPref(QStringLiteral("settings/defaultReaction"), m_defaultReaction, &ZaloClient::settingsChanged);
}

QVariantList ZaloClient::defaultReactionPickerRows() const {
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

QVariantList ZaloClient::defaultReactionOptions() const {
    static constexpr const char* kCuratedKeys[] = {
        "like", "heart", "haha", "wow", "cry", "angry",
        "ok", "thanks", "love", "kiss", "handclap", "peace"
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

int ZaloClient::normalizeInterfaceScale(int pct) {
    return Platform::ThemeManager::normalizeScalePercent(pct);
}

void ZaloClient::setInterfaceScale(int pct) {
    const int normalized = normalizeInterfaceScale(pct);
    if (m_interfaceScale == normalized) return;
    m_interfaceScale = normalized;
    Platform::AppSettings::Scope settings;
    settings.setValue("appearance/interfaceScale", m_interfaceScale);
    if (Platform::ThemeManager::s_instance) {
        Platform::ThemeManager::s_instance->setInterfaceScalePercent(m_interfaceScale);
        if (m_messageModel) m_messageModel->setUiScale(Platform::ThemeManager::s_instance->uiScale());
    } else if (m_messageModel && m_interfaceScale > 0) {
        m_messageModel->setUiScale(m_interfaceScale / 100.0);
    }
    emit settingsChanged();
}

int ZaloClient::stepInterfaceScale(int delta) {
    const int dir = delta > 0 ? 1 : (delta < 0 ? -1 : 0);
    const int next = std::clamp(m_interfaceScale + dir * Platform::ThemeManager::kInterfaceScaleStep,
                                Platform::ThemeManager::kMinInterfaceScale,
                                Platform::ThemeManager::kMaxInterfaceScale);
    setInterfaceScale(next);
    return m_interfaceScale;
}

int ZaloClient::resetInterfaceScale() {
    setInterfaceScale(100);
    return m_interfaceScale;
}

void ZaloClient::setCustomWindowFrame(bool on) {
    if (m_customWindowFrame == on) return;
    m_customWindowFrame = on;
    Platform::WindowFrame::setCustomFrameEnabled(on);
    emit settingsChanged();
}

void ZaloClient::restartApp() {
    emit restartRequested();
}

QString ZaloClient::appVersion() const {
#ifdef ZALOS_APP_VERSION
    return QStringLiteral(ZALOS_APP_VERSION);
#else
    return QCoreApplication::applicationVersion();
#endif
}

QString ZaloClient::qtRuntimeVersion() const {
    return QString::fromLatin1(qVersion());
}

bool ZaloClient::multimediaAvailable() const {
    return Platform::MultimediaSupport::available();
}

QString ZaloClient::rendererBackend() const {
    switch (QQuickWindow::graphicsApi()) {
    case QSGRendererInterface::Vulkan:
        return QStringLiteral("Vulkan");
    case QSGRendererInterface::OpenGL:
        return QStringLiteral("OpenGL");
    case QSGRendererInterface::Software:
        return L("Phần mềm", "Software");
    default:
        return L("Mặc định", "Default");
    }
}

bool ZaloClient::softwareRenderer() const {
    return QQuickWindow::graphicsApi() == QSGRendererInterface::Software
        || QQuickWindow::sceneGraphBackend().compare(QLatin1String("software"), Qt::CaseInsensitive) == 0
        || qEnvironmentVariable("QT_QUICK_BACKEND").compare(QLatin1String("software"), Qt::CaseInsensitive) == 0;
}

QString ZaloClient::platformName() const {
    return QGuiApplication::platformName();
}

void ZaloClient::setStartHiddenInTray(bool val) {
    if (m_startHiddenInTray != val) {
        m_startHiddenInTray = val;
        setPref(QStringLiteral("settings/startHiddenInTray"), m_startHiddenInTray, &ZaloClient::settingsChanged);
    }
}

void ZaloClient::setBlockTyping(bool val) {
    if (m_blockTyping != val) {
        m_blockTyping = val;
        setPref(QStringLiteral("privacy/blockTyping"), m_blockTyping, &ZaloClient::privacySettingsChanged);
    }
}

void ZaloClient::setBlockDelivered(bool val) {
    if (m_blockDelivered != val) {
        m_blockDelivered = val;
        setPref(QStringLiteral("privacy/blockDelivered"), m_blockDelivered, &ZaloClient::privacySettingsChanged);
    }
}

void ZaloClient::setBlockSeen(bool val) {
    if (m_blockSeen != val) {
        m_blockSeen = val;
        setPref(QStringLiteral("privacy/blockSeen"), m_blockSeen, &ZaloClient::privacySettingsChanged);
    }
}

void ZaloClient::setCloseToTray(bool val) {
    if (m_closeToTray == val) return;
    m_closeToTray = val;
    setPref(QStringLiteral("settings/closeToTray"), m_closeToTray, &ZaloClient::settingsChanged);
}

void ZaloClient::setTrayMonochrome(bool val) {
    if (m_trayMonochrome == val) return;
    m_trayMonochrome = val;
    setPref(QStringLiteral("settings/trayMonochrome"), m_trayMonochrome, &ZaloClient::settingsChanged);
}

bool ZaloClient::trayAvailable() const {
    if (m_trayAvailableOverride >= 0) return m_trayAvailableOverride != 0;
    const auto* tray = Platform::SystemTrayController::s_instance;
    return tray && tray->cachedAvailable();
}

QString ZaloClient::autostartFilePath() {
    const QString snapData = qEnvironmentVariable("SNAP_USER_DATA");
    if (qEnvironmentVariableIsSet("SNAP") && !snapData.isEmpty()) return snapData + "/.config/autostart/zalos.desktop";
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/autostart/zalos.desktop";
}

bool ZaloClient::startWithSystem() const {
    if (Platform::BackgroundPortal::inFlatpak()) return Platform::AppSettings::value("settings/flatpakAutostart", false).toBool();
    return QFile::exists(autostartFilePath());
}

void ZaloClient::setStartWithSystem(bool val) {
    if (Platform::BackgroundPortal::inFlatpak()) {
        if (!m_backgroundPortal) {
            m_backgroundPortal = new Platform::BackgroundPortal(this);
            connect(m_backgroundPortal, &Platform::BackgroundPortal::finished, this, [this](bool ok, bool autostart) {
                const bool wanted = Platform::AppSettings::value("settings/flatpakAutostartWanted", false).toBool();
                Platform::AppSettings::setValue("settings/flatpakAutostart", ok && autostart);
                if (wanted && !(ok && autostart)) {
                    emit notice(ok ? L("Hệ thống chưa cho phép Zalos khởi động cùng máy.", "The system didn't allow Zalos to start at login.")
                                   : L("Máy này chưa hỗ trợ cho Zalos khởi động cùng hệ thống.", "Starting Zalos at login isn't available on this computer."));
                }
                emit settingsChanged();
            });
        }
        Platform::AppSettings::setValue("settings/flatpakAutostartWanted", val);
        m_backgroundPortal->requestAutostart(val, L("Mở Zalos khi đăng nhập để nhận tin nhắn", "Open Zalos at login to receive messages"));
        return;
    }
    const QString path = autostartFilePath();
    if (val == QFile::exists(path)) return;
    if (!val) {
        QFile::remove(path);
    } else {
        const QString exe = qEnvironmentVariableIsSet("SNAP")
                                ? qEnvironmentVariable("SNAP_NAME", QStringLiteral("zalos"))
                                : (Fs::FileUtils::trustedAppImagePath().isEmpty() ? QCoreApplication::applicationFilePath() : Fs::FileUtils::trustedAppImagePath());
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            emit notice(L("Không tạo được mục khởi động cùng hệ thống.", "Couldn't create the autostart entry."));
            return;
        }
        file.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=Zalos\nComment=Zalo cho Linux\n"
                                  "Exec=%1 --autostart\nIcon=zalos\nTerminal=false\nStartupNotify=false\n"
                                  "X-GNOME-Autostart-enabled=true\n").arg(Platform::desktopEntryExecQuote(exe)).toUtf8());
    }
    emit settingsChanged();
}

void ZaloClient::setSelectedRingtone(const QString& val) {
    if (m_selectedRingtone != val) {
        m_selectedRingtone = val;
        setPref(QStringLiteral("sound/selectedRingtone"), m_selectedRingtone, &ZaloClient::soundSettingsChanged);
    }
}

void ZaloClient::setSelectedRingback(const QString& val) {
    if (m_selectedRingback != val) {
        m_selectedRingback = val;
        setPref(QStringLiteral("sound/selectedRingback"), m_selectedRingback, &ZaloClient::soundSettingsChanged);
    }
}

void ZaloClient::setSelectedNotiSound(const QString& val) {
    if (m_selectedNotiSound != val) {
        m_selectedNotiSound = val;
        setPref(QStringLiteral("sound/selectedNotiSound"), m_selectedNotiSound, &ZaloClient::soundSettingsChanged);
    }
}

QString ZaloClient::customSoundLabel(const QString& key) const {
    if (!Platform::SoundEngine::isSystemKey(key)) return {};
    const QFileInfo fi(key.mid(7));
    return fi.fileName();
}

QString ZaloClient::soundKeyFromFileUrl(const QString& fileUrl) const {
    const QUrl u(fileUrl);
    const QString local = u.isLocalFile() ? u.toLocalFile() : fileUrl;
    if (local.isEmpty() || !QFileInfo::exists(local)) return {};
    return QStringLiteral("system:") + local;
}

void ZaloClient::playSoundPreview(const QString& soundType, const QString& soundKey) {
    if (soundKey == QLatin1String("none")) {
        stopSoundPreview();
        return;
    }
    m_currentPreviewSound = soundKey;
    m_currentPreviewType = soundType;
    m_isPreviewPlaying = true;
    emit previewPlayingChanged();
    const QString kind = (soundType == QLatin1String("ringtone") || soundType == QLatin1String("ringback"))
                             ? soundType
                             : QStringLiteral("notification");
    m_sound->play(kind, soundKey, false);

    if (!m_previewTimer) {
        m_previewTimer = new QTimer(this);
        m_previewTimer->setSingleShot(true);
        connect(m_previewTimer, &QTimer::timeout, this, [this]() {
            m_isPreviewPlaying = false;
            m_currentPreviewSound.clear();
            m_currentPreviewType.clear();
            emit previewPlayingChanged();
        });
    }
    m_previewTimer->start(Platform::SoundEngine::isSystemKey(soundKey) ? 8000
                                                                         : qMax(300, Platform::SoundEngine::durationMs(soundKey)));
}

void ZaloClient::stopSoundPreview() {
    if (m_previewTimer) m_previewTimer->stop();
    m_sound->stop();
    m_isPreviewPlaying = false;
    m_currentPreviewSound.clear();
    m_currentPreviewType.clear();
    emit previewPlayingChanged();
}

QVariantMap ZaloClient::windowGeometry() const {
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

void ZaloClient::saveWindowGeometry(int x, int y, int width, int height, bool maximized) {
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
