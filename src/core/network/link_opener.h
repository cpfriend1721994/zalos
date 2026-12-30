#pragma once

#include <QUrl>

#include <functional>

#include "session_service.h"

class QNetworkAccessManager;

namespace Zalos::Core::Network {

struct DeepLink;

class LinkOpener : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

public:
    struct Hooks : ServiceHooks {
        std::function<bool()> locked;
        std::function<QString()> mapProvider;
        std::function<void(const QString& text)> copyText;
        std::function<void(const QString& url, const QString& title, const QString& thumb)> showAppOnlyLink;
        std::function<void(const QString& link)> joinGroup;
        std::function<void()> createGroup;
        std::function<void(const QString& id)> openThread;
        std::function<void(const QString& key, bool byPhone, bool chat)> openPerson;
    };

    explicit LinkOpener(Hooks hooks, QObject* parent = nullptr);

    static QUrl externalUrl(const QString& url);
    static QString forwardableLocalPath(const QString& mediaUrl);
    static bool isAppOnlyLink(const QString& url);
    static bool isRiskyToOpen(const QString& path);

    QString mapUrlFor(const QString& provider, double lat, double lng, const QString& label = QString()) const;
    bool openDeepLink(const QString& url);
    bool hasPendingDeepLink() const { return !m_pendingDeepLink.isEmpty(); }
    void flushPendingDeepLink();
    bool openLocalFile(const QString& path);
    void reset();

    Q_INVOKABLE void openLink(const QString& url, const QString& title = QString(), const QString& thumb = QString());
    Q_INVOKABLE void openLocationInMap(const QString& provider, double lat, double lng,
                                       const QString& label = QString(), const QString& fallbackHref = QString());
    Q_INVOKABLE bool openExternalUrl(const QString& url);
    Q_INVOKABLE void scanAndOpenUrl(const QString& url);
    Q_INVOKABLE QString linkifyText(const QString& text) const;

private:
    static constexpr int kScanUrlWaitMs = 2500;

    bool locked() const { return m_hooks.locked && m_hooks.locked(); }
    void runDeepLink(const DeepLink& link);
    void resolveQrProfileLink(const QString& url);
    QString nextOpenFailureFile();
    void watchOpenFailure(const QString& failureFile, const QUrl& url);
    void reportOpenFailure(const QUrl& url);

    Hooks m_hooks;
    QString m_pendingDeepLink;
    QNetworkAccessManager* m_linkNet{nullptr};
    quint64 m_openSeq{0};
};

}
