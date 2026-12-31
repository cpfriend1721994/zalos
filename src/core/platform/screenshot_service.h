#pragma once

#include <QImage>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "platform/screenshot_annotations.h"

class QProcess;

namespace Zalos::Core::Platform {

class ScreenshotPreviewProvider : public QQuickImageProvider {
public:
    ScreenshotPreviewProvider();
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

    static QString publish(const QImage& image, quint64 revision);
    static void clear();
};

class ScreenshotService : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged FINAL)
    Q_PROPERTY(int captureDelaySeconds READ captureDelaySeconds WRITE setCaptureDelaySeconds NOTIFY captureDelayChanged FINAL)
    Q_PROPERTY(bool previewOpen READ previewOpen NOTIFY previewChanged FINAL)
    Q_PROPERTY(QString previewUrl READ previewUrl NOTIFY previewChanged FINAL)
    Q_PROPERTY(int imageWidth READ imageWidth NOTIFY previewChanged FINAL)
    Q_PROPERTY(int imageHeight READ imageHeight NOTIFY previewChanged FINAL)
    Q_PROPERTY(QString aspectRatioLabel READ aspectRatioLabel NOTIFY previewChanged FINAL)
    Q_PROPERTY(bool styledFrame READ styledFrame WRITE setStyledFrame NOTIFY previewChanged FINAL)
    Q_PROPERTY(bool darkBackdrop READ darkBackdrop WRITE setDarkBackdrop NOTIFY previewChanged FINAL)
    Q_PROPERTY(bool hasCrop READ hasCrop NOTIFY previewChanged FINAL)
    Q_PROPERTY(QString captureMode READ captureMode NOTIFY previewChanged FINAL)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY previewChanged FINAL)
    Q_PROPERTY(bool canReset READ canReset NOTIFY previewChanged FINAL)
    Q_PROPERTY(Zalos::Core::Platform::ScreenshotAnnotationModel* annotations READ annotations CONSTANT FINAL)

public:
    explicit ScreenshotService(QObject* parent = nullptr);
    ~ScreenshotService() override;

    bool busy() const { return m_busy; }
    int captureDelaySeconds() const { return m_captureDelaySeconds; }
    void setCaptureDelaySeconds(int seconds);
    int countdownSeconds() const { return m_countdownSeconds; }
    void keepPreview() { m_keepPreview = true; }
    bool previewOpen() const { return m_previewOpen; }
    QString previewUrl() const { return m_previewUrl; }
    QString previewPath() const;
    int imageWidth() const { return m_renderedImage.width(); }
    int imageHeight() const { return m_renderedImage.height(); }
    QString aspectRatioLabel() const;
    bool styledFrame() const { return m_styledFrame; }
    void setStyledFrame(bool enabled);
    bool darkBackdrop() const { return m_darkBackdrop; }
    void setDarkBackdrop(bool dark);
    int mosaicCount() const;
    bool hasCrop() const;
    QString captureMode() const { return m_captureMode; }
    bool canUndo() const { return !m_edits.isEmpty() || m_annotations->canUndo(); }
    bool canReset() const { return !m_edits.isEmpty() || m_styledFrame || m_annotations->hasShapes(); }
    ScreenshotAnnotationModel* annotations() const { return m_annotations; }

    void setLanguage(const QString& language);
    Q_INVOKABLE QString hintText(const QString& tool, const QString& captureMode, bool hasCrop, bool english) const;

    Q_INVOKABLE void registerWindow(QQuickWindow* window);
    Q_INVOKABLE void registerChatItem(QQuickItem* item);
    Q_INVOKABLE void captureZalosWindow(int delaySeconds = -1);
    Q_INVOKABLE void captureChatArea(int delaySeconds = -1);
    Q_INVOKABLE void captureRegion(bool hideWindow = false, int delaySeconds = -1);
    Q_INVOKABLE void addMosaicRect(qreal nx, qreal ny, qreal nw, qreal nh);
    Q_INVOKABLE void applyCrop(qreal nx, qreal ny, qreal nw, qreal nh);
    Q_INVOKABLE void undoEdit();
    Q_INVOKABLE void resetEdits();
    Q_INVOKABLE bool copyToClipboard();
    Q_INVOKABLE void sendToChat();
    Q_INVOKABLE void addToDraft();
    bool saveToFile(const QString& destinationFileUrl);
    Q_INVOKABLE bool saveToUrl(const QUrl& destinationFileUrl);
    Q_INVOKABLE void closePreview();
    void captureFromImageForTesting(const QImage& img, const QString& mode = QStringLiteral("window"));

public slots:
    void onPortalResponse(uint response, const QVariantMap& results);

signals:
    void stateChanged();
    void captureDelayChanged();
    void previewChanged();
    void hideWindowRequested();
    void restoreWindowRequested();
    void noticeRequested(const QString& text);
    void sendFileRequested(const QString& path);
    void addToDraftRequested(const QString& path);

private:
    struct EditOp {
        enum class Type { Crop, Mosaic };
        Type type;
        QRectF rect;
        quint64 stamp{0};
    };

    enum class PendingTarget { None, Window, ChatArea, Region };

    QString L(const QString& vi, const QString& en) const;
    void startCountdown(PendingTarget target, bool hideWindow, int delaySeconds);
    void executePendingCapture();
    void executeWindowCapture(const QString& mode = QStringLiteral("window"));
    void executeChatAreaCapture();
    void executeRegionCapture();
    void captureViaPortal();
    bool tryScreenGrabFallback(const QString& noticeText);
    void endCapture();
    void finishCaptureWithImage(const QImage& img, const QString& mode);
    void finishCaptureFailed(const QString& noticeText = QString());
    void disconnectPortal();
    void cleanupPreviewTempFiles();
    void renderPreview();
    QRectF mapFromRenderedToContent(qreal nx, qreal ny, qreal nw, qreal nh) const;
    QRectF contentInBase() const;
    QImage buildEditedImage() const;
    QImage applyStyledFrame(const QImage& source) const;
    QImage flattenedImage() const;
    QString writeTempPng(const QImage& img, const QString& prefix) const;

    static QRect normalizedToPixelRect(const QRectF& norm, const QSize& size);
    static void pixelateRegion(QImage& img, const QRect& rect);

    QString m_language{QStringLiteral("en")};
    QPointer<QQuickWindow> m_window;
    QPointer<QQuickItem> m_chatItem;
    QTimer m_countdownTimer;
    QPointer<QProcess> m_activeProcess;
    QString m_portalRequestPath;
    QString m_pendingTempFile;
    quint64 m_captureToken{0};
    quint64 m_previewSeq{0};
    ScreenshotAnnotationModel* m_annotations{nullptr};

    bool m_busy{false};
    int m_countdownSeconds{0};
    int m_captureDelaySeconds{0};
    PendingTarget m_pendingTarget{PendingTarget::None};
    bool m_pendingHideWindow{false};
    bool m_windowHiddenForCapture{false};

    bool m_previewOpen{false};
    bool m_keepPreview{false};
    QString m_previewUrl;
    mutable QString m_previewPath;
    QString m_captureMode{QStringLiteral("window")};
    bool m_styledFrame{false};
    bool m_darkBackdrop{false};
    QImage m_baseImage;
    QImage m_renderedImage;
    QRectF m_contentNormRect{0.0, 0.0, 1.0, 1.0};
    QList<EditOp> m_edits;
    mutable QStringList m_previewTempFiles;
};

}
