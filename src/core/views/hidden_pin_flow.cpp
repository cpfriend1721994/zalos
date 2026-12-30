#include "views/hidden_pin_flow.h"

#include "network/hidden_chats.h"
#include "network/zalo_client.h"

namespace Zalos::Core::Views {

HiddenPinFlow::HiddenPinFlow(QObject* parent) : QObject(parent), m_client(Network::ZaloClient::s_instance) {
    if (m_client) connect(m_client->hiddenChats(), &Network::HiddenChats::opFinished, this, &HiddenPinFlow::finishOp);
}

void HiddenPinFlow::setEnglish(bool english) {
    if (m_english == english) return;
    m_english = english;
    emit englishChanged();
    emit textChanged();
}

void HiddenPinFlow::setActive(bool active) {
    if (m_active == active) return;
    m_active = active;
    emit activeChanged();
}

bool HiddenPinFlow::pinStep() const {
    switch (m_step) {
    case SetPinStep:
    case ConfirmPinStep:
    case HideStep:
    case OpenStep:
    case UnhideStep:
    case OldPinStep:
    case NewPinStep:
    case ConfirmNewPinStep:
        return true;
    default:
        return false;
    }
}

QString HiddenPinFlow::title() const {
    switch (m_step) {
    case IntroStep: return text("Ẩn trò chuyện", "Hide conversation");
    case SetPinStep: return text("Đặt mã PIN", "Set a PIN");
    case ConfirmPinStep: return text("Xác nhận lại mã PIN", "Confirm the PIN");
    case HideStep: return text("Nhập mã PIN để ẩn trò chuyện", "Enter the PIN to hide this conversation");
    case OpenStep: return text("Nhập mã PIN để mở trò chuyện", "Enter the PIN to open this conversation");
    case UnhideStep: return text("Nhập mã PIN để bỏ ẩn trò chuyện", "Enter the PIN to unhide this conversation");
    case ConfirmUnhideStep: return text("Bỏ ẩn trò chuyện", "Unhide conversation");
    case HiddenStep: return text("Ẩn trò chuyện thành công", "Conversation hidden");
    case OldPinStep: return text("Nhập mã PIN cũ", "Enter your current PIN");
    case NewPinStep: return text("Nhập mã PIN mới", "Enter a new PIN");
    case ConfirmNewPinStep: return text("Xác nhận lại mã PIN mới", "Confirm the new PIN");
    case ResetStep: return text("Xóa mã PIN", "Remove PIN");
    case NoStep: break;
    }
    return {};
}

QString HiddenPinFlow::body() const {
    switch (m_step) {
    case IntroStep:
        return text("Trò chuyện sẽ được ẩn khỏi danh sách tin nhắn. Chỉ có bạn mới có thể tìm thấy và mở lại chúng bằng cách sử dụng mã PIN.",
                    "The conversation will be hidden from your message list. Only you can find and reopen it with your PIN.");
    case SetPinStep:
    case ConfirmPinStep:
        return text("Lưu ý: Ghi nhớ mã PIN để xem lại trò chuyện. Trò chuyện sẽ mất nếu bạn cài đặt lại mã PIN.",
                    "Note: remember your PIN to see the conversation again. Hidden conversations are lost if you reset the PIN.");
    case ConfirmUnhideStep:
        return text("Bạn có muốn hiện lại trò chuyện %1 ?", "Show the conversation %1 again?").arg(m_convName);
    case HiddenStep:
        return text("Bạn đã ẩn trò chuyện %1 thành công. Để mở các trò chuyện đã ẩn, bạn có thể nhập mã PIN đã cài đặt hoặc tên trò chuyện ẩn tại khung tìm kiếm. Ngoài ra bạn có thể vào Cài đặt > Bảo mật > Thiết lập ẩn trò chuyện để thay đổi hoặc đặt lại mã PIN.",
                    "You hid %1. To open hidden conversations, type your PIN or the conversation's name in the search box. You can change or reset the PIN in Settings > Security > Hidden conversations.")
            .arg(m_convName);
    case ResetStep:
        return text("Khi đặt lại mã PIN, tất cả trò chuyện đang được ẩn sẽ bị xóa (bao gồm toàn bộ nội dung cuộc trò chuyện). Bạn có muốn tiếp tục?",
                    "Resetting the PIN deletes every hidden conversation, including all of its messages. Continue?");
    default:
        return {};
    }
}

bool HiddenPinFlow::start(const QString& flow, const QString& convId, const QString& convName, bool bypass) {
    m_flow = flow;
    m_convId = convId;
    m_convName = convName;
    m_firstPin.clear();
    m_pendingOp.clear();
    setError(QString());
    setBusy(false);
    const Step first = firstStep(bypass);
    if (first == NoStep) return false;
    enterStep(first);
    return true;
}

HiddenPinFlow::Step HiddenPinFlow::firstStep(bool bypass) const {
    if (!m_client) return NoStep;
    if (m_flow == QLatin1String("hide")) return m_client->hiddenChats()->hasHiddenPin() ? HideStep : IntroStep;
    if (m_flow == QLatin1String("open")) return OpenStep;
    if (m_flow == QLatin1String("unhide")) return bypass ? ConfirmUnhideStep : UnhideStep;
    if (m_flow == QLatin1String("setPin")) return SetPinStep;
    if (m_flow == QLatin1String("changePin")) return OldPinStep;
    if (m_flow == QLatin1String("resetPin")) return ResetStep;
    return NoStep;
}

void HiddenPinFlow::enterStep(Step step) {
    if (m_step != step) {
        m_step = step;
        emit stepChanged();
    }
    emit textChanged();
    emit stepEntered();
}

void HiddenPinFlow::submit(const QString& pin) {
    if (!m_client) return;
    setError(QString());
    if (m_step == SetPinStep || m_step == NewPinStep) {
        m_firstPin = pin;
        enterStep(m_step == SetPinStep ? ConfirmPinStep : ConfirmNewPinStep);
    } else if (m_step == ConfirmPinStep || m_step == ConfirmNewPinStep) {
        confirmPin(pin);
    } else if (!m_client->hiddenChats()->attemptPin(pin)) {
        rejectPin();
    } else {
        runVerified();
    }
}

void HiddenPinFlow::confirmPin(const QString& pin) {
    const bool matches = pin == m_firstPin;
    m_firstPin.clear();
    if (!matches) {
        enterStep(m_step == ConfirmPinStep ? SetPinStep : NewPinStep);
        rejectPin();
        return;
    }
    const bool hiding = m_flow == QLatin1String("hide");
    beginOp(hiding ? QStringLiteral("hide") : QStringLiteral("pin"));
    m_client->setHiddenPin(pin, hiding ? m_convId : QString());
}

void HiddenPinFlow::runVerified() {
    if (m_step == HideStep) {
        beginOp(QStringLiteral("hide"));
        m_client->hideConversation(m_convId, true);
    } else if (m_step == OpenStep) {
        const QPointer<Network::ZaloClient> client = m_client;
        const QString id = m_convId;
        emit closeRequested();
        if (client) client->openHiddenConversation(id);
    } else if (m_step == UnhideStep) {
        confirmUnhide();
    } else if (m_step == OldPinStep) {
        enterStep(NewPinStep);
    }
}

void HiddenPinFlow::choosePin() {
    enterStep(SetPinStep);
}

void HiddenPinFlow::confirmUnhide() {
    if (!m_client) return;
    beginOp(QStringLiteral("unhide"));
    m_client->hideConversation(m_convId, false);
}

void HiddenPinFlow::resetPin() {
    if (!m_client) return;
    beginOp(QStringLiteral("reset"));
    m_client->hiddenChats()->resetPin();
}

void HiddenPinFlow::beginOp(const QString& op) {
    m_pendingOp = op;
    setBusy(true);
}

void HiddenPinFlow::finishOp(const QString& op, bool ok) {
    if (!m_active || !m_busy) return;
    if (op == QLatin1String("pin") && m_pendingOp == QLatin1String("hide")) {
        if (ok) return;
        setBusy(false);
        enterStep(SetPinStep);
        return;
    }
    if (op != m_pendingOp) return;
    setBusy(false);
    if (op == QLatin1String("hide")) {
        finishHide(ok);
    } else if (op == QLatin1String("unhide")) {
        finishWithNotice(ok ? text("Bỏ ẩn trò chuyện thành công", "Conversation unhidden")
                            : text("Bỏ ẩn trò chuyện KHÔNG thành công", "Couldn't unhide the conversation"));
    } else if (op == QLatin1String("pin")) {
        finishPin(ok);
    } else if (op == QLatin1String("reset")) {
        emit closeRequested();
    }
}

void HiddenPinFlow::finishHide(bool ok) {
    if (!ok) {
        reject(text("Không thể ẩn trò chuyện. Vui lòng thử lại.", "Couldn't hide the conversation. Please try again."));
    } else if (m_step == ConfirmPinStep) {
        enterStep(HiddenStep);
    } else {
        finishWithNotice(text("Trò chuyện \"%1\" đã được ẩn thành công", "\"%1\" is now hidden").arg(m_convName));
    }
}

void HiddenPinFlow::finishPin(bool ok) {
    const bool changing = m_flow == QLatin1String("changePin");
    if (!ok) {
        enterStep(changing ? NewPinStep : SetPinStep);
        return;
    }
    finishWithNotice(changing ? text("Đổi mã PIN thành công", "PIN changed") : text("Cài đặt mã PIN thành công", "PIN set"));
}

void HiddenPinFlow::finishWithNotice(const QString& notice) {
    if (m_client) m_client->showNotice(notice);
    emit closeRequested();
}

void HiddenPinFlow::reject(const QString& message) {
    setError(message);
    emit rejected();
}

void HiddenPinFlow::rejectPin() {
    const int wait = m_client->hiddenChats()->retryAfterSeconds();
    reject(wait > 0 ? text("Nhập sai quá nhiều lần. Vui lòng thử lại sau %1 giây.", "Too many wrong attempts. Try again in %1 seconds.").arg(wait)
                    : text("Mã PIN không đúng. Vui lòng thử lại.", "Wrong PIN. Please try again."));
}

void HiddenPinFlow::setError(const QString& error) {
    if (m_error == error) return;
    m_error = error;
    emit errorChanged();
}

void HiddenPinFlow::setBusy(bool busy) {
    if (m_busy == busy) return;
    m_busy = busy;
    emit busyChanged();
}

}
