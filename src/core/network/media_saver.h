#pragma once

#include <QStringList>
#include <QVariantList>

#include <functional>
#include <memory>

#include "session_service.h"

namespace Zalos::Core::Network {

class FileTransfers;

class MediaSaver : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

public:
    struct Hooks : ServiceHooks {
        std::function<QStringList(const QString& msgId)> albumUrls;
        std::function<QVariantList(const QStringList& msgIds)> messageItems;
        std::function<QString()> conversationName;
    };
    struct PhotoExport {
        QString error;
        QString path;
        bool keptOriginal{false};
    };

    MediaSaver(Hooks hooks, FileTransfers* files, QObject* parent = nullptr);

    void exportPhoto(const QString& url, const QString& path, std::function<void(const PhotoExport&)> done);

    Q_INVOKABLE void prepareSave(const QString& url, const QString& name);
    Q_INVOKABLE void saveMedia(const QString& url, const QString& destinationFileUrl);
    Q_INVOKABLE void savePhoto(const QString& url, const QString& destinationFileUrl);
    Q_INVOKABLE void saveAlbum(const QString& msgId);
    Q_INVOKABLE bool saveMessages(const QStringList& msgIds);
    Q_INVOKABLE bool saveBatch(const QVariantList& items);
    Q_INVOKABLE void copyImage(const QString& url);
    Q_INVOKABLE QString fileSaveUrl(const QString& name) const;
    Q_INVOKABLE QString mediaSaveUrl(const QString& url) const;
    Q_INVOKABLE QString photoSaveUrl(const QString& url) const;
    Q_INVOKABLE QString editedPhotoSaveUrl(const QString& url) const;
    Q_INVOKABLE QString viewerSaveUrl(const QString& url, bool drawnOn, bool isVideo) const;
    Q_INVOKABLE QString annotatedImagePath() const;
    Q_INVOKABLE QString doodlePath() const;
    Q_INVOKABLE QString blankDrawing(const QString& colorHex = QStringLiteral("#FFFFFF")) const;
    Q_INVOKABLE void cropDrawing(const QString& sourceUrl, qreal x, qreal y, qreal w, qreal h);

    static QString photoFileName(const QString& url);

signals:
    void saveReady(const QString& url, const QString& name);
    void drawingReady(const QString& url);

private:
    struct Batch;
    void runBatch(const std::shared_ptr<Batch>& batch);
    void finishBatch(const Batch& batch);

    Hooks m_hooks;
    FileTransfers* m_files;
    bool m_batchActive{false};
    quint64 m_prepareSeq{0};
};

}
