#include "chat_card_items.h"

#include "avatar_item.h"
#include "button_item.h"
#include "scene_paint.h"
#include "seek_bar_item.h"
#include "base/folder_message.h"
#include "platform/language.h"
#include "platform/text_utils.h"
#include "platform/theme_manager.h"
#include "platform/tooltip_controller.h"

#include <QCursor>
#include <QHoverEvent>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QQuickWindow>
#include <QSGNode>
#include <QSet>
#include <QtMath>

#include <algorithm>

namespace Zalos::Core::Paint {

using Platform::L;
using Platform::TextUtils;
using Platform::ThemeManager;
using Platform::TooltipController;

namespace {

constexpr int kCardGap = 10;
constexpr int kCardBadge = 32;
constexpr int kFileIconWidth = 40;
constexpr int kFileIconHeight = 48;
constexpr int kFileGap = 12;
constexpr int kFileAction = 32;
constexpr int kFileActionGap = 4;
constexpr int kFileMinWidth = 280;
constexpr int kFileTipDelay = 400;
constexpr qreal kFileBarHeight = 3.0;
constexpr int kVoiceAction = 28;
constexpr int kVoiceTipDelay = 500;
constexpr int kVoiceTranscribeFrom = 320;
constexpr qreal kSpeedHeight = 20.0;
constexpr int kContactWidth = 280;
constexpr int kContactHeader = 72;
constexpr int kContactSide = 14;
constexpr int kContactAvatar = 48;
constexpr int kContactCopy = 14;

QFont titleFont() {
    return ScenePaint::uiFont(ScenePaint::fontPx(14, 11), QFont::DemiBold);
}

QFont noteFont() {
    return ScenePaint::uiFont(ScenePaint::fontPx(12, 9));
}

QFont speedFont() {
    return ScenePaint::uiFont(ScenePaint::fontPx(11, 8), QFont::DemiBold);
}

qreal middleOf(const QRectF& area, qreal height) {
    return ScenePaint::centered(area, QSizeF(0.0, height)).y();
}

void addMiddle(QSGNode* parent, QQuickWindow* window, const ScenePaint::TextLine& line, const QRectF& area, const QColor& ink) {
    ScenePaint::addText(parent, window, line, ScenePaint::centered(area, QSizeF(line.width(), line.height())), ink);
}

void explain(PressableItem* item, const char* vi, const char* en, int delay) {
    auto* tips = TooltipController::s_instance;
    if (!tips) return;
    if (item->hovered()) tips->show(item, L(vi, en), delay);
    else tips->hide(item);
}

class ProgressStrip : public DrawnItem {
public:
    explicit ProgressStrip(QQuickItem* parent) : DrawnItem(parent) { setObjectName(QStringLiteral("fileProgressBar")); }

    void setShare(qreal share) {
        if (qFuzzyCompare(1.0 + m_share, 1.0 + share)) return;
        m_share = share;
        update();
    }

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override {
        delete oldNode;
        const auto* theme = ThemeManager::s_instance;
        if (!window() || !theme || width() <= 0.0) return nullptr;
        auto* root = new QSGNode;
        const qreal dpr = ScenePaint::pixelRatio(this);
        const qreal radius = height() / 2.0;
        ScenePaint::addBox(root, window(), boundingRect(), {.fill = theme->dividerColor(), .radius = radius}, dpr);
        const qreal filled = width() * qBound(0.0, m_share, 1.0);
        if (filled > 0.0) ScenePaint::addBox(root, window(), QRectF(0.0, 0.0, filled, height()), {.fill = theme->accentColor(), .radius = radius}, dpr);
        return root;
    }

private:
    qreal m_share{0.0};
};

class SpeedChip : public PressableItem {
public:
    explicit SpeedChip(QQuickItem* parent) : PressableItem(parent) {
        setObjectName(QStringLiteral("voiceSpeedChip"));
        connect(this, &PressableItem::hoveredChanged, this, [this] { explain(this, "Đổi tốc độ phát", "Change playback speed", kVoiceTipDelay); });
    }

    void setLabel(const QString& label) {
        if (m_label == label) return;
        m_label = label;
        refresh();
    }

protected:
    Access access() const override { return {QAccessible::Button, m_label}; }
    void measure() override { setImplicitSize(ScenePaint::TextLine(m_label, speedFont()).width() + 14.0, kSpeedHeight); }
    void paintBack(QSGNode* parent, qreal dpr) const override {
        const auto* theme = ThemeManager::s_instance;
        ScenePaint::addBox(parent, window(), boundingRect(), {.fill = hovered() ? theme->hoverColor() : theme->inputFillColor(), .radius = kSpeedHeight / 2.0}, dpr);
    }
    void paintFront(QSGNode* parent, qreal) const override {
        addMiddle(parent, window(), ScenePaint::TextLine(m_label, speedFont()), boundingRect(), ThemeManager::s_instance->textColor());
    }

private:
    QString m_label;
};

}

CallCardItem::CallCardItem(QQuickItem* parent) : PressableItem(parent), m_callBack(new ButtonItem(this)) {
    setInert();
    m_callBack->setVariant(QStringLiteral("chipAccent"));
    connect(m_callBack, &PressableItem::clicked, this, &CallCardItem::callBackRequested);
    followLanguage();
}

QString CallCardItem::detail() const {
    return m_time.isEmpty() || m_duration.isEmpty() ? m_time + m_duration : m_time + QStringLiteral(" · ") + m_duration;
}

void CallCardItem::measure() {
    m_callBack->setText(L("Gọi lại", "Call back"));
    if (m_joinable && !m_join) {
        m_join = new ButtonItem(this);
        m_join->setVariant(QStringLiteral("chipAccent"));
        connect(m_join, &PressableItem::clicked, this, &CallCardItem::joinRequested);
    }
    if (m_join) {
        m_join->setText(L("Tham gia", "Join"));
        m_join->setVisible(m_joinable);
    }
    const ScenePaint::TextLine title(m_text, titleFont());
    const ScenePaint::TextLine note(detail(), noteFont());
    const qreal badge = ScenePaint::dp(kCardBadge);
    const qreal lead = kCardGap + ScenePaint::dp(6);
    const qreal textHeight = title.height() + (detail().isEmpty() ? 0.0 : note.height());
    qreal wanted = badge + kCardGap + qMax(title.width(), detail().isEmpty() ? 0.0 : note.width()) + lead + m_callBack->implicitWidth();
    if (m_joinable) wanted += lead + m_join->implicitWidth();
    setImplicitSize(wanted, qMax(qMax(badge, textHeight), m_callBack->implicitHeight()));

    qreal right = width();
    const auto dock = [&](ButtonItem* button) {
        right -= button->implicitWidth();
        button->setPosition(QPointF(right, middleOf(boundingRect(), button->implicitHeight())));
        right -= lead;
    };
    if (m_joinable) dock(m_join);
    dock(m_callBack);
    m_textRight = right;
}

void CallCardItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const qreal side = ScenePaint::dp(kCardBadge);
    ScenePaint::addBox(parent, window(), QRectF(0.0, middleOf(boundingRect(), side), side, side),
                       {.fill = m_missed ? theme->badgeColor() : theme->hoverColor(), .radius = side / 2.0}, dpr);
}

void CallCardItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const qreal side = ScenePaint::dp(kCardBadge);
    const QRectF badge(0.0, middleOf(boundingRect(), side), side, side);
    const QSizeF icon(ScenePaint::dp(16), ScenePaint::dp(16));
    ScenePaint::addIcon(parent, window(), m_video ? QStringLiteral("video") : QStringLiteral("phone"),
                        m_missed ? QColor(Qt::white) : theme->textColor(), QRectF(ScenePaint::centered(badge, icon), icon), dpr);
    const qreal left = side + kCardGap;
    const qreal room = qMax(0.0, m_textRight - left);
    const ScenePaint::TextLine title(m_text, titleFont(), room);
    const ScenePaint::TextLine note(detail(), noteFont(), room);
    const bool noted = !detail().isEmpty();
    const qreal top = middleOf(boundingRect(), title.height() + (noted ? note.height() : 0.0));
    ScenePaint::addText(parent, window(), title, QPointF(left, top), m_missed ? theme->badgeColor() : theme->textColor());
    if (noted) ScenePaint::addText(parent, window(), note, QPointF(left, top + title.height()), theme->secondaryTextColor());
}

FileCardItem::FileCardItem(QQuickItem* parent) : PressableItem(parent) {
    followLanguage();
}

FileCardItem::~FileCardItem() {
    if (auto* tips = TooltipController::s_instance) tips->hide(this);
}

void FileCardItem::setFileName(const QString& name) {
    static const QSet<QString> kVideos{QStringLiteral("mp4"), QStringLiteral("mov"), QStringLiteral("webm"),
                                       QStringLiteral("mkv"), QStringLiteral("m4v"), QStringLiteral("avi")};
    if (m_fileName == name) return;
    m_fileName = name;
    if (const auto* text = TextUtils::s_instance) {
        m_extension = text->fileExtension(name);
        m_typeColor = QColor(text->fileTypeColor(m_extension));
    }
    m_isVideo = kVideos.contains(m_extension);
    refresh();
    emit fileNameChanged();
}

bool FileCardItem::actionShown(Action action) const {
    switch (action) {
    case OpenAction: return m_saved && !m_isVideo;
    case RevealAction: return m_saved && !isFolder();
    case PlayAction: return m_isVideo;
    default: return true;
    }
}

IconButtonItem* FileCardItem::button(Action action) {
    IconButtonItem*& item = m_actions.at(action);
    if (item) return item;
    item = new IconButtonItem(this);
    connect(item, &PressableItem::hoveredChanged, this, &FileCardItem::syncTip);
    switch (action) {
    case OpenAction:
        item->setObjectName(QStringLiteral("fileOpenButton"));
        item->setIconName(QStringLiteral("open_external"));
        connect(item, &PressableItem::clicked, this, &FileCardItem::openRequested);
        break;
    case RevealAction:
        item->setObjectName(QStringLiteral("fileRevealButton"));
        item->setIconName(QStringLiteral("folder"));
        connect(item, &PressableItem::clicked, this, &FileCardItem::revealRequested);
        break;
    case PlayAction:
        item->setObjectName(QStringLiteral("filePlayButton"));
        item->setIconName(QStringLiteral("play"));
        item->setIconSize(20);
        connect(item, &PressableItem::clicked, this, &FileCardItem::playRequested);
        break;
    default:
        item->setObjectName(QStringLiteral("fileDownloadButton"));
        item->setIconSize(20);
        connect(item, &PressableItem::clicked, this, &FileCardItem::transferRequested);
        break;
    }
    return item;
}

void FileCardItem::dressTransfer(IconButtonItem* item) const {
    item->setIconName(transferring() ? QStringLiteral("close") : QStringLiteral("download"));
    item->setTooltip(m_uploading     ? L("Hủy gửi", "Cancel sending")
                     : m_downloading ? L("Hủy", "Cancel")
                     : isFolder()    ? L("Tải thư mục về (lưu trong Tải xuống/Zalos)", "Download folder (saved in Downloads/Zalos)")
                     : m_isVideo     ? L("Tải video về (lưu trong Tải xuống/Zalos)", "Download video (saved in Downloads/Zalos)")
                                     : L("Tải tệp về (lưu trong Tải xuống/Zalos)", "Download file (saved in Downloads/Zalos)"));
}

int FileCardItem::placeActions() {
    const auto* theme = ThemeManager::s_instance;
    const qreal side = ScenePaint::dp(kFileAction);
    const qreal gap = ScenePaint::dp(kFileActionGap);
    int count = 0;
    for (int i = ActionCount - 1; i >= 0; --i) {
        const auto action = Action(i);
        if (!actionShown(action)) {
            if (m_actions.at(action)) m_actions.at(action)->setVisible(false);
            continue;
        }
        IconButtonItem* item = button(action);
        item->setVisible(true);
        item->setRadius(ScenePaint::dp(4));
        item->setSize(QSizeF(side, side));
        item->setPosition(QPointF(width() - side - count * (side + gap), middleOf(boundingRect(), side)));
        if (theme) item->setIconColor(action == PlayAction ? theme->accentColor() : theme->secondaryTextColor());
        if (action == OpenAction) item->setTooltip(isFolder() ? L("Mở thư mục", "Open folder") : L("Mở tệp", "Open file"));
        else if (action == RevealAction) item->setTooltip(L("Mở thư mục chứa tệp", "Show in folder"));
        else if (action == PlayAction) item->setTooltip(L("Xem video", "Watch video"));
        else dressTransfer(item);
        ++count;
    }
    return count;
}

QString FileCardItem::title() const { return isFolder() ? FolderMessage::titleOf(m_fileName) : m_fileName; }

QString FileCardItem::statusText() const {
    const int percent = qRound(m_progress * 100.0);
    if (m_uploading) return L("Đang gửi %1%", "Sending %1%").arg(percent);
    if (m_downloading) return L("Đang tải %1%", "Downloading %1%").arg(percent);
    const auto* text = TextUtils::s_instance;
    QString size = text ? text->fileSize(m_fileSize, Platform::Language::instance().english()) : QString();
    if (m_folderFiles > 0) {
        const QString files = m_folderFiles == 1 ? L("1 tệp", "1 file") : L("%1 tệp", "%1 files").arg(m_folderFiles);
        size = m_fileSize > 0.0 ? files + QStringLiteral(" · ") + size : files;
    }
    return m_saved ? size + L(" · Đã tải", " · Downloaded") : size;
}

void FileCardItem::measure() {
    const int count = placeActions();
    const qreal gap = ScenePaint::dp(kFileGap);
    const qreal actions = count * ScenePaint::dp(kFileAction) + (count - 1) * ScenePaint::dp(kFileActionGap);
    const qreal chrome = ScenePaint::dp(kFileIconWidth) + ScenePaint::dp(28) + actions;
    m_name.setPlain(title(), titleFont(), 2);
    setImplicitWidth(qMin(m_innerMax, qMax<qreal>(ScenePaint::dp(kFileMinWidth), qCeil(m_name.naturalWidth()) + chrome)));

    const qreal left = ScenePaint::dp(kFileIconWidth) + gap;
    m_textWidth = qMax(1.0, width() - left - gap - actions);
    m_name.fit(m_textWidth);
    const qreal spacing = ScenePaint::dp(2);
    qreal text = m_name.height() + spacing + ScenePaint::TextLine(statusText(), noteFont()).height();
    if (transferring()) text += spacing + kFileBarHeight;
    setImplicitHeight(qMax<qreal>(ScenePaint::dp(kFileIconHeight), text));
    m_textTop = middleOf(boundingRect(), text);

    if (transferring() && !m_bar) m_bar = new ProgressStrip(this);
    if (!m_bar) return;
    m_bar->setVisible(transferring());
    m_bar->setSize(QSizeF(m_textWidth, kFileBarHeight));
    m_bar->setPosition(QPointF(left, m_textTop + text - kFileBarHeight));
    static_cast<ProgressStrip*>(m_bar)->setShare(m_progress);
}

void FileCardItem::activate() {
    if (m_isVideo) emit playRequested();
    else emit openRequested();
}

void FileCardItem::syncTip() {
    auto* tips = TooltipController::s_instance;
    if (!tips) return;
    const bool onAction = std::any_of(m_actions.cbegin(), m_actions.cend(), [](const IconButtonItem* item) { return item && item->hovered(); });
    if (hovered() && !onAction) tips->show(this, title(), kFileTipDelay);
    else tips->hide(this);
}

void FileCardItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const QSizeF size(ScenePaint::dp(kFileIconWidth), ScenePaint::dp(kFileIconHeight));
    ScenePaint::addBox(parent, window(), QRectF(QPointF(0.0, middleOf(boundingRect(), size.height())), size),
                       {.fill = isFolder() && theme ? theme->accentColor() : m_typeColor, .radius = qreal(ScenePaint::dp(6))}, dpr);
}

void FileCardItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const QSizeF size(ScenePaint::dp(kFileIconWidth), ScenePaint::dp(kFileIconHeight));
    const QRectF icon(QPointF(0.0, middleOf(boundingRect(), size.height())), size);
    if (isFolder()) {
        const QSizeF glyph(ScenePaint::dp(24), ScenePaint::dp(24));
        ScenePaint::addIcon(parent, window(), QStringLiteral("folder"), Qt::white, QRectF(ScenePaint::centered(icon, glyph), glyph), dpr);
    } else {
        const QString kind = (m_extension.isEmpty() ? QStringLiteral("file") : m_extension).toUpper().left(4);
        addMiddle(parent, window(), ScenePaint::TextLine(kind, ScenePaint::uiFont(ScenePaint::fontPx(10, 8), QFont::DemiBold), size.width() - ScenePaint::dp(4)),
                  icon, Qt::white);
    }
    const qreal left = size.width() + ScenePaint::dp(kFileGap);
    m_name.paint(parent, window(), QPointF(left, m_textTop), theme->textColor(), theme->uiLinkColor());
    ScenePaint::addText(parent, window(), ScenePaint::TextLine(statusText(), noteFont(), m_textWidth),
                        QPointF(left, m_textTop + m_name.height() + ScenePaint::dp(2)), theme->secondaryTextColor());
}

VoiceCardItem::VoiceCardItem(QQuickItem* parent)
    : PressableItem(parent), m_play(new IconButtonItem(this)), m_seek(new SeekBarItem(this)) {
    setInert();
    m_play->setObjectName(QStringLiteral("voicePlayButton"));
    m_play->setPressedScale(1.0);
    m_play->setPressTint(false);
    m_play->setIconColor(Qt::white);
    m_play->setTooltipDelay(kVoiceTipDelay);
    connect(m_play, &PressableItem::clicked, this, &VoiceCardItem::toggleRequested);
    m_seek->setObjectName(QStringLiteral("voiceSeekBar"));
    m_seek->setEnabled(false);
    connect(m_seek, &SeekBarItem::seekRequested, this, &VoiceCardItem::seekRequested);
    connect(m_seek, &SeekBarItem::shownPositionChanged, this, [this] { refresh(); });
    followLanguage();
}

int VoiceCardItem::shownSeconds() const {
    return qRound((m_seek->isEnabled() ? m_seek->shownPosition() * m_playedMs : m_lengthMs) / 1000.0);
}

QString VoiceCardItem::clock() const {
    const int seconds = shownSeconds();
    if (seconds <= 0 && !m_playing) return {};
    return QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

void VoiceCardItem::dressPlay() {
    if (const auto* theme = ThemeManager::s_instance) m_play->setColor(theme->accentColor());
    m_play->setIconName(m_playing && !m_paused ? QStringLiteral("pause") : QStringLiteral("play"));
    m_play->setTooltip(L("Phát / tạm dừng tin nhắn thoại", "Play / pause voice message"));
}

void VoiceCardItem::dressSpeed() {
    if (m_playing && !m_speed) {
        m_speed = new SpeedChip(this);
        connect(m_speed, &PressableItem::clicked, this, [this] { emit rateRequested(nextRate()); });
    }
    if (!m_speed) return;
    m_speed->setVisible(m_playing);
    static_cast<SpeedChip*>(m_speed)->setLabel(QString::number(m_rate) + QStringLiteral("×"));
}

bool VoiceCardItem::transcribeShown() const {
    return m_transcribable && m_maxWidth >= ScenePaint::dp(kVoiceTranscribeFrom);
}

void VoiceCardItem::dressTranscribe() {
    const bool shown = transcribeShown();
    if (shown && !m_transcribe) {
        m_transcribe = new IconButtonItem(this);
        m_transcribe->setObjectName(QStringLiteral("voiceTranscribeButton"));
        m_transcribe->setIconName(QStringLiteral("format_text"));
        connect(m_transcribe, &PressableItem::clicked, this, &VoiceCardItem::transcribeRequested);
    }
    if (!m_transcribe) return;
    m_transcribe->setVisible(shown);
    m_transcribe->setSize(QSizeF(ScenePaint::dp(kVoiceAction), ScenePaint::dp(kVoiceAction)));
    m_transcribe->setTooltip(m_transcribed ? L("Ẩn văn bản", "Hide text") : L("Chuyển thành văn bản", "Convert to text"));
    if (const auto* theme = ThemeManager::s_instance) m_transcribe->setIconColor(m_transcribed ? theme->accentColor() : theme->secondaryTextColor());
}

void VoiceCardItem::measure() {
    dressPlay();
    dressSpeed();
    dressTranscribe();
    m_seek->setEnabled(m_playing && m_playedMs > 0.0);
    m_seek->setPosition(m_playing ? m_progress : 0.0);

    const qreal side = ScenePaint::dp(kCardBadge);
    const QRectF row(0.0, 0.0, 0.0, qMax<qreal>(side, m_seek->implicitHeight()));
    m_play->setSize(QSizeF(side, side));
    m_play->setPosition(QPointF(0.0, middleOf(row, side)));
    static_cast<QQuickItem*>(m_seek)->setPosition(QPointF(side + kCardGap, middleOf(row, m_seek->implicitHeight())));
    qreal right = side + kCardGap + m_seek->implicitWidth();
    const auto append = [&](QQuickItem* item) {
        if (!item) return;
        item->setPosition(QPointF(right + kCardGap, middleOf(row, item->height())));
        right += kCardGap + item->width();
    };
    m_clockLeft = right + kCardGap;
    if (!clock().isEmpty()) right = m_clockLeft + ScenePaint::TextLine(clock(), noteFont()).width();
    if (m_playing) append(m_speed);
    if (transcribeShown()) append(m_transcribe);
    setImplicitSize(right, row.height());
}

void VoiceCardItem::paintFront(QSGNode* parent, qreal) const {
    if (clock().isEmpty()) return;
    const ScenePaint::TextLine line(clock(), noteFont());
    ScenePaint::addText(parent, window(), line, QPointF(m_clockLeft, middleOf(boundingRect(), line.height())), ThemeManager::s_instance->secondaryTextColor());
}

ContactCardItem::ContactCardItem(QQuickItem* parent)
    : PressableItem(parent), m_avatar(new AvatarItem(this)), m_message(new ButtonItem(this)), m_profile(new ButtonItem(this)) {
    m_avatar->setAvatarSize(kContactAvatar);
    m_message->setObjectName(QStringLiteral("contactCardMessageButton"));
    m_message->setIconName(QStringLiteral("chat"));
    connect(m_message, &PressableItem::clicked, this, &ContactCardItem::messageRequested);
    m_profile->setObjectName(QStringLiteral("contactCardProfileButton"));
    m_profile->setIconName(QStringLiteral("user"));
    connect(m_profile, &PressableItem::clicked, this, &ContactCardItem::profileRequested);
    for (ButtonItem* button : {m_message, m_profile}) button->setVariant(QStringLiteral("secondary"));
    setCursor(Qt::ArrowCursor);
    followLanguage();
}

void ContactCardItem::measure() {
    m_avatar->setAvatarUrl(m_avatarUrl);
    m_avatar->setName(m_name);
    m_message->setText(L("Nhắn tin", "Message"));
    m_message->setEnabled(m_canMessage);
    m_profile->setText(L("Xem hồ sơ", "View profile"));
    m_profile->setEnabled(m_canOpen);

    const qreal header = ScenePaint::dp(kContactHeader);
    const qreal side = ScenePaint::dp(kContactSide);
    const qreal gap = ScenePaint::dp(8);
    const qreal tall = m_message->implicitHeight();
    setImplicitSize(ScenePaint::dp(kContactWidth), header + tall + ScenePaint::dp(26));
    m_avatar->setPosition(QPointF(side, header - ScenePaint::dp(12) - m_avatar->scaledSize()));
    const qreal top = header + ScenePaint::dp(12);
    const qreal room = qMax(0.0, width() - 2.0 * side - gap);
    const qreal spare = room - m_message->implicitWidth() - m_profile->implicitWidth();
    const qreal first = qRound(spare >= 0.0 ? m_message->implicitWidth() + spare / 2.0 : room / 2.0);
    m_message->setPosition(QPointF(side, top));
    m_message->setSize(QSizeF(first, tall));
    m_profile->setPosition(QPointF(side + first + gap, top));
    m_profile->setSize(QSizeF(room - first, tall));
}

QRectF ContactCardItem::copyIcon() const {
    if (m_phone.isEmpty()) return {};
    const qreal side = ScenePaint::dp(kContactCopy);
    return {width() - ScenePaint::dp(kContactSide) - side, ScenePaint::dp(kContactHeader) - ScenePaint::dp(12) - side, side, side};
}

ContactCardItem::Zone ContactCardItem::zoneAt(const QPointF& position) const {
    const qreal spare = ScenePaint::dp(6);
    if (copyIcon().adjusted(-spare, -spare, spare, spare).contains(position) && !m_phone.isEmpty()) return Zone::Copy;
    return m_canOpen && position.y() < ScenePaint::dp(kContactHeader) ? Zone::Header : Zone::None;
}

void ContactCardItem::hoverMoveEvent(QHoverEvent* event) {
    setCursor(zoneAt(event->position()) == Zone::None ? Qt::ArrowCursor : Qt::PointingHandCursor);
    event->ignore();
}

void ContactCardItem::mousePressEvent(QMouseEvent* event) {
    m_pressedZone = zoneAt(event->position());
    if (m_pressedZone == Zone::None) event->ignore();
    else PressableItem::mousePressEvent(event);
}

void ContactCardItem::activate() {
    if (m_pressedZone == Zone::Copy) emit copyRequested();
    else if (m_pressedZone == Zone::Header) emit profileRequested();
}

void ContactCardItem::paintBack(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    if (!m_covered) {
        const QSize pixels = (size() * dpr).toSize();
        QImage plate(pixels, QImage::Format_ARGB32_Premultiplied);
        plate.fill(Qt::transparent);
        QLinearGradient shade(0.0, 0.0, 0.0, pixels.height());
        shade.setColorAt(0.0, theme->isDarkMode() ? theme->surfaceColor() : theme->accentColor());
        shade.setColorAt(1.0, theme->isDarkMode() ? theme->cardBackgroundColor() : theme->accentHoverColor());
        QPainter painter(&plate);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(shade);
        const qreal radius = ScenePaint::dp(16) * dpr;
        painter.drawRoundedRect(QRectF(plate.rect()), radius, radius);
        painter.end();
        ScenePaint::addImage(parent, window(), plate, QRectF(QPointF(0.0, 0.0), QSizeF(pixels) / dpr));
    }
    const qreal ring = m_avatar->scaledSize() + ScenePaint::dp(6);
    const QRectF avatar(m_avatar->position(), QSizeF(m_avatar->scaledSize(), m_avatar->scaledSize()));
    ScenePaint::addBox(parent, window(), QRectF(ScenePaint::centered(avatar, QSizeF(ring, ring)), QSizeF(ring, ring)),
                       {.fill = theme->surfaceColor(), .radius = ring / 2.0}, dpr);
}

void ContactCardItem::paintFront(QSGNode* parent, qreal dpr) const {
    const auto* theme = ThemeManager::s_instance;
    const bool onAccent = !m_covered && !theme->isDarkMode();
    const QColor ink = onAccent ? QColor(Qt::white) : theme->textColor();
    const QColor soft = onAccent ? QColor(255, 255, 255, 217) : (m_covered ? theme->textColor() : theme->secondaryTextColor());
    const qreal left = m_avatar->x() + m_avatar->scaledSize() + ScenePaint::dp(10);
    const qreal bottom = ScenePaint::dp(kContactHeader) - ScenePaint::dp(12);
    const qreal edge = width() - ScenePaint::dp(kContactSide);
    const QString line = !m_phone.isEmpty() ? m_phone : (m_official ? QStringLiteral("Official Account") : L("Danh thiếp Zalo", "Zalo contact card"));
    const qreal noteRight = (m_phone.isEmpty() ? width() : copyIcon().x()) - ScenePaint::dp(6);
    const ScenePaint::TextLine note(line, noteFont(), qMax(0.0, noteRight - left));
    const ScenePaint::TextLine title(m_name, ScenePaint::uiFont(ScenePaint::fontPx(15, 11), QFont::DemiBold), qMax(0.0, edge - left));
    ScenePaint::addText(parent, window(), note, QPointF(left, bottom - note.height()), soft);
    ScenePaint::addText(parent, window(), title, QPointF(left, bottom - note.height() - ScenePaint::dp(2) - title.height()), ink);
    if (!m_phone.isEmpty()) ScenePaint::addIcon(parent, window(), QStringLiteral("copy"), soft, copyIcon(), dpr);
}

}
