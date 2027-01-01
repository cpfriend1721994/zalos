#include "views/update_notice.h"

#include "network/link_opener.h"
#include "network/update_controller.h"
#include "network/zalo_client.h"
#include "platform/language.h"

namespace Zalos::Core::Views {

using Network::UpdateController;
using Network::ZaloClient;
using Platform::L;

UpdateNotice::UpdateNotice(QObject* parent) : QObject(parent), m_client(ZaloClient::s_instance) {
    if (!m_client) return;
    m_updates = m_client->updates();
    connect(m_updates, &UpdateController::updateCheckChanged, this, &UpdateNotice::refresh);
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &UpdateNotice::changed);
    refresh();
}

void UpdateNotice::refresh() {
    m_due = m_updates->updateBannerVisible();
    m_whatsNew = !m_due && !m_updates->whatsNewVersion().isEmpty();
    emit changed();
}

bool UpdateNotice::failed() const {
    return m_updates && m_updates->updateFailed() && !m_updates->updatingApp() && !m_updates->updateInstalledRestartRequired();
}

bool UpdateNotice::hasDetails() const {
    if (!m_updates) return false;
    return m_updates->canInAppUpdate() || m_updates->updateInstalledRestartRequired() || m_updates->updatingApp()
        || !m_updates->updateStatus().isEmpty() || UpdateController::updateManagedByStore()
        || (m_updates->updateAvailable() && (!m_updates->updateUrl().isEmpty() || m_updates->packageKind() == QLatin1String("nix")));
}

QString UpdateNotice::glyph() const {
    if (m_whatsNew || (m_updates && m_updates->updateInstalledRestartRequired())) return QStringLiteral("check");
    return failed() ? QStringLiteral("info") : QStringLiteral("download");
}

QString UpdateNotice::title() const {
    if (!m_updates) return {};
    if (m_whatsNew) return L("Zalos đã được cập nhật lên %1", "Zalos was updated to %1").arg(m_updates->whatsNewVersion());
    if (m_updates->updateInstalledRestartRequired()) return L("Đã cài xong Zalos %1", "Zalos %1 is installed").arg(m_updates->latestVersion());
    if (m_updates->updatingApp() || m_updates->updateFailed()) return m_updates->updateStatus();
    return L("Đã có Zalos %1", "Zalos %1 is available").arg(m_updates->latestVersion());
}

QString UpdateNotice::subtitle() const {
    if (!m_updates) return {};
    if (m_whatsNew) return L("Xem những thay đổi trong bản này.", "See what changed in this version.");
    if (m_updates->updateInstalledRestartRequired()) {
        return L("Khởi động lại để dùng bản mới. Tin nhắn vẫn được giữ nguyên.", "Restart to use the new version. Your messages stay as they are.");
    }
    if (m_updates->updatingApp() || m_updates->updateFailed()) return {};
    return m_updates->canInAppUpdate() ? L("Zalos sẽ tải, kiểm tra tệp rồi cài đặt. Bạn vẫn nhắn tin được trong lúc chờ.",
                                           "Zalos downloads, verifies and installs it. You can keep chatting meanwhile.")
                                       : L("Tải bản mới từ trang phát hành của Zalos.", "Download it from the Zalos release page.");
}

QString UpdateNotice::updateText() const {
    return m_updates && m_updates->canInAppUpdate() ? L("Cập nhật", "Update") : L("Tải về", "Download");
}

QString UpdateNotice::primaryText() const {
    if (m_updates && m_updates->updateInstalledRestartRequired()) return L("Khởi động lại", "Restart");
    return failed() && m_updates->canInAppUpdate() ? L("Thử lại", "Try again") : updateText();
}

QString UpdateNotice::installText() const {
    const QString kind = m_updates ? m_updates->packageKind() : QString();
    if (kind == QLatin1String("deb")) return L("Tải & cài đặt (.deb)", "Download & install (.deb)");
    if (kind == QLatin1String("rpm")) return L("Tải & cài đặt (.rpm)", "Download & install (.rpm)");
    return L("Tải & cập nhật", "Download & update");
}

void UpdateNotice::runPrimary() const {
    if (!m_updates || !m_client) return;
    if (m_updates->updateInstalledRestartRequired()) m_client->restartApp();
    else if (m_updates->canInAppUpdate()) m_updates->installAvailableUpdate();
    else m_client->links()->openExternalUrl(m_updates->updateUrl());
}

void UpdateNotice::dismiss() const {
    if (!m_updates) return;
    if (m_whatsNew) m_updates->dismissWhatsNew();
    else m_updates->dismissUpdateBanner();
}

}
