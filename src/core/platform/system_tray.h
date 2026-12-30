#pragma once

#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

#include <QAction>
#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class QDBusServiceWatcher;

namespace Zalos::Core::Platform {

struct SniPixmap {
    int width{0};
    int height{0};
    QByteArray data;
};
using SniPixmapList = QList<SniPixmap>;

struct SniToolTip {
    QString iconName;
    SniPixmapList iconPixmap;
    QString title;
    QString subTitle;
};

struct DbusMenuLayoutItem {
    int id{0};
    QVariantMap properties;
    QVariantList children;
};

struct DbusMenuItemProps {
    int id{0};
    QVariantMap properties;
};
using DbusMenuItemPropsList = QList<DbusMenuItemProps>;

namespace Detail {
class StatusNotifierAdaptor;
class DbusMenuAdaptor;
}

class SystemTrayController : public QObject {
    Q_OBJECT

public:
    static inline SystemTrayController* s_instance = nullptr;
    explicit SystemTrayController(QObject* parent = nullptr);
    ~SystemTrayController() override;

    static void registerDbusTypes();
    static bool isSystemTrayAvailable();
    static QByteArray toSniArgb32(const QImage& image);

    bool cachedAvailable() const { return m_hostAvailable; }
    void seedAvailabilitySync();

    void setUnreadCount(int count, bool hasMentions = false, bool mutedOnly = false);
    void setOffline(bool offline);
    bool offline() const { return m_offline; }
    void setPaused(bool paused);
    void setOfflineDelayForTesting(int ms) { m_offlineDelay.setInterval(ms); }
    static QStringList launcherDesktopFiles();
    static QImage dimmedImage(const QImage& source);
    static QImage symbolicIconImage(const QColor& tint);
    static QString installSymbolicIcon(const QString& baseDir);
    static bool installUserSymbolicIcon();
    static constexpr const char* kSymbolicIconName = "zalos-symbolic";
    void setIconAppearance(bool monochrome, bool panelDark);
    void setAntiPeeking(bool on);
    void setHideStrangers(bool on);
    void setNotificationsEnabled(bool on);
    void setLocked(bool locked);
    void setLanguage(const QString& lang);
    void setWindowVisible(bool visible);
    void setCallState(const QString& phase, const QString& peerName, bool isVideo,
                      bool muted, bool speakerOff, bool cameraOn, bool screenShareOn);
    void shutdown();
    QString callPhase() const { return m_callPhase; }
    QString toolTip() const { return m_toolTip; }
    bool isVisible() const { return m_registered || m_hostAvailable; }
    QImage badgeImage() const { return m_badgeImage; }
    QImage overlayImage() const { return m_overlayImage; }
    QString sniIconName() const;
    QString sniIconThemePath() const { return m_monochromeIcon ? m_symbolicThemeDir : QString(); }
    SniPixmapList sniOverlayPixmaps() const;
    SniPixmapList sniPixmaps() const;
    SniToolTip sniToolTip() const;
    uint menuRevision() const { return m_menuRevision; }
    DbusMenuLayoutItem menuLayout(int parentId, int recursionDepth, const QStringList& propertyNames) const;
    DbusMenuItemPropsList menuGroupProperties(const QList<int>& ids, const QStringList& propertyNames) const;
    QVariant menuProperty(int id, const QString& name) const;
    QVariantList menuSnapshot() const;
    bool triggerMenuItem(int id);
    void activateFromHost() { emit toggleWindowRequested(); }

    QAction* callStatusAction() const { return m_callStatusAction; }
    QAction* callAcceptAction() const { return m_callAcceptAction; }
    QAction* callRejectAction() const { return m_callRejectAction; }
    QAction* callMuteAction() const { return m_callMuteAction; }
    QAction* callSpeakerAction() const { return m_callSpeakerAction; }
    QAction* callCameraAction() const { return m_callCameraAction; }
    QAction* callHangupAction() const { return m_callHangupAction; }

signals:
    void availabilityChanged();
    void toggleWindowRequested();
    void quitRequested();
    void markAllReadRequested();
    void antiPeekingToggled(bool on);
    void hideStrangersToggled(bool on);
    void notificationsToggled(bool on);
    void openSettingsRequested();
    void showCallWindowRequested();
    void acceptCallRequested(bool withoutCamera);
    void rejectCallRequested();
    void hangupCallRequested();
    void toggleCallMuteRequested();
    void toggleCallSpeakerRequested();
    void toggleCallCameraRequested();
    void toggleCallScreenShareRequested();

private slots:
    void registerWithWatcher();

private:
    void setupMenu();
    void setupDbus();
    void refreshAvailabilityAsync();
    void setAvailable(bool available);
    void notifyMenuLayoutUpdated();
    void notifySniIconChanged(bool overlayChanged);
    void notifySniToolTipChanged();
    void broadcastLauncherUnreadCount();
    QImage createBadgeImage(int count, bool hasMentions, bool mutedOnly, bool overlayOnly = false);
    QVariantMap actionProperties(const QAction* action, const QStringList& filter) const;
    void notifyMenuChanged();
    bool syncMarkAllReadAction();
    void refreshIconAndTooltip();
    void retranslate();
    QString L(const QString& vi, const QString& en) const { return m_language == QLatin1String("en") ? en : vi; }
    QString callPeerLabel() const;

    Detail::StatusNotifierAdaptor* m_sniAdaptor{nullptr};
    Detail::DbusMenuAdaptor* m_menuAdaptor{nullptr};
    QDBusServiceWatcher* m_watcher{nullptr};
    QString m_serviceName;
    bool m_busObjectsRegistered{false};
    bool m_registered{false};
    bool m_hostAvailable{false};
    quint64 m_probeGen{0};
    QStringList m_launcherDesktopFiles;
    QImage m_badgeImage;
    QImage m_overlayImage;
    QString m_symbolicThemeDir;
    QString m_toolTip;
    uint m_menuRevision{1};
    QList<QAction*> m_menuActions;

    int m_unreadCount{0};
    bool m_hasMentions{false};
    bool m_mutedOnly{false};
    bool m_antiPeeking{false};
    bool m_offline{false};
    bool m_paused{false};
    bool m_lastBadgeDimmed{false};
    QTimer m_offlineDelay;
    bool m_notificationsEnabled{true};
    bool m_locked{false};
    QString m_callPhase;
    QString m_callPeerName;
    bool m_callIsVideo{false};
    bool m_callMuted{false};
    bool m_callSpeakerOff{false};
    bool m_callCameraOn{false};
    bool m_callScreenShareOn{false};
    QAction* m_callStatusAction{nullptr};
    QAction* m_callAcceptAction{nullptr};
    QAction* m_callAcceptNoCamAction{nullptr};
    QAction* m_callRejectAction{nullptr};
    QAction* m_callMuteAction{nullptr};
    QAction* m_callSpeakerAction{nullptr};
    QAction* m_callCameraAction{nullptr};
    QAction* m_callScreenShareAction{nullptr};
    QAction* m_callHangupAction{nullptr};
    QAction* m_callSeparator{nullptr};
    QAction* m_antiPeekAction{nullptr};
    QAction* m_hideStrangersAction{nullptr};
    QAction* m_openAction{nullptr};
    QAction* m_markAllReadAction{nullptr};
    QAction* m_settingsAction{nullptr};
    QAction* m_notificationsAction{nullptr};
    QAction* m_separator2{nullptr};
    QAction* m_quitAction{nullptr};
    bool m_windowVisible{true};
    QString m_language{QStringLiteral("en")};
    QImage m_baseImage;
    bool m_monochromeIcon{false};
    bool m_panelDark{false};
    int m_lastBadgeCount{-1};
    bool m_lastBadgeMentions{false};
    bool m_lastBadgeMutedOnly{false};
    bool m_lastBadgeAntiPeeking{false};
    QString m_lastBadgeCallPhase;
};

}

Q_DECLARE_METATYPE(Zalos::Core::Platform::SniPixmap)
Q_DECLARE_METATYPE(Zalos::Core::Platform::SniPixmapList)
Q_DECLARE_METATYPE(Zalos::Core::Platform::SniToolTip)
Q_DECLARE_METATYPE(Zalos::Core::Platform::DbusMenuLayoutItem)
Q_DECLARE_METATYPE(Zalos::Core::Platform::DbusMenuItemProps)
Q_DECLARE_METATYPE(Zalos::Core::Platform::DbusMenuItemPropsList)
