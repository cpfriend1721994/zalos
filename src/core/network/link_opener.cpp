#include "link_opener.h"

#include "base/url_policy.h"
#include "deep_link.h"
#include "fs/file_utils.h"
#include "group_admin.h"
#include "guarded_network_access_manager.h"
#include "models/message_model.h"
#include "safe_network_access_manager.h"
#include "zalo_session.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QMimeDatabase>
#include <QMimeType>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QSet>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace Zalos::Core::Network {

LinkOpener::LinkOpener(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

void LinkOpener::reset() {
    dropPendingReplies();
}

void LinkOpener::openLink(const QString& url, const QString& title, const QString& thumb) {
    if (url.isEmpty()) return;
    if (UrlPolicy::isLocalReference(url)) {
        notice(t("Liên kết không hợp lệ.", "This link is not valid."));
        return;
    }
    if (GroupAdmin::isGroupLink(url)) {
        m_hooks.joinGroup(url);
        return;
    }
    if (const DeepLink link = DeepLink::parse(QUrl::fromUserInput(url).toString()); link.isValid()) {
        runDeepLink(link);
        return;
    }
    if (isAppOnlyLink(url)) {
        m_hooks.showAppOnlyLink(url, title, thumb);
        return;
    }
    openExternalUrl(url);
}

QString LinkOpener::mapUrlFor(const QString& provider, double lat, double lng, const QString& label) const {
    if (!std::isfinite(lat) || !std::isfinite(lng)) return {};
    const QString latStr = QString::number(lat, 'f', 6);
    const QString lngStr = QString::number(lng, 'f', 6);
    const QString key = provider.isEmpty() ? m_hooks.mapProvider() : provider;
    if (key == QLatin1String("apple")) {
        const QString q = label.trimmed().isEmpty() ? (latStr + QLatin1Char(',') + lngStr) : label.trimmed();
        return QStringLiteral("https://maps.apple.com/?ll=%1,%2&q=%3")
            .arg(latStr, lngStr, QString::fromUtf8(QUrl::toPercentEncoding(q)));
    }
    if (key == QLatin1String("osm")) {
        return QStringLiteral("https://www.openstreetmap.org/?mlat=%1&mlon=%2#map=16/%1/%2").arg(latStr, lngStr);
    }
    if (key == QLatin1String("here")) {
        return QStringLiteral("https://share.here.com/l/%1,%2").arg(latStr, lngStr);
    }
    if (key == QLatin1String("waze")) {
        return QStringLiteral("https://waze.com/ul?ll=%1,%2&navigate=yes").arg(latStr, lngStr);
    }
    if (key == QLatin1String("vietmap")) {
        return QStringLiteral("https://tools.vietmap.vn/live/?cp=%1,%2&z=16").arg(latStr, lngStr);
    }
    return QStringLiteral("https://www.google.com/maps/search/?api=1&query=%1,%2").arg(latStr, lngStr);
}

void LinkOpener::openLocationInMap(const QString& provider, double lat, double lng,
                                   const QString& label, const QString& fallbackHref) {
    if (std::isfinite(lat) && std::isfinite(lng) && (lat != 0.0 || lng != 0.0)) {
        const QString url = mapUrlFor(provider, lat, lng, label);
        if (!url.isEmpty()) {
            openExternalUrl(url);
            return;
        }
    }
    if (!fallbackHref.isEmpty()) openLink(fallbackHref);
}

bool LinkOpener::openDeepLink(const QString& url) {
    const DeepLink link = DeepLink::parse(url);
    if (!link.isValid()) {
        if (DeepLink::isLaunchUrl(url))
            notice(t("Zalos chưa mở được loại liên kết Zalo này.", "Zalos can't open this kind of Zalo link yet."));
        return false;
    }
    if (!session() || locked()) {
        m_pendingDeepLink = url.trimmed();
        return true;
    }
    runDeepLink(link);
    return true;
}

void LinkOpener::flushPendingDeepLink() {
    if (m_pendingDeepLink.isEmpty() || !session()) return;
    if (locked()) return;
    const DeepLink link = DeepLink::parse(std::exchange(m_pendingDeepLink, QString()));
    if (link.isValid()) runDeepLink(link);
}

void LinkOpener::runDeepLink(const DeepLink& link) {
    if (!session()) {
        notice(t("Bạn cần đăng nhập trước.", "Please sign in first."));
        return;
    }
    switch (link.kind) {
    case DeepLink::Kind::GroupInvite:
        m_hooks.joinGroup(link.value);
        return;
    case DeepLink::Kind::CreateGroup:
        m_hooks.createGroup();
        return;
    case DeepLink::Kind::Thread:
        m_hooks.openThread(link.value);
        return;
    case DeepLink::Kind::Phone:
    case DeepLink::Kind::Username:
        m_hooks.openPerson(link.value, link.kind == DeepLink::Kind::Phone, link.openChat);
        return;
    case DeepLink::Kind::QrProfile:
        resolveQrProfileLink(link.value);
        return;
    case DeepLink::Kind::None:
        return;
    }
}

void LinkOpener::resolveQrProfileLink(const QString& url) {
    QPointer<LinkOpener> self(this);
    const auto fail = whileCurrent([this]() {
        notice(t("Không mở được hồ sơ từ mã QR này.", "Couldn't open the profile from this QR code."));
    });
    const auto follow = whileCurrent([this, fail](const QUrl& landed) {
        const DeepLink next = DeepLink::parse(landed.toString());
        if (!next.isValid() || next.kind == DeepLink::Kind::QrProfile) {
            fail();
            return;
        }
        runDeepLink(next);
    });
    if (!m_linkNet) m_linkNet = new SafeNetworkAccessManager(this);
    startGuardedGet(
        [self](const QUrl& next) -> QNetworkReply* {
            if (!self || !self->m_linkNet) return nullptr;
            QNetworkRequest request(next);
            request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
            request.setTransferTimeout(10000);
            return self->m_linkNet->get(request);
        },
        QUrl(url), 0,
        [follow](QNetworkReply* reply) {
            const QUrl landed = reply->url();
            reply->abort();
            reply->deleteLater();
            follow(landed);
        },
        [fail](const QString&, QNetworkReply::NetworkError) { fail(); });
}

QString LinkOpener::linkifyText(const QString& text) const {
    return Models::MessageModel::linkifyPlain(text);
}

QUrl LinkOpener::externalUrl(const QString& url) {
    const QString trimmed = url.trimmed();
    if (trimmed.isEmpty()) return QUrl();
    const QUrl u = QUrl::fromUserInput(trimmed);
    if (!u.isValid() || u.scheme().isEmpty()) return QUrl();
    if (u.isLocalFile()) return u;
    const QString scheme = u.scheme().toLower();
    if (scheme == QLatin1String("mailto") || scheme == QLatin1String("tel")) return u;
    return UrlPolicy::isWebUrl(u) ? u : QUrl();
}

QString LinkOpener::forwardableLocalPath(const QString& mediaUrl) {
    const QString t = mediaUrl.trimmed();
    if (t.isEmpty()) return {};
    const QUrl u(t);
    const QString path = u.isLocalFile() ? u.toLocalFile() : (u.scheme().isEmpty() ? t : QString());
    if (path.isEmpty() || !QFileInfo(path).isAbsolute()) return {};
    const QFileInfo fi(path);
    return fi.isFile() && fi.isReadable() ? fi.absoluteFilePath() : QString();
}

bool LinkOpener::openExternalUrl(const QString& url) {
    const QUrl u = externalUrl(url);
    if (!u.isValid()) {
        notice(t("Liên kết không hợp lệ.", "This link is not valid."));
        return false;
    }
    if (u.isLocalFile()) return openLocalFile(u.toLocalFile());
    if (!Fs::FileUtils::sandboxed()) {
        const QString failureFile = nextOpenFailureFile();
        if (Fs::FileUtils::openUrlDetached(u.toString(QUrl::FullyEncoded), failureFile)) {
            watchOpenFailure(failureFile, u);
            return true;
        }
    }
    if (QDesktopServices::openUrl(u)) return true;
    reportOpenFailure(u);
    return false;
}

QString LinkOpener::nextOpenFailureFile() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/open");
    if (!QDir().mkpath(dir)) return QString();
    const QDateTime staleBefore = QDateTime::currentDateTime().addSecs(-60);
    const QFileInfoList old = QDir(dir).entryInfoList({QStringLiteral("*.fail")}, QDir::Files);
    for (const QFileInfo& fi : old) {
        if (fi.lastModified() < staleBefore) QFile::remove(fi.absoluteFilePath());
    }
    return dir + QStringLiteral("/%1-%2.fail").arg(QCoreApplication::applicationPid()).arg(++m_openSeq);
}

void LinkOpener::watchOpenFailure(const QString& failureFile, const QUrl& url) {
    if (failureFile.isEmpty()) return;
    auto* timer = new QTimer(this);
    timer->setInterval(250);
    auto ticks = std::make_shared<int>(0);
    connect(timer, &QTimer::timeout, this, [this, timer, ticks, failureFile, url]() {
        if (QFile::exists(failureFile)) {
            QFile::remove(failureFile);
            timer->stop();
            timer->deleteLater();
            reportOpenFailure(url);
            return;
        }
        if (++(*ticks) >= 40) {
            timer->stop();
            timer->deleteLater();
        }
    });
    timer->start();
}

void LinkOpener::reportOpenFailure(const QUrl& url) {
    m_hooks.copyText(url.toString());
    const QString scheme = url.scheme().toLower();
    if (scheme == QLatin1String("http") || scheme == QLatin1String("https")) {
        notice(t("Không mở được liên kết vì máy chưa có trình duyệt mặc định. Đã sao chép liên kết — hãy cài "
                 "hoặc chọn trình duyệt mặc định trong cài đặt hệ thống rồi dán vào trình duyệt.",
                 "Couldn't open the link because no default web browser is set up. The link was copied — "
                 "install or choose a default browser in your system settings, then paste it there."));
        return;
    }
    notice(t("Không có ứng dụng nào mở được liên kết này. Đã sao chép liên kết.",
             "No app can open this link. The link was copied."));
}

bool LinkOpener::isRiskyToOpen(const QString& path) {
    static const QSet<QString> kRisky{
        QStringLiteral("desktop"), QStringLiteral("exe"), QStringLiteral("msi"), QStringLiteral("bat"), QStringLiteral("cmd"),
        QStringLiteral("com"), QStringLiteral("scr"), QStringLiteral("jar"), QStringLiteral("sh"), QStringLiteral("bash"),
        QStringLiteral("run"), QStringLiteral("bin"), QStringLiteral("appimage"), QStringLiteral("py"), QStringLiteral("pl"),
        QStringLiteral("ps1"), QStringLiteral("vbs"), QStringLiteral("lnk"), QStringLiteral("flatpakref"),
        QStringLiteral("flatpakrepo")};
    const QFileInfo info(path);
    if (info.isDir()) return false;
    if (kRisky.contains(info.suffix().toLower())) return true;
    if (!info.isFile()) return false;
    const QMimeDatabase types;
    const QMimeType content = types.mimeTypeForFile(info, QMimeDatabase::MatchContent);
    if (content.inherits(QStringLiteral("text/plain")) && !types.mimeTypesForFileName(info.fileName()).isEmpty()) return false;
    static const QStringList kRunnable{
        QStringLiteral("application/x-executable"), QStringLiteral("application/x-pie-executable"),
        QStringLiteral("application/x-sharedlib"), QStringLiteral("application/x-object"),
        QStringLiteral("application/vnd.appimage"), QStringLiteral("application/x-iso9660-appimage"),
        QStringLiteral("application/x-ms-dos-executable"), QStringLiteral("application/x-msdownload"),
        QStringLiteral("application/vnd.microsoft.portable-executable"), QStringLiteral("application/x-dosexec"),
        QStringLiteral("application/x-ms-shortcut"), QStringLiteral("application/x-desktop"),
        QStringLiteral("application/x-shellscript"), QStringLiteral("application/x-perl"),
        QStringLiteral("text/x-python"), QStringLiteral("text/x-python3")};
    return std::any_of(kRunnable.cbegin(), kRunnable.cend(), [&content](const QString& name) { return content.inherits(name); });
}

bool LinkOpener::openLocalFile(const QString& path) {
    if (isRiskyToOpen(path)) {
        Fs::FileUtils::openLocalPath(QFileInfo(path).absolutePath());
        notice(t("Tệp này có thể chạy chương trình nên Zalos mở thư mục chứa tệp thay vì mở trực tiếp.",
                 "This file can run programs, so Zalos opened its folder instead of the file."));
        return true;
    }
    if (Fs::FileUtils::openLocalPath(path)) return true;
    notice(t("Không có ứng dụng nào mở được tệp này. Tệp vẫn được lưu tại ", "No app could open this file. It is saved at ")
           + QDir::toNativeSeparators(path));
    return false;
}

bool LinkOpener::isAppOnlyLink(const QString& url) {
    const QUrl u = QUrl::fromUserInput(url);
    const QString host = u.host().toLower();
    if (host == QLatin1String("zalo.video") || host.endsWith(QLatin1String(".zalo.video"))) return true;
    if (host != QLatin1String("zalo.me") && host != QLatin1String("www.zalo.me")) return false;
    const QString path = u.path();
    return path.startsWith(QLatin1String("/v/")) || path.startsWith(QLatin1String("/s/"));
}

void LinkOpener::scanAndOpenUrl(const QString& url) {
    const QString trimmed = url.trimmed();
    if (trimmed.isEmpty()) return;
    if (!session()) {
        openExternalUrl(trimmed);
        return;
    }
    auto settled = std::make_shared<bool>(false);
    QPointer<LinkOpener> self(this);
    QTimer::singleShot(kScanUrlWaitMs, this, [this, settled, trimmed]() {
        if (*settled) return;
        *settled = true;
        openExternalUrl(trimmed);
    });
    session()->scanUrl(trimmed, [self, settled, trimmed](bool ok, const QJsonValue& data, const QString&, int) {
        if (!self || *settled) return;
        *settled = true;
        if (ok && data.isObject() && data.toObject().contains("isSafe") && !data.toObject().value("isSafe").toBool(true)) {
            self->notice(self->t("Cảnh báo: Zalo đánh dấu liên kết này có thể không an toàn.",
                                 "Warning: Zalo flagged this link as potentially unsafe."));
            return;
        }
        self->openExternalUrl(trimmed);
    });
}

}
