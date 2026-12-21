#include "browser_session_reader.h"
#include "zalo_api_client.h"
#include "safe_network_access_manager.h"
#include "session_vault.h"
#include "user_agent.h"
#include "zalo_crypto.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkRequest>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThreadPool>
#include <QUrl>

namespace Zalos::Core::Network {

namespace {

constexpr auto kTagAttr = QNetworkRequest::Attribute(QNetworkRequest::User + 1);
constexpr auto kGenAttr = QNetworkRequest::Attribute(QNetworkRequest::User + 2);
constexpr int kTransferTimeoutMs = 45000;
constexpr int kLongPollTimeoutMs = 180000;

const QString kRefererChat = QStringLiteral("https://id.zalo.me/account?continue=https%3A%2F%2Fchat.zalo.me%2F");

QString qrImageDataUrl(const QString& image) {
    return image.startsWith(QLatin1String("data:")) ? image : QStringLiteral("data:image/png;base64,") + image;
}

void applyIdHeaders(QNetworkRequest& req, const QString& referer, int chromeMajor, bool navigate = false) {
    req.setHeader(QNetworkRequest::UserAgentHeader, UserAgent::chromeLinux(chromeMajor));
    req.setRawHeader("Accept", navigate ? "text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8" : "*/*");
    req.setRawHeader("Accept-Language", "vi-VN,vi;q=0.9,en-US;q=0.8,en;q=0.7");
    req.setRawHeader("sec-ch-ua", UserAgent::secChUa(chromeMajor));
    req.setRawHeader("sec-ch-ua-mobile", "?0");
    req.setRawHeader("sec-ch-ua-platform", "\"Linux\"");
    req.setRawHeader("sec-fetch-dest", navigate ? "document" : "empty");
    req.setRawHeader("sec-fetch-mode", navigate ? "navigate" : "cors");
    req.setRawHeader("sec-fetch-site", "same-origin");
    req.setRawHeader("Referer", referer.toUtf8());
}

}

ZaloApiClient::ZaloApiClient(QObject* parent)
    : QObject(parent)
    , m_qrChromeMajor(UserAgent::estimatedChromeMajor(QDate::currentDate())) {
    m_netManager = new SafeNetworkAccessManager(this);
    m_netManager->setTransferTimeout(kTransferTimeoutMs);
    m_jar = new SessionCookieJar(this);
    m_netManager->setCookieJar(m_jar);
    m_jar->setParent(this);
    m_session = new ZaloSession(m_netManager, m_jar, this);
    connect(m_netManager, &QNetworkAccessManager::finished, this, &ZaloApiClient::onReplyFinished);
    m_qrRetryTimer.setSingleShot(true);
    connect(&m_qrRetryTimer, &QTimer::timeout, this, [this]() {
        if (m_isPollingScan) pollWaitingScan();
        else if (m_isPollingConfirm) pollWaitingConfirm();
    });
}

QString ZaloApiClient::credentialsPath() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + "/session.json";
}

void ZaloApiClient::pingConnectivity() {
    m_networkStatus = "CHECKING";
    emit networkStatusChanged(m_networkStatus);

    QNetworkRequest request(QUrl("https://chat.zalo.me"));
    request.setHeader(QNetworkRequest::UserAgentHeader, ZaloSession::defaultUserAgent());
    request.setAttribute(kTagAttr, "ping");
    m_netManager->head(request);
}

void ZaloApiClient::generateQrToken() {
    cancelQrLogin();
    ++m_qrGeneration;
    m_qrChromeMajor = UserAgent::estimatedChromeMajor(QDate::currentDate());

    QNetworkRequest request(QUrl(m_idBase + "/account?continue=https%3A%2F%2Fchat.zalo.me%2F"));
    applyIdHeaders(request, "https://chat.zalo.me/", m_qrChromeMajor, true);
    request.setRawHeader("sec-fetch-site", "same-site");
    request.setAttribute(kTagAttr, "qr_step1_load_page");
    request.setAttribute(kGenAttr, m_qrGeneration);
    m_activeQrReply = m_netManager->get(request);
}

void ZaloApiClient::cancelQrLogin() {
    ++m_qrGeneration;
    ++m_browserSyncGen;
    m_isPollingScan = false;
    m_isPollingConfirm = false;
    m_qrPollRetries = 0;
    m_qrRetryTimer.stop();
    if (m_activeQrReply) {
        QNetworkReply* reply = m_activeQrReply.data();
        m_activeQrReply.clear();
        reply->abort();
        reply->deleteLater();
    }
}

void ZaloApiClient::postIdForm(const QString& url, const QList<QPair<QString, QString>>& form, const QString& tag,
                               const QString& referer) {
    QByteArray body;
    for (const auto& item : form) {
        if (!body.isEmpty()) body.append('&');
        body.append(QUrl::toPercentEncoding(item.first) + "=" + QUrl::toPercentEncoding(item.second));
    }
    QNetworkRequest req{QUrl(url)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    applyIdHeaders(req, referer, m_qrChromeMajor);
    req.setAttribute(kTagAttr, tag);
    req.setAttribute(kGenAttr, m_qrGeneration);
    if (tag == QLatin1String("qr_step5_waiting_scan") || tag == QLatin1String("qr_step6_waiting_confirm"))
        req.setTransferTimeout(kLongPollTimeoutMs);
    m_activeQrReply = m_netManager->post(req, body);
}

void ZaloApiClient::pollWaitingScan() {
    if (!m_isPollingScan || m_qrCode.isEmpty()) return;
    postIdForm(m_idBase + "/account/authen/qr/waiting-scan",
               {{"code", m_qrCode}, {"continue", "https://chat.zalo.me/"}, {"v", m_qrVersion}},
               "qr_step5_waiting_scan", kRefererChat);
}

void ZaloApiClient::pollWaitingConfirm() {
    if (!m_isPollingConfirm || m_qrCode.isEmpty()) return;
    postIdForm(m_idBase + "/account/authen/qr/waiting-confirm",
               {{"code", m_qrCode}, {"gToken", ""}, {"gAction", "CONFIRM_QR"},
                {"continue", "https://chat.zalo.me/"}, {"v", m_qrVersion}},
               "qr_step6_waiting_confirm", kRefererChat);
}

void ZaloApiClient::checkSession() {
    const QString url = m_checkSessionUrl.isEmpty()
        ? m_idBase + QStringLiteral("/account/checksession?continue=https%3A%2F%2Fchat.zalo.me%2Findex.html")
        : m_checkSessionUrl;
    QNetworkRequest req{QUrl(url)};
    applyIdHeaders(req, kRefererChat, m_qrChromeMajor, true);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setAttribute(kTagAttr, "qr_step7_check_session");
    req.setAttribute(kGenAttr, m_qrGeneration);
    m_activeQrReply = m_netManager->get(req);
}

void ZaloApiClient::startSessionLogin(const QString& imei, const QString& userAgent, const QString& language) {
    m_language = language;
    m_session->login(imei, userAgent, language);
}

QString ZaloApiClient::sessionProtection() const {
    return SessionVault::protectionOf(credentialsPath()) == SessionVault::Protection::Protected
        ? QStringLiteral("protected")
        : QStringLiteral("plainWithNotice");
}

bool ZaloApiClient::restoreSavedSession(const QString& language) {
    const QString path = credentialsPath();
    if (!QFile::exists(path)) return false;
    const quint64 gen = ++m_restoreGen;
    QPointer<ZaloApiClient> self(this);
    QThreadPool::globalInstance()->start([self, gen, path, language]() {
        ZaloSession::SavedCredentials saved;
        const bool ok = ZaloSession::readCredentials(path, &saved);
        QObject* target = QCoreApplication::instance();
        if (!target || !self) return;
        QMetaObject::invokeMethod(
            target,
            [self, gen, ok, saved, language]() {
                if (!self || gen != self->m_restoreGen) return;
                if (!ok) {
                    emit self->savedSessionUnavailable();
                    return;
                }
                ZaloSession::importCookies(self->m_jar, saved.cookies);
                emit self->sessionProtectionChanged();
                self->startSessionLogin(saved.imei, saved.userAgent, language);
            },
            Qt::QueuedConnection);
    });
    return true;
}

bool ZaloApiClient::persistSession() {
    const bool saved = m_session->saveCredentials(credentialsPath());
    emit sessionProtectionChanged();
    return saved;
}

void ZaloApiClient::forgetSession() {
    ++m_restoreGen;
    cancelQrLogin();
    m_session->reset();
    m_jar->replaceCookies({});
    QFile::remove(credentialsPath());
}

void ZaloApiClient::syncFromBrowserSession() {
    cancelQrLogin();
    const quint64 syncGen = ++m_browserSyncGen;
    QPointer<ZaloApiClient> self(this);
    QThreadPool::globalInstance()->start([self, syncGen]() {
        const Platform::BrowserSessionResult res = Platform::BrowserSessionReader::readSession();
        QObject* target = QCoreApplication::instance();
        if (!target || !self) return;
        QMetaObject::invokeMethod(
            target,
            [self, syncGen, res]() {
                if (!self || syncGen != self->m_browserSyncGen) return;
                if (!res.success) {
                    emit self->credentialsUnavailable(
                        res.reason.isEmpty() ? QStringLiteral("no_browser_session") : res.reason);
                    return;
                }
                if (res.cookies.isEmpty() || res.imei.isEmpty()) {
                    emit self->credentialsUnavailable(QStringLiteral("incomplete_session"));
                    return;
                }
                self->m_jar->replaceCookies({});
                ZaloSession::importCookies(self->m_jar, res.cookies);
                self->startSessionLogin(
                    res.imei, res.userAgent.isEmpty() ? ZaloSession::defaultUserAgent() : res.userAgent,
                    self->m_language);
            },
            Qt::QueuedConnection);
    });
}

void ZaloApiClient::onReplyFinished(QNetworkReply* reply) {
    const QString tag = reply->request().attribute(kTagAttr).toString();
    if (tag.isEmpty()) return;
    if (m_activeQrReply == reply) m_activeQrReply.clear();
    reply->deleteLater();

    if (tag == "ping") {
        m_networkStatus = reply->error() == QNetworkReply::NoError ? "CONNECTED" : "DISCONNECTED";
        emit networkStatusChanged(m_networkStatus);
        return;
    }

    if (reply->request().attribute(kGenAttr).toInt() != m_qrGeneration) return;

    if (tag == "qr_step7_check_session") {
        if (reply->error() == QNetworkReply::NoError || reply->error() == QNetworkReply::UnknownContentError) {
            const QString userAgent = UserAgent::chromeLinux(m_qrChromeMajor);
            startSessionLogin(ZaloCrypto::generateImei(userAgent), userAgent, m_language);
        } else {
            emit qrFailed(reply->errorString());
        }
        return;
    }

    if (reply->error() != QNetworkReply::NoError) {
        if ((tag == "qr_step5_waiting_scan" && m_isPollingScan)
            || (tag == "qr_step6_waiting_confirm" && m_isPollingConfirm)) {
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const bool transient = ZaloSession::isFailoverError(reply->error(), status) || status == 429 || status == 0;
            if (transient && reply->error() != QNetworkReply::OperationCanceledError && m_qrPollRetries < 5) {
                ++m_qrPollRetries;
                m_qrRetryTimer.start(1500);
                return;
            }
            cancelQrLogin();
        }
        emit qrFailed(reply->errorString());
        return;
    }

    if (!reply->isOpen()) {
        emit qrFailed("connection_closed");
        return;
    }

    if (tag == "qr_step1_load_page") {
        const QString html = QString::fromUtf8(reply->readAll());
        static const QRegularExpression re(R"(https://stc-zlogin\.zdn\.vn/main-([\d.]+)\.js)");
        const QRegularExpressionMatch match = re.match(html);
        if (!match.hasMatch()) {
            emit qrFailed("version_not_found");
            return;
        }
        m_qrVersion = match.captured(1);
        m_checkSessionUrl.clear();
        postIdForm(m_idBase + "/account/logininfo",
                   {{"continue", "https://chat.zalo.me/"}, {"v", m_qrVersion}}, "qr_step2_login_info", kRefererChat);
        return;
    }

    if (tag == "qr_step2_login_info") {
        postIdForm(m_idBase + "/account/authen/qr/generate",
                   {{"cliGenQR", "0"}, {"continue", "https://chat.zalo.me/"}, {"v", m_qrVersion}},
                   "qr_step4_generate", kRefererChat);
        return;
    }

    const QJsonObject rootObj = QJsonDocument::fromJson(reply->readAll()).object();
    const int errorCode = rootObj.value("error_code").toInt(-1);

    if (tag == "qr_step4_generate") {
        if (errorCode != 0) {
            emit qrFailed(rootObj.value("error_message").toString());
            return;
        }
        const QJsonObject dataObj = rootObj.value("data").toObject();
        const QString qrCode = dataObj.value("code").toString();
        const QString qrImage = dataObj.value("image").toString();
        if (qrCode.isEmpty() || qrImage.isEmpty()) {
            emit qrFailed(QStringLiteral("qr_data_missing"));
            return;
        }
        m_qrCode = qrCode;
        m_qrImageUrl = qrImageDataUrl(qrImage);
        emit qrTokenGenerated(m_qrImageUrl, dataObj.value("token").toString());

        m_isPollingScan = true;
        pollWaitingScan();
        return;
    }

    if (tag == "qr_step5_waiting_scan") {
        if (!m_isPollingScan) return;
        m_qrPollRetries = 0;
        if (errorCode == 8) {
            pollWaitingScan();
            return;
        }
        const QJsonObject scanData = rootObj.value("data").toObject();
        const int scanStatus = scanData.value("status").toInt(-1);
        if (errorCode == 0 && scanStatus == 4) {
            const QString code = scanData.value("code").toString();
            const QString token = scanData.value("token").toString();
            const QString image = scanData.value("image").toString();
            if (code.isEmpty() || token.isEmpty() || image.isEmpty()) {
                m_isPollingScan = false;
                emit qrExpired();
                return;
            }
            m_qrCode = code;
            m_qrImageUrl = qrImageDataUrl(image);
            emit qrTokenGenerated(m_qrImageUrl, token);
            pollWaitingScan();
            return;
        }
        m_isPollingScan = false;
        if (errorCode == 0 && scanStatus != 5) {
            const QJsonObject dataObj = scanData;
            emit qrScanned(dataObj.value("display_name").toString(), dataObj.value("avatar").toString());
            m_isPollingConfirm = true;
            pollWaitingConfirm();
            return;
        }
        emit qrExpired();
        return;
    }

    if (tag == "qr_step6_waiting_confirm") {
        if (!m_isPollingConfirm) return;
        m_qrPollRetries = 0;
        if (errorCode == 8) {
            pollWaitingConfirm();
            return;
        }
        m_isPollingConfirm = false;
        if (errorCode == 0) {
            m_checkSessionUrl = rootObj.value("data").toObject().value("url").toString();
            emit qrConfirmed();
            checkSession();
        } else if (errorCode == -13) {
            emit qrDeclined();
        } else {
            emit qrExpired();
        }
        return;
    }
}

}
