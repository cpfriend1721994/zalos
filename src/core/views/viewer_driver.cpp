#include "views/viewer_driver.h"

#include "media/z_media_player.h"
#include "network/file_transfers.h"
#include "network/media_saver.h"
#include "network/zalo_client.h"
#include "platform/app_lock.h"
#include "platform/language.h"
#include "platform/screenshot_service.h"
#include "platform/theme_manager.h"
#include "views/annotation_canvas_item.h"
#include "views/media_views.h"

#include <QDateTime>

namespace Zalos::Core::Views {

using Media::ZMediaPlayer;
using Platform::L;
using Platform::ScreenshotService;

namespace {

constexpr double kZoomIn = 1.25;
constexpr double kZoomOut = 0.8;
constexpr double kFirstRealTs = 946684800000.0;

}

ViewerVideo::ViewerVideo(QObject* parent) : QObject(parent), m_client(Network::ZaloClient::s_instance) {
    if (!m_client) return;
    connect(m_client->files(), &Network::FileTransfers::videoReady, this, &ViewerVideo::play);
    connect(m_client->appLock(), &Platform::AppLock::lockedChanged, this, &ViewerVideo::pauseWhenLocked);
}

void ViewerVideo::setState(ImageViewerState* state) {
    if (m_state) m_state->disconnect(this);
    m_state = state;
    if (!state) return;
    connect(state, &ImageViewerState::videoFetchChanged, this, &ViewerVideo::changed);
    connect(state, &ImageViewerState::currentIsVideoChanged, this, &ViewerVideo::changed);
}

void ViewerVideo::setOutput(QObject* output) {
    if (m_output == output) return;
    m_output = output;
    if (m_player) m_player->setVideoOutput(output);
    emit outputChanged();
}

bool ViewerVideo::playing() const {
    return m_player && m_player->playbackState() == ZMediaPlayer::PlayingState;
}

bool ViewerVideo::loading() const {
    if (m_state && m_state->videoFetching()) return true;
    if (!m_player) return false;
    const auto status = m_player->mediaStatus();
    return status == ZMediaPlayer::LoadingMedia || status == ZMediaPlayer::BufferingMedia;
}

bool ViewerVideo::failed() const {
    if (m_state && m_state->currentIsVideo() && m_client && !m_client->multimediaAvailable()) return true;
    return (m_state && m_state->videoFetchError()) || (m_player && m_player->hasError());
}

bool ViewerVideo::muted() const {
    return !m_player || m_player->muted();
}

double ViewerVideo::duration() const {
    return m_player ? double(m_player->duration()) : 0;
}

double ViewerVideo::position() const {
    return m_player ? double(m_player->position()) : 0;
}

void ViewerVideo::toggle() {
    if (!m_player || !m_state || !m_state->currentIsVideo()) return;
    if (playing()) m_player->pause();
    else m_player->play();
}

void ViewerVideo::toggleMuted() {
    if (m_player) m_player->setMuted(!m_player->muted());
}

void ViewerVideo::seek(double position) {
    if (m_player && m_player->isSeekable()) m_player->setPosition(qint64(position));
}

void ViewerVideo::load() {
    if (!m_client || !m_client->multimediaAvailable()) return;
    m_state->beginVideoFetch();
    m_client->files()->prepareVideo(m_state->currentUrl());
}

void ViewerVideo::stop() {
    if (m_player) m_player->stop();
}

void ViewerVideo::release() {
    if (m_state) m_state->resetVideoFetch();
    if (!m_player) return;
    m_player->stop();
    m_player->setSource(QUrl());
}

void ViewerVideo::drop() {
    if (!m_player) return;
    release();
    m_player->deleteLater();
    m_player.clear();
    emit changed();
    emit positionChanged();
}

void ViewerVideo::createPlayer() {
    m_player = new ZMediaPlayer(this);
    m_player->setVideoOutput(m_output);
    connect(m_player, &ZMediaPlayer::playbackStateChanged, this, &ViewerVideo::changed);
    connect(m_player, &ZMediaPlayer::mediaStatusChanged, this, &ViewerVideo::changed);
    connect(m_player, &ZMediaPlayer::errorChanged, this, &ViewerVideo::changed);
    connect(m_player, &ZMediaPlayer::mutedChanged, this, &ViewerVideo::changed);
    connect(m_player, &ZMediaPlayer::durationChanged, this, &ViewerVideo::changed);
    connect(m_player, &ZMediaPlayer::positionChanged, this, &ViewerVideo::positionChanged);
}

void ViewerVideo::play(const QString& originalUrl, const QString& localUrl, const QString& error) {
    if (!m_state || !m_state->currentIsVideo()) return;
    const QString file = m_state->finishVideoFetch(originalUrl, localUrl, error);
    if (file.isEmpty()) return;
    if (!m_player) createPlayer();
    m_player->setSource(QUrl(file));
    if (m_client->appLock()->locked()) m_player->pause();
    else m_player->play();
    emit changed();
}

void ViewerVideo::pauseWhenLocked() {
    if (m_client->appLock()->locked() && playing()) m_player->pause();
}

ViewerDriver::ViewerDriver(QObject* parent) : QObject(parent), m_client(Network::ZaloClient::s_instance) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &ViewerDriver::changed);
    if (!m_client) return;
    m_screenshotMode = m_client->screenshot()->previewOpen();
    connect(m_client->screenshot(), &ScreenshotService::previewChanged, this, &ViewerDriver::syncMode);
    if (auto* theme = Platform::ThemeManager::s_instance) {
        connect(theme, &Platform::ThemeManager::darkModeChanged, this, [this](bool dark) {
            if (m_screenshotMode) m_client->screenshot()->setDarkBackdrop(dark);
        });
    }
}

ViewerDriver::~ViewerDriver() {
    m_video.release();
}

ImageViewerState* ViewerDriver::source() const {
    return m_source.data();
}

void ViewerDriver::setSource(ImageViewerState* source) {
    if (m_source == source) return;
    if (m_source) m_source->disconnect(this);
    m_source = source;
    m_video.setState(source);
    if (source) connectSource();
    emit sourceChanged();
    emit changed();
}

void ViewerDriver::connectSource() {
    using State = ImageViewerState;
    m_annotating = m_source->annotating();
    for (const auto signal : {&State::countChanged, &State::selectedIndexesChanged, &State::currentIsVideoChanged,
                              &State::currentIsAnimatedChanged, &State::currentSenderNameChanged,
                              &State::currentIsMineChanged, &State::currentTsChanged, &State::angleChanged,
                              &State::itemsChanged, &State::indexChanged}) {
        connect(m_source, signal, this, &ViewerDriver::changed);
    }
    connect(m_source, &State::annotatingChanged, this, &ViewerDriver::syncAnnotating);
    connect(m_source, &State::viewResetRequested, this, &ViewerDriver::homeRequested);
    connect(m_source, &State::zoomChanged, this, [this]() {
        emit zoomChanged();
        if (zoom() <= 1.0) emit homeRequested();
    });
    connect(m_source, &State::currentUrlChanged, this, &ViewerDriver::showCurrent);
}

AnnotationCanvasItem* ViewerDriver::canvas() const {
    return m_canvas.data();
}

void ViewerDriver::setCanvas(AnnotationCanvasItem* canvas) {
    if (m_canvas == canvas) return;
    if (m_canvas) m_canvas->disconnect(this);
    m_canvas = canvas;
    if (canvas) connect(canvas, &AnnotationCanvasItem::exportFinished, this, &ViewerDriver::finishExport);
    emit canvasChanged();
}

void ViewerDriver::componentComplete() {
    if (!m_source || !m_canvas || !m_client) return;
    if (m_screenshotMode) enterScreenshot();
    else if (isVideo() && !url().isEmpty()) m_video.load();
}

int ViewerDriver::count() const {
    return m_screenshotMode || !m_source ? 0 : m_source->count();
}

bool ViewerDriver::multiSelect() const {
    return !m_screenshotMode && m_source && m_source->selectedCount() > 0;
}

bool ViewerDriver::isVideo() const {
    return !m_screenshotMode && m_source && m_source->currentIsVideo();
}

bool ViewerDriver::animated() const {
    return !m_screenshotMode && m_source && m_source->currentIsAnimated();
}

double ViewerDriver::angle() const {
    return m_screenshotMode || !m_source ? 0.0 : m_source->angle();
}

bool ViewerDriver::drawnOn() const {
    return m_canvas && m_canvas->strokeCount() > 0;
}

QString ViewerDriver::url() const {
    return m_source ? m_source->currentUrl() : QString();
}

QString ViewerDriver::title() const {
    if (m_screenshotMode) return L("Xem trước ảnh chụp", "Screenshot preview");
    if (!m_source) return {};
    return m_source->currentIsMine() ? L("Bạn", "You") : m_source->currentSenderName();
}

QString ViewerDriver::subtitle() const {
    if (!m_screenshotMode) {
        const double ts = m_source ? m_source->currentTs() : 0.0;
        return ts < kFirstRealTs ? QString()
                                 : QDateTime::fromMSecsSinceEpoch(qint64(ts)).toString(QStringLiteral("HH:mm dd/MM/yyyy"));
    }
    const ScreenshotService* shot = m_client->screenshot();
    if (shot->imageWidth() <= 0 || shot->imageHeight() <= 0) return {};
    const QString size = QStringLiteral("%1 × %2").arg(shot->imageWidth()).arg(shot->imageHeight());
    const QString ratio = shot->aspectRatioLabel();
    return ratio.isEmpty() ? size : size + QStringLiteral(" · ") + ratio;
}

QString ViewerDriver::failure() const {
    if (!isVideo()) return L("Không tải được ảnh", "Couldn't load the picture");
    return m_client && m_client->multimediaAvailable()
        ? L("Không phát được video trực tiếp trong ứng dụng", "Couldn't play the video in-app")
        : L("Máy này chưa phát được video", "Video playback isn't available on this computer");
}

QString ViewerDriver::preview() const {
    if (m_screenshotMode || !m_source || isVideo()) return {};
    const ImageViewerEntry* entry = m_source->entries()->at(m_source->index());
    return entry && entry->thumb() != entry->url() ? entry->thumb() : QString();
}

QString ViewerDriver::previewNotice() const {
    return L("Không tải được ảnh gốc, đang hiện bản xem trước", "Couldn't load the original, showing the preview");
}

QString ViewerDriver::saveTitle() const {
    if (m_screenshotMode) return L("Lưu ảnh chụp màn hình", "Save screenshot");
    return isVideo() ? L("Lưu video", "Save video") : L("Lưu ảnh", "Save picture");
}

QStringList ViewerDriver::saveFilters() const {
    const QString any = L("Tất cả tệp (*)", "All files (*)");
    if (m_screenshotMode)
        return {L("Ảnh PNG (*.png)", "PNG image (*.png)"), L("Ảnh JPEG (*.jpg *.jpeg)", "JPEG image (*.jpg *.jpeg)"), any};
    if (isVideo())
        return {L("Video (*.mp4 *.mov *.webm *.mkv *.m4v *.avi)", "Videos (*.mp4 *.mov *.webm *.mkv *.m4v *.avi)"), any};
    return {L("Hình ảnh (*.jpg *.jpeg *.png *.webp *.gif)", "Images (*.jpg *.jpeg *.png *.webp *.gif)"), any};
}

double ViewerDriver::zoom() const {
    return m_source ? m_source->zoom() : 1.0;
}

void ViewerDriver::setZoom(double zoom) {
    if (m_source) m_source->setZoom(zoom);
}

void ViewerDriver::setAnnotating(bool annotating) {
    if (m_annotating == annotating) return;
    m_annotating = annotating;
    if (!m_screenshotMode && m_source) m_source->setAnnotating(annotating);
    emit annotatingChanged();
}

void ViewerDriver::syncAnnotating() {
    if (!m_screenshotMode) setAnnotating(m_source->annotating());
}

void ViewerDriver::setReloading(bool reloading) {
    if (m_reloading == reloading) return;
    m_reloading = reloading;
    emit reloadingChanged();
}

void ViewerDriver::syncMode() {
    const bool open = m_client->screenshot()->previewOpen();
    const bool switched = m_screenshotMode != open;
    m_screenshotMode = open;
    emit changed();
    if (!switched || !m_source || !m_canvas) return;
    if (open) {
        enterScreenshot();
        return;
    }
    setAnnotating(m_source->annotating());
    m_canvas->setTool(QStringLiteral("pen"));
}

void ViewerDriver::enterScreenshot() {
    m_video.stop();
    ScreenshotService* shot = m_client->screenshot();
    if (const auto* theme = Platform::ThemeManager::s_instance) shot->setDarkBackdrop(theme->isDarkMode());
    m_source->fitView();
    setAnnotating(true);
    m_canvas->setTool(shot->captureMode() == QLatin1String("window_region") ? QStringLiteral("crop") : QStringLiteral("none"));
    emit focusRequested();
}

void ViewerDriver::showCurrent() {
    if (m_canvas) m_canvas->cancelPendingExports();
    m_video.stop();
    if (isVideo() && !url().isEmpty()) m_video.load();
    else m_video.drop();
}

void ViewerDriver::go(int step) {
    const int total = count();
    if (total < 2) return;
    showAt((m_source->index() + step + total) % total);
}

void ViewerDriver::pickThumb(int index, int modifiers) {
    if (m_source->selectionMode() || (modifiers & (Qt::ControlModifier | Qt::ShiftModifier)) != 0)
        m_source->toggleSelected(index);
    else
        showAt(index);
}

void ViewerDriver::showAt(int index) {
    m_video.stop();
    m_source->setIndex(index);
    m_canvas->cancelPendingExports();
    m_source->resetViewState();
    m_canvas->clearStrokes();
}

void ViewerDriver::rollWheel(double angle, double pixels, int phase, int modifiers) {
    const bool browses = count() > 1 && !m_annotating && !drawnOn();
    if (!browses || (modifiers & Qt::ControlModifier) != 0) {
        m_source->wheelZoom(angle);
        return;
    }
    const int step = m_source->wheelStep(int(angle), int(pixels), phase);
    if (step != 0) go(step);
}

bool ViewerDriver::pressKey(int key, int modifiers) {
    const bool picture = !isVideo();
    switch (key) {
    case Qt::Key_Escape: close(); return true;
    case Qt::Key_Left: go(-1); return true;
    case Qt::Key_Right: go(1); return true;
    case Qt::Key_Plus:
    case Qt::Key_Equal: m_source->zoomBy(kZoomIn); return true;
    case Qt::Key_Minus: m_source->zoomBy(kZoomOut); return true;
    case Qt::Key_0: m_source->fitView(); return true;
    case Qt::Key_Space:
        if (picture) return false;
        m_video.toggle();
        return true;
    case Qt::Key_R:
        if (!picture || m_screenshotMode) return false;
        m_source->rotate((modifiers & Qt::ShiftModifier) != 0 ? -90 : 90);
        return true;
    default: return (modifiers & Qt::ControlModifier) != 0 && pressCommand(key);
    }
}

bool ViewerDriver::pressCommand(int key) {
    const bool picture = !isVideo();
    if (key == Qt::Key_C && picture) copy();
    else if (key == Qt::Key_P && picture && !m_screenshotMode) print();
    else if (key == Qt::Key_S) emit saveRequested();
    else if (key == Qt::Key_Z && (m_screenshotMode || m_annotating)) m_canvas->undo();
    else return false;
    return true;
}

void ViewerDriver::showTools(bool shown) {
    setAnnotating(shown);
    if (m_screenshotMode && !shown) m_canvas->setTool(QStringLiteral("none"));
}

void ViewerDriver::pickTool(const QString& tool) {
    m_canvas->setTool(m_screenshotMode && m_canvas->tool() == tool ? QStringLiteral("none") : tool);
}

void ViewerDriver::resetEdits() {
    m_canvas->setTool(QStringLiteral("none"));
    m_client->screenshot()->resetEdits();
}

void ViewerDriver::exportAs(const QString& action, const QString& path, const QString& destination) {
    m_canvas->exportAnnotatedImage(action, url(), path, destination, angle());
}

void ViewerDriver::copy() {
    auto* saver = m_client->mediaSaver();
    if (!m_canvas->copyEdited(url(), isVideo(), saver->annotatedImagePath(), angle())) saver->copyImage(url());
}

void ViewerDriver::print() {
    if (drawnOn() && !isVideo()) exportAs(QStringLiteral("print"), m_client->mediaSaver()->annotatedImagePath());
    else m_client->printMedia(url());
}

void ViewerDriver::compose() {
    if (drawnOn()) exportAs(QStringLiteral("compose"), m_client->mediaSaver()->doodlePath());
    else m_client->showNotice(L("Hãy vẽ gì đó trước khi thêm vào tin nhắn.", "Draw something before adding it to the message."));
}

void ViewerDriver::retry() {
    if (url().isEmpty()) return;
    if (isVideo()) {
        m_video.release();
        m_video.load();
        return;
    }
    setReloading(true);
    setReloading(false);
}

void ViewerDriver::downloadSelected() {
    m_client->mediaSaver()->saveBatch(m_source->entries()->saveItems(m_source->selectedIndexes()));
}

void ViewerDriver::close() {
    m_video.stop();
    if (m_screenshotMode) m_client->screenshot()->closePreview();
    else m_source->close();
}

QString ViewerDriver::suggestedFile() const {
    return m_screenshotMode ? m_client->files()->timestampedFileUrl(QStringLiteral("zalos-screenshot.png"))
                            : m_client->mediaSaver()->viewerSaveUrl(url(), drawnOn(), isVideo());
}

void ViewerDriver::saveTo(const QUrl& file) {
    auto* saver = m_client->mediaSaver();
    const QString destination = file.toString();
    if (m_screenshotMode) m_client->screenshot()->saveToUrl(file);
    else if (isVideo()) saver->saveMedia(url(), destination);
    else if (drawnOn()) exportAs(QStringLiteral("save"), saver->annotatedImagePath(), destination);
    else saver->savePhoto(url(), destination);
}

void ViewerDriver::finishExport(const QString& action, const QString& path, const QString& destination, bool ok) {
    const QString picture = QStringLiteral("file://") + path;
    if (action == QLatin1String("copy")) {
        if (ok) m_client->mediaSaver()->copyImage(picture);
        else m_client->showNotice(L("Không sao chép được ảnh.", "Couldn't copy the picture."));
    } else if (action == QLatin1String("print")) {
        if (ok) m_client->printMedia(picture);
        else m_client->showNotice(L("Không tải được hình ảnh để in.", "Couldn't load picture for printing."));
    } else if (action == QLatin1String("save")) {
        m_client->mediaSaver()->savePhoto(ok ? picture : url(), destination);
    } else if (action == QLatin1String("compose")) {
        finishCompose(path, ok);
    }
}

void ViewerDriver::finishCompose(const QString& path, bool ok) {
    if (!ok) {
        m_client->showNotice(L("Không lưu được hình vẽ. Hãy thử lại.", "Couldn't save the drawing. Try again."));
        return;
    }
    emit m_source->drawingReady(path);
    m_source->close();
}

}
