#include "system_tray.h"
#include "system_tray_icon.h"
#include "fs/file_utils.h"

#include <QGuiApplication>
#include <QRegularExpression>
#include <QStandardPaths>

namespace Zalos::Core::Platform {

QByteArray SystemTrayController::toSniArgb32(const QImage& image) {
    return TrayIcon::toSniArgb32(image);
}

SystemTrayController::SystemTrayController(QObject* parent)
    : QObject(parent) {
    s_instance = this;
    QObject::connect(this, &QObject::destroyed, [](QObject* gone) {
        if (static_cast<QObject*>(s_instance) == gone) s_instance = nullptr;
    });
    m_offlineDelay.setSingleShot(true);
    m_offlineDelay.setInterval(8000);
    connect(&m_offlineDelay, &QTimer::timeout, this, [this]() {
        m_offline = true;
        refreshIconAndTooltip();
    });
    setupMenu();
    m_badgeImage = createBadgeImage(0, false, false);
    retranslate();
    setupDbus();
}

SystemTrayController::~SystemTrayController() {
    shutdown();
}

void SystemTrayController::seedAvailabilitySync() {
    setAvailable(isSystemTrayAvailable());
}

void SystemTrayController::setAvailable(bool available) {
    if (m_hostAvailable == available) return;
    m_hostAvailable = available;
    emit availabilityChanged();
}

void SystemTrayController::setupMenu() {
    auto addAct = [this](bool checkable = false) {
        auto* a = new QAction(this);
        if (checkable) a->setCheckable(true);
        m_menuActions.append(a);
        return a;
    };
    auto addSep = [this]() {
        auto* a = new QAction(this);
        a->setSeparator(true);
        m_menuActions.append(a);
        return a;
    };

    m_callStatusAction = addAct();
    connect(m_callStatusAction, &QAction::triggered, this, &SystemTrayController::showCallWindowRequested);

    m_callAcceptAction = addAct();
    connect(m_callAcceptAction, &QAction::triggered, this, [this]() { emit acceptCallRequested(false); });

    m_callAcceptNoCamAction = addAct();
    connect(m_callAcceptNoCamAction, &QAction::triggered, this, [this]() { emit acceptCallRequested(true); });

    m_callRejectAction = addAct();
    connect(m_callRejectAction, &QAction::triggered, this, &SystemTrayController::rejectCallRequested);

    m_callMuteAction = addAct(true);
    connect(m_callMuteAction, &QAction::triggered, this, &SystemTrayController::toggleCallMuteRequested);

    m_callSpeakerAction = addAct(true);
    connect(m_callSpeakerAction, &QAction::triggered, this, &SystemTrayController::toggleCallSpeakerRequested);

    m_callCameraAction = addAct(true);
    connect(m_callCameraAction, &QAction::triggered, this, &SystemTrayController::toggleCallCameraRequested);

    m_callScreenShareAction = addAct(true);
    connect(m_callScreenShareAction, &QAction::triggered, this, &SystemTrayController::toggleCallScreenShareRequested);

    m_callHangupAction = addAct();
    connect(m_callHangupAction, &QAction::triggered, this, &SystemTrayController::hangupCallRequested);

    m_callSeparator = addSep();
    for (QAction* a : {m_callStatusAction, m_callAcceptAction, m_callAcceptNoCamAction, m_callRejectAction,
                       m_callMuteAction, m_callSpeakerAction, m_callCameraAction, m_callScreenShareAction,
                       m_callHangupAction, m_callSeparator}) {
        a->setVisible(false);
    }

    m_openAction = addAct();
    connect(m_openAction, &QAction::triggered, this, &SystemTrayController::toggleWindowRequested);

    m_markAllReadAction = addAct();
    m_markAllReadAction->setVisible(false);
    m_markAllReadAction->setEnabled(false);
    connect(m_markAllReadAction, &QAction::triggered, this, &SystemTrayController::markAllReadRequested);

    m_settingsAction = addAct();
    connect(m_settingsAction, &QAction::triggered, this, &SystemTrayController::openSettingsRequested);

    m_notificationsAction = addAct(true);
    m_notificationsAction->setChecked(m_notificationsEnabled);
    connect(m_notificationsAction, &QAction::triggered, this, &SystemTrayController::notificationsToggled);

    m_antiPeekAction = addAct(true);
    connect(m_antiPeekAction, &QAction::triggered, this, &SystemTrayController::antiPeekingToggled);

    m_hideStrangersAction = addAct(true);
    connect(m_hideStrangersAction, &QAction::triggered, this, &SystemTrayController::hideStrangersToggled);

    m_separator2 = addSep();

    m_quitAction = addAct();
    connect(m_quitAction, &QAction::triggered, this, &SystemTrayController::quitRequested);
}

SniPixmapList SystemTrayController::sniPixmaps() const {
    if (m_badgeImage.isNull()) return {};
    return {SniPixmap{m_badgeImage.width(), m_badgeImage.height(), toSniArgb32(m_badgeImage)}};
}

QString SystemTrayController::sniIconName() const {
    return m_monochromeIcon && !m_symbolicThemeDir.isEmpty() ? QString::fromLatin1(kSymbolicIconName) : QString();
}

SniPixmapList SystemTrayController::sniOverlayPixmaps() const {
    if (m_overlayImage.isNull()) return {};
    return {SniPixmap{m_overlayImage.width(), m_overlayImage.height(), toSniArgb32(m_overlayImage)}};
}

QString SystemTrayController::installSymbolicIcon(const QString& baseDir) {
    return TrayIcon::installSymbolicIcon(baseDir);
}

bool SystemTrayController::installUserSymbolicIcon() {
    return TrayIcon::installUserSymbolicIcon(kSymbolicIconName);
}

SniToolTip SystemTrayController::sniToolTip() const {
    SniToolTip tip;
    const int nl = m_toolTip.indexOf(QLatin1Char('\n'));
    if (nl < 0) {
        tip.title = m_toolTip;
    } else {
        tip.title = m_toolTip.left(nl);
        tip.subTitle = m_toolTip.mid(nl + 1);
    }
    return tip;
}

QVariantMap SystemTrayController::actionProperties(const QAction* action, const QStringList& filter) const {
    QVariantMap props;
    auto want = [&filter](const QString& k) { return filter.isEmpty() || filter.contains(k); };
    if (action->isSeparator()) {
        if (want(QStringLiteral("type"))) props.insert(QStringLiteral("type"), QStringLiteral("separator"));
        if (want(QStringLiteral("visible"))) props.insert(QStringLiteral("visible"), action->isVisible());
        return props;
    }
    if (want(QStringLiteral("label"))) props.insert(QStringLiteral("label"), action->text());
    if (want(QStringLiteral("visible"))) props.insert(QStringLiteral("visible"), action->isVisible());
    if (want(QStringLiteral("enabled"))) props.insert(QStringLiteral("enabled"), action->isEnabled());
    if (action->isCheckable()) {
        if (want(QStringLiteral("toggle-type"))) props.insert(QStringLiteral("toggle-type"), QStringLiteral("checkmark"));
        if (want(QStringLiteral("toggle-state"))) props.insert(QStringLiteral("toggle-state"), action->isChecked() ? 1 : 0);
    }
    return props;
}

DbusMenuLayoutItem SystemTrayController::menuLayout(int parentId, int recursionDepth,
                                                    const QStringList& propertyNames) const {
    DbusMenuLayoutItem root;
    root.id = parentId;
    if (parentId != 0) return root;
    root.properties.insert(QStringLiteral("children-display"), QStringLiteral("submenu"));
    if (recursionDepth == 0) return root;
    for (int i = 0; i < m_menuActions.size(); ++i) {
        DbusMenuLayoutItem child;
        child.id = i + 1;
        child.properties = actionProperties(m_menuActions.at(i), propertyNames);
        root.children.append(QVariant::fromValue(child));
    }
    return root;
}

DbusMenuItemPropsList SystemTrayController::menuGroupProperties(const QList<int>& ids,
                                                                const QStringList& propertyNames) const {
    DbusMenuItemPropsList list;
    for (int id : ids) {
        if (id == 0) {
            list.append(DbusMenuItemProps{0, QVariantMap{{QStringLiteral("children-display"), QStringLiteral("submenu")}}});
        } else if (id > 0 && id <= m_menuActions.size()) {
            list.append(DbusMenuItemProps{id, actionProperties(m_menuActions.at(id - 1), propertyNames)});
        }
    }
    return list;
}

QVariant SystemTrayController::menuProperty(int id, const QString& name) const {
    if (id == 0) {
        if (name == QLatin1String("children-display")) return QStringLiteral("submenu");
        return {};
    }
    if (id < 1 || id > m_menuActions.size()) return {};
    return actionProperties(m_menuActions.at(id - 1), {name}).value(name);
}

QVariantList SystemTrayController::menuSnapshot() const {
    QVariantList out;
    for (int i = 0; i < m_menuActions.size(); ++i) {
        QVariantMap entry = actionProperties(m_menuActions.at(i), {});
        entry.insert(QStringLiteral("id"), i + 1);
        out.append(entry);
    }
    return out;
}

bool SystemTrayController::triggerMenuItem(int id) {
    if (id < 1 || id > m_menuActions.size()) return false;
    QAction* a = m_menuActions.at(id - 1);
    if (!a || a->isSeparator() || !a->isEnabled()) return false;
    a->trigger();
    notifyMenuChanged();
    return true;
}

void SystemTrayController::notifyMenuChanged() {
    ++m_menuRevision;
    notifyMenuLayoutUpdated();
}

bool SystemTrayController::syncMarkAllReadAction() {
    if (!m_markAllReadAction) return false;
    const bool canMark = m_unreadCount > 0 && !m_locked;
    if (m_markAllReadAction->isVisible() == canMark && m_markAllReadAction->isEnabled() == canMark) return false;
    m_markAllReadAction->setVisible(canMark);
    m_markAllReadAction->setEnabled(canMark);
    return true;
}

void SystemTrayController::setLanguage(const QString& lang) {
    const QString next = lang == QLatin1String("en") ? QStringLiteral("en") : QStringLiteral("vi");
    if (m_language == next) return;
    m_language = next;
    retranslate();
}

void SystemTrayController::setCallState(const QString& phase, const QString& peerName, bool isVideo,
                                        bool muted, bool speakerOff, bool cameraOn, bool screenShareOn) {
    const bool active = !phase.isEmpty() && phase != QLatin1String("ended");
    const QString normalizedPhase = active ? phase : QString();
    const QString normalizedPeer = active ? peerName : QString();
    if (m_callPhase == normalizedPhase && m_callPeerName == normalizedPeer
        && m_callIsVideo == isVideo && m_callMuted == muted
        && m_callSpeakerOff == speakerOff && m_callCameraOn == cameraOn
        && m_callScreenShareOn == screenShareOn) {
        return;
    }
    m_callPhase = normalizedPhase;
    m_callPeerName = normalizedPeer;
    m_callIsVideo = active && isVideo;
    m_callMuted = active && muted;
    m_callSpeakerOff = active && speakerOff;
    m_callCameraOn = active && cameraOn;
    m_callScreenShareOn = active && screenShareOn;
    retranslate();
}

QString SystemTrayController::callPeerLabel() const {
    return m_callPeerName.isEmpty() ? L(QStringLiteral("Người dùng Zalo"), QStringLiteral("Zalo user")) : m_callPeerName;
}

void SystemTrayController::retranslate() {
    const bool active = !m_callPhase.isEmpty() && m_callPhase != QLatin1String("ended");
    const bool incoming = m_callPhase == QLatin1String("incoming");
    const bool inCall = active && !incoming;
    const QString peer = callPeerLabel();
    if (m_callStatusAction) {
        m_callStatusAction->setVisible(active);
        m_callStatusAction->setText(
            incoming ? L(QStringLiteral("Cuộc gọi đến: %1 (Mở cửa sổ)"), QStringLiteral("Incoming call: %1 (Open window)")).arg(peer)
                     : L(QStringLiteral("Đang gọi: %1 (Mở cửa sổ)"), QStringLiteral("In call: %1 (Open window)")).arg(peer));
    }
    if (m_callAcceptAction) {
        m_callAcceptAction->setVisible(incoming);
        m_callAcceptAction->setText(m_callIsVideo ? L(QStringLiteral("Trả lời bằng video"), QStringLiteral("Answer with video"))
                                                  : L(QStringLiteral("Trả lời cuộc gọi"), QStringLiteral("Answer call")));
    }
    if (m_callAcceptNoCamAction) {
        m_callAcceptNoCamAction->setVisible(incoming && m_callIsVideo);
        m_callAcceptNoCamAction->setText(L(QStringLiteral("Trả lời không mở camera"), QStringLiteral("Answer without camera")));
    }
    if (m_callRejectAction) {
        m_callRejectAction->setVisible(incoming);
        m_callRejectAction->setText(L(QStringLiteral("Từ chối cuộc gọi"), QStringLiteral("Decline call")));
    }
    if (m_callMuteAction) {
        m_callMuteAction->setVisible(inCall);
        m_callMuteAction->setChecked(m_callMuted);
        m_callMuteAction->setText(L(QStringLiteral("Tắt micro"), QStringLiteral("Mute microphone")));
    }
    if (m_callSpeakerAction) {
        m_callSpeakerAction->setVisible(inCall);
        m_callSpeakerAction->setChecked(m_callSpeakerOff);
        m_callSpeakerAction->setText(L(QStringLiteral("Tắt loa"), QStringLiteral("Mute speaker")));
    }
    if (m_callCameraAction) {
        m_callCameraAction->setVisible(inCall && m_callIsVideo);
        m_callCameraAction->setChecked(m_callCameraOn);
        m_callCameraAction->setText(L(QStringLiteral("Bật camera"), QStringLiteral("Camera on")));
    }
    if (m_callScreenShareAction) {
        m_callScreenShareAction->setVisible(m_callPhase == QLatin1String("connected"));
        m_callScreenShareAction->setChecked(m_callScreenShareOn);
        m_callScreenShareAction->setText(L(QStringLiteral("Chia sẻ màn hình"), QStringLiteral("Share screen")));
    }
    if (m_callHangupAction) {
        m_callHangupAction->setVisible(inCall);
        m_callHangupAction->setText(L(QStringLiteral("Kết thúc cuộc gọi"), QStringLiteral("End call")));
    }
    if (m_callSeparator) m_callSeparator->setVisible(active);

    if (m_openAction) {
        m_openAction->setText(m_windowVisible ? L(QStringLiteral("Ẩn Zalos"), QStringLiteral("Hide Zalos"))
                                              : L(QStringLiteral("Mở Zalos"), QStringLiteral("Open Zalos")));
    }
    if (m_markAllReadAction) {
        syncMarkAllReadAction();
        m_markAllReadAction->setText(L(QStringLiteral("Đánh dấu đã đọc"), QStringLiteral("Mark as read")));
    }
    if (m_settingsAction) m_settingsAction->setText(L(QStringLiteral("Cài đặt"), QStringLiteral("Settings")));
    if (m_notificationsAction) m_notificationsAction->setText(L(QStringLiteral("Thông báo"), QStringLiteral("Notifications")));
    if (m_antiPeekAction) m_antiPeekAction->setText(L(QStringLiteral("Chống nhìn lén"), QStringLiteral("Anti-peeking")));
    if (m_hideStrangersAction) m_hideStrangersAction->setText(L(QStringLiteral("Ẩn người lạ"), QStringLiteral("Hide strangers")));
    if (m_quitAction) m_quitAction->setText(L(QStringLiteral("Thoát hoàn toàn"), QStringLiteral("Quit")));
    notifyMenuChanged();
    refreshIconAndTooltip();
}

void SystemTrayController::setWindowVisible(bool visible) {
    if (m_windowVisible == visible) return;
    m_windowVisible = visible;
    if (m_openAction) {
        m_openAction->setText(visible ? L(QStringLiteral("Ẩn Zalos"), QStringLiteral("Hide Zalos"))
                                      : L(QStringLiteral("Mở Zalos"), QStringLiteral("Open Zalos")));
    }
    notifyMenuChanged();
}

void SystemTrayController::setUnreadCount(int count, bool hasMentions, bool mutedOnly) {
    if (m_unreadCount == count && m_hasMentions == hasMentions && m_mutedOnly == mutedOnly) return;
    m_unreadCount = count;
    m_hasMentions = hasMentions;
    m_mutedOnly = mutedOnly;
    if (syncMarkAllReadAction()) notifyMenuChanged();
    refreshIconAndTooltip();
    broadcastLauncherUnreadCount();
}

QStringList SystemTrayController::launcherDesktopFiles() {
    QStringList names;
    auto add = [&names](QString name) {
        name = name.trimmed();
        if (name.startsWith(QLatin1String("application://"))) name = name.mid(14);
        if (name.isEmpty()) return;
        if (!name.endsWith(QLatin1String(".desktop"))) name += QLatin1String(".desktop");
        if (!names.contains(name)) names << name;
    };
    add(QGuiApplication::desktopFileName());
    const QString appImage = Fs::FileUtils::trustedAppImagePath().section(QLatin1Char('/'), -1);
    if (!appImage.isEmpty()) {
        static const QRegularExpression appImageSuffix(QStringLiteral("\\.AppImage$"), QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression unsafeRun(QStringLiteral("[^A-Za-z0-9._-]+"));
        static const QRegularExpression edgeDashes(QStringLiteral("^-+|-+$"));
        QString base = appImage;
        base.remove(appImageSuffix);
        base.replace(unsafeRun, QStringLiteral("-"));
        add(base.remove(edgeDashes));
    }
    add(QStringLiteral("zalos"));
    return names;
}

QImage SystemTrayController::dimmedImage(const QImage& source) {
    return TrayIcon::dimmedImage(source);
}

QImage SystemTrayController::symbolicIconImage(const QColor& tint) {
    return TrayIcon::symbolicIconImage(tint);
}

void SystemTrayController::setIconAppearance(bool monochrome, bool panelDark) {
    if (m_monochromeIcon == monochrome && m_panelDark == panelDark) return;
    m_monochromeIcon = monochrome;
    m_panelDark = panelDark;
    m_baseImage = QImage();
    if (monochrome && m_symbolicThemeDir.isEmpty()) {
        m_symbolicThemeDir = installSymbolicIcon(
            QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/tray-icons"));
        installUserSymbolicIcon();
    }
    m_lastBadgeCount = -1;
    refreshIconAndTooltip();
}

void SystemTrayController::setOffline(bool offline) {
    if (!offline) {
        m_offlineDelay.stop();
        if (!m_offline) return;
        m_offline = false;
        refreshIconAndTooltip();
        return;
    }
    if (m_offline || m_offlineDelay.isActive()) return;
    m_offlineDelay.start();
}

void SystemTrayController::setPaused(bool paused) {
    if (m_paused == paused) return;
    m_paused = paused;
    refreshIconAndTooltip();
}

void SystemTrayController::setAntiPeeking(bool on) {
    if (m_antiPeekAction && m_antiPeekAction->isChecked() != on) {
        m_antiPeekAction->setChecked(on);
        notifyMenuChanged();
    }
    if (m_antiPeeking == on) return;
    m_antiPeeking = on;
    refreshIconAndTooltip();
}

void SystemTrayController::setHideStrangers(bool on) {
    if (m_hideStrangersAction && m_hideStrangersAction->isChecked() != on) {
        m_hideStrangersAction->setChecked(on);
        notifyMenuChanged();
    }
}

void SystemTrayController::setNotificationsEnabled(bool on) {
    if (m_notificationsAction && m_notificationsAction->isChecked() != on) {
        m_notificationsAction->setChecked(on);
        notifyMenuChanged();
    }
    m_notificationsEnabled = on;
}

void SystemTrayController::setLocked(bool locked) {
    if (m_locked == locked) return;
    m_locked = locked;
    if (syncMarkAllReadAction()) notifyMenuChanged();
}

void SystemTrayController::refreshIconAndTooltip() {
    const bool dimmed = m_offline || m_paused;
    const QString callKey = (!m_callPhase.isEmpty() && m_callPhase != QLatin1String("ended"))
        ? (m_callPhase == QLatin1String("connected") ? QStringLiteral("connected") : QStringLiteral("active"))
        : QString();
    if (m_unreadCount != m_lastBadgeCount || m_hasMentions != m_lastBadgeMentions || m_mutedOnly != m_lastBadgeMutedOnly
        || m_antiPeeking != m_lastBadgeAntiPeeking || callKey != m_lastBadgeCallPhase || dimmed != m_lastBadgeDimmed) {
        m_lastBadgeDimmed = dimmed;
        m_lastBadgeCount = m_unreadCount;
        m_lastBadgeMentions = m_hasMentions;
        m_lastBadgeMutedOnly = m_mutedOnly;
        m_lastBadgeAntiPeeking = m_antiPeeking;
        m_lastBadgeCallPhase = callKey;
        const bool hadOverlay = !m_overlayImage.isNull();
        if (m_monochromeIcon) {
            m_overlayImage = createBadgeImage(m_unreadCount, m_hasMentions, m_mutedOnly, true);
            m_badgeImage = m_baseImage;
        } else {
            m_badgeImage = createBadgeImage(m_unreadCount, m_hasMentions, m_mutedOnly);
            m_overlayImage = QImage();
        }
        if (dimmed) m_badgeImage = dimmedImage(m_badgeImage);
        notifySniIconChanged(hadOverlay || !m_overlayImage.isNull());
    }
    QString tip;
    if (m_paused) {
        tip += L(QStringLiteral("Tạm dừng vì Zalo đang mở ở nơi khác. Mở Zalos để kết nối lại\n"),
                 QStringLiteral("Paused because Zalo is open elsewhere. Open Zalos to reconnect\n"));
    } else if (m_offline) {
        tip += L(QStringLiteral("Đang mất kết nối, Zalos sẽ tự kết nối lại\n"),
                 QStringLiteral("Offline, Zalos will reconnect automatically\n"));
    }
    if (!m_callPhase.isEmpty() && m_callPhase != QLatin1String("ended")) {
        const QString peer = callPeerLabel();
        if (m_callPhase == QLatin1String("incoming")) {
            tip += L(QStringLiteral("Cuộc gọi đến: %1\n"), QStringLiteral("Incoming call: %1\n")).arg(peer);
        } else if (m_callPhase == QLatin1String("connected")) {
            tip += L(QStringLiteral("Đang trong cuộc gọi: %1%2\n"), QStringLiteral("In call: %1%2\n"))
                       .arg(peer, m_callMuted ? L(QStringLiteral(" (Đã tắt micro)"), QStringLiteral(" (Muted)")) : QString());
        } else {
            tip += L(QStringLiteral("Đang gọi: %1\n"), QStringLiteral("Calling: %1\n")).arg(peer);
        }
    }
    tip += m_unreadCount > 0
        ? L(QStringLiteral("Zalos - Có %1 tin nhắn chưa đọc"), QStringLiteral("Zalos - %1 unread messages")).arg(m_unreadCount)
        : L(QStringLiteral("Zalos - Ứng dụng chat bảo mật cho Linux"), QStringLiteral("Zalos - private chat for Linux"));
    if (m_hasMentions) tip += L(QStringLiteral("\nCó tin nhắn nhắc tên bạn (@)"), QStringLiteral("\nYou were mentioned (@)"));
    if (m_antiPeeking) tip += L(QStringLiteral("\nĐang bật chống nhìn lén"), QStringLiteral("\nAnti-peeking is on"));
    if (m_toolTip != tip) {
        m_toolTip = tip;
        notifySniToolTipChanged();
    }
}

QImage SystemTrayController::createBadgeImage(int count, bool hasMentions, bool mutedOnly, bool overlayOnly) {
    return TrayIcon::createBadgeImage(m_baseImage, TrayIcon::BadgeParams{
        count, hasMentions, mutedOnly, overlayOnly, m_antiPeeking, m_monochromeIcon, m_panelDark, m_callPhase
    });
}

}
