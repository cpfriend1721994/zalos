#pragma once

#include <QtQml/qqmlregistration.h>

#include "platform/app_updater.h"

#include <QJsonArray>
#include <QObject>
#include <QString>

#include <functional>

class QFile;
class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

namespace Zalos::Core::Network {

class UpdateController : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(int updateCheckHours READ updateCheckHours WRITE setUpdateCheckHours NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool autoInstallUpdates READ autoInstallUpdates WRITE setAutoInstallUpdates NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString lastUpdateCheckText READ lastUpdateCheckText NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(bool inAppUpdateSupported READ inAppUpdateSupported NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(QString updateUrl READ updateUrl NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(QString updateStatus READ updateStatus NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(QString packageKind READ packageKind NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(bool canInAppUpdate READ canInAppUpdate NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(bool updatingApp READ updatingApp NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(qreal updateProgress READ updateProgress NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(bool updateInstalledRestartRequired READ updateInstalledRestartRequired NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(QString updateNotes READ updateNotes NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(bool updateBannerVisible READ updateBannerVisible NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(bool updateFailed READ updateFailed NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(bool updateManagedByStore READ updateManagedByStore CONSTANT FINAL)
    Q_PROPERTY(QString whatsNewVersion READ whatsNewVersion NOTIFY updateCheckChanged FINAL)
    Q_PROPERTY(QString whatsNewUrl READ whatsNewUrl NOTIFY updateCheckChanged FINAL)

public:
    explicit UpdateController(std::function<QString(const QString&, const QString&)> tr, QObject* parent = nullptr);

    bool updateAvailable() const { return m_updateAvailable; }
    QString latestVersion() const { return m_latestVersion; }
    QString updateUrl() const { return m_updateUrl; }
    QString updateStatus() const;
    QString packageKind() const;
    bool canInAppUpdate() const;
    bool updatingApp() const { return m_updatingApp; }
    qreal updateProgress() const { return m_updateProgress; }
    bool updateInstalledRestartRequired() const { return m_updateInstalledRestartRequired; }
    QString updateNotes() const { return m_updateNotes; }
    bool updateBannerVisible() const;
    bool updateFailed() const;
    static bool updateManagedByStore();
    QString whatsNewVersion() const { return m_whatsNewVersion; }
    QString whatsNewUrl() const;
    void noteWhatsNewVersion(const QString& version) { m_whatsNewVersion = version; }

    Q_INVOKABLE void dismissUpdateBanner();
    Q_INVOKABLE void dismissWhatsNew();
    Q_INVOKABLE void checkForUpdates();
    Q_INVOKABLE void setUpdateCheckHours(int hours);
    Q_INVOKABLE void setAutoInstallUpdates(bool on);
    Q_INVOKABLE void installAvailableUpdate();

    static QString releaseNotesText(const QString& markdown);
    static bool updateBannerDue(bool available, bool busy, bool storeManaged, const QString& latest,
                                const QString& dismissedVersion, qint64 dismissedAtSec, qint64 nowSec);
    static QString whatsNewFor(const QString& lastRunVersion, const QString& currentVersion);
    static bool updateCheckDue(qint64 nowSec, qint64 lastSec, int hours, bool atStartup);
    static int compareVersions(const QString& a, const QString& b);

    int updateCheckHours() const;
    bool autoInstallUpdates() const;
    bool inAppUpdateSupported() const;
    QString lastUpdateCheckText() const;
    void maybeAutoCheckUpdates(bool atStartup);
    void startUpdateSchedule();
    void handleUpdateFound();
    void useNetworkForTesting(QNetworkAccessManager* network, Platform::PackageKind kind);

signals:
    void updateCheckChanged();
    void settingsChanged();

private:
    QString L(const QString& vi, const QString& en) const;
    QString appVersion() const;
    QNetworkAccessManager* ensureUpdateNam();
    void applyPackageKind(Platform::PackageKind kind);
    void selectReleaseAssets();

    enum class UpdateCheckState {
        Idle,
        Checking,
        NetworkError,
        NoRelease,
        Available,
        UpToDate,
        Downloading,
        Verifying,
        Installing,
        InstalledRestartRequired,
        DownloadFailed,
        VerifyFailed,
        InstallFailed,
        SavedToDownloads
    };

    struct UpdateJob {
        QString file;
        QString appImage;
        QString sha256;
        Platform::PackageKind kind{Platform::PackageKind::Unknown};
    };

    void setUpdateState(UpdateCheckState state);
    void finishUpdate(UpdateCheckState state);
    void keepUpdateFile(const UpdateJob& job, UpdateCheckState state);
    QNetworkReply* getUpdateFile(const QString& url, int timeoutMs);
    void downloadUpdate(const UpdateJob& job);
    void fetchUpdateChecksum(const UpdateJob& job);
    void verifyUpdate(const UpdateJob& job);
    void applyUpdate(const UpdateJob& job);
    void replaceAppImage(const UpdateJob& job);
    void installSystemPackage(const UpdateJob& job);

    std::function<QString(const QString&, const QString&)> m_tr;
    QTimer* m_updateTimer{nullptr};
    QNetworkAccessManager* m_updateNam{nullptr};
    bool m_checkingUpdate{false};
    bool m_updateAvailable{false};
    bool m_updatingApp{false};
    bool m_updateInstalledRestartRequired{false};
    qreal m_updateProgress{0.0};
    QString m_latestVersion;
    QString m_updateUrl;
    QString m_updateAssetName;
    QString m_updateAssetUrl;
    QString m_updateShaSumsUrl;
    Platform::PackageKind m_packageKind{Platform::PackageKind::Unknown};
    bool m_packageKindReady{false};
    QJsonArray m_releaseAssets;
    bool m_releaseAssetsPending{false};
    QString m_updateSavedPath;
    QString m_updateNotes;
    QString m_whatsNewVersion;
    UpdateCheckState m_updateState{UpdateCheckState::Idle};
};

}
