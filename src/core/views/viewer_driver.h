#pragma once

#include <QObject>
#include <QPointer>
#include <QQmlParserStatus>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

Q_MOC_INCLUDE("views/annotation_canvas_item.h")
Q_MOC_INCLUDE("views/media_views.h")

namespace Zalos::Core::Media { class ZMediaPlayer; }
namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class AnnotationCanvasItem;
class ImageViewerState;

class ViewerVideo : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QObject* output READ output WRITE setOutput NOTIFY outputChanged FINAL)
    Q_PROPERTY(bool playing READ playing NOTIFY changed FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    Q_PROPERTY(bool failed READ failed NOTIFY changed FINAL)
    Q_PROPERTY(bool muted READ muted NOTIFY changed FINAL)
    Q_PROPERTY(double duration READ duration NOTIFY changed FINAL)
    Q_PROPERTY(double position READ position NOTIFY positionChanged FINAL)

public:
    explicit ViewerVideo(QObject* parent = nullptr);

    void setState(ImageViewerState* state);
    QObject* output() const { return m_output.data(); }
    void setOutput(QObject* output);
    bool playing() const;
    bool loading() const;
    bool failed() const;
    bool muted() const;
    double duration() const;
    double position() const;

    Q_INVOKABLE void toggle();
    Q_INVOKABLE void toggleMuted();
    Q_INVOKABLE void seek(double position);

    void load();
    void stop();
    void release();
    void drop();

signals:
    void changed();
    void positionChanged();
    void outputChanged();

private:
    void play(const QString& originalUrl, const QString& localUrl, const QString& error);
    void pauseWhenLocked();
    void createPlayer();

    QPointer<Network::ZaloClient> m_client;
    QPointer<ImageViewerState> m_state;
    QPointer<QObject> m_output;
    QPointer<Media::ZMediaPlayer> m_player;
};

class ViewerDriver : public QObject, public QQmlParserStatus {
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    QML_NAMED_ELEMENT(ViewerDriver)
    Q_PROPERTY(Zalos::Core::Views::ImageViewerState* source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::AnnotationCanvasItem* canvas READ canvas WRITE setCanvas NOTIFY canvasChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::ViewerVideo* video READ video CONSTANT FINAL)
    Q_PROPERTY(bool screenshotMode READ screenshotMode NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(bool multiSelect READ multiSelect NOTIFY changed FINAL)
    Q_PROPERTY(bool isVideo READ isVideo NOTIFY changed FINAL)
    Q_PROPERTY(bool animated READ animated NOTIFY changed FINAL)
    Q_PROPERTY(double angle READ angle NOTIFY changed FINAL)
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY changed FINAL)
    Q_PROPERTY(QString failure READ failure NOTIFY changed FINAL)
    Q_PROPERTY(QString preview READ preview NOTIFY changed FINAL)
    Q_PROPERTY(QString previewNotice READ previewNotice NOTIFY changed FINAL)
    Q_PROPERTY(QString saveTitle READ saveTitle NOTIFY changed FINAL)
    Q_PROPERTY(QStringList saveFilters READ saveFilters NOTIFY changed FINAL)
    Q_PROPERTY(bool reloading READ reloading NOTIFY reloadingChanged FINAL)
    Q_PROPERTY(double zoom READ zoom WRITE setZoom NOTIFY zoomChanged FINAL)
    Q_PROPERTY(bool annotating READ annotating WRITE setAnnotating NOTIFY annotatingChanged FINAL)

public:
    explicit ViewerDriver(QObject* parent = nullptr);
    ~ViewerDriver() override;

    void classBegin() override {}
    void componentComplete() override;

    ImageViewerState* source() const;
    void setSource(ImageViewerState* source);
    AnnotationCanvasItem* canvas() const;
    void setCanvas(AnnotationCanvasItem* canvas);
    ViewerVideo* video() { return &m_video; }

    bool screenshotMode() const { return m_screenshotMode; }
    int count() const;
    bool multiSelect() const;
    bool isVideo() const;
    bool animated() const;
    double angle() const;
    QString title() const;
    QString subtitle() const;
    QString failure() const;
    QString preview() const;
    QString previewNotice() const;
    QString saveTitle() const;
    QStringList saveFilters() const;
    bool reloading() const { return m_reloading; }
    double zoom() const;
    void setZoom(double zoom);
    bool annotating() const { return m_annotating; }
    void setAnnotating(bool annotating);

    Q_INVOKABLE void go(int step);
    Q_INVOKABLE void pickThumb(int index, int modifiers);
    Q_INVOKABLE void rollWheel(double angle, double pixels, int phase, int modifiers);
    Q_INVOKABLE bool pressKey(int key, int modifiers);
    Q_INVOKABLE void showTools(bool shown);
    Q_INVOKABLE void pickTool(const QString& tool);
    Q_INVOKABLE void resetEdits();
    Q_INVOKABLE void copy();
    Q_INVOKABLE void print();
    Q_INVOKABLE void compose();
    Q_INVOKABLE void retry();
    Q_INVOKABLE void downloadSelected();
    Q_INVOKABLE void close();
    Q_INVOKABLE QString suggestedFile() const;
    Q_INVOKABLE void saveTo(const QUrl& file);

signals:
    void sourceChanged();
    void canvasChanged();
    void changed();
    void reloadingChanged();
    void zoomChanged();
    void annotatingChanged();
    void homeRequested();
    void focusRequested();
    void saveRequested();

private:
    bool drawnOn() const;
    QString url() const;
    void connectSource();
    void syncMode();
    void enterScreenshot();
    void syncAnnotating();
    void showCurrent();
    void showAt(int index);
    void setReloading(bool reloading);
    bool pressCommand(int key);
    void exportAs(const QString& action, const QString& path, const QString& destination = QString());
    void finishExport(const QString& action, const QString& path, const QString& destination, bool ok);
    void finishCompose(const QString& path, bool ok);

    QPointer<Network::ZaloClient> m_client;
    QPointer<ImageViewerState> m_source;
    QPointer<AnnotationCanvasItem> m_canvas;
    ViewerVideo m_video;
    bool m_screenshotMode{false};
    bool m_annotating{false};
    bool m_reloading{false};
};

}
