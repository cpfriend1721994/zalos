#pragma once

#include <QByteArray>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>
#include "core/media/z_video_frame.h"
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <optional>

#include "call_views.h"

namespace Zalos::Core::Call {

class CameraSender;

class CallCapture : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool cameraOn READ cameraOn NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool cameraAvailable READ cameraAvailable NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool screenShareOn READ screenShareOn NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool screenSharePending READ screenSharePending NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool screenShareAvailable READ screenShareAvailable NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString cameraError READ cameraError NOTIFY stateChanged FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Call::CallScreenSourceView> screenSources READ screenSources NOTIFY screenSourcesChanged FINAL)
    Q_PROPERTY(bool screenPickerOpen READ screenPickerOpen NOTIFY screenPickerChanged FINAL)

public:
    struct Link {
        std::function<bool()> connected;
        std::function<bool()> isVideo;
        std::function<bool()> isGroup;
        std::function<void()> prepareVideo;
        std::function<void(const QJsonObject&)> sendAction;
        std::function<qint64()> unsentBytes;
        std::function<void(const QJsonObject&, const QByteArray&)> sendVideo;
    };

    struct ScreenSourceDesc {
        QString name;
        QRect geometry;
        bool isPrimary{false};
        QString preview;
    };

    explicit CallCapture(Link link, QObject* parent = nullptr);

    bool cameraOn() const { return m_cameraOn; }
    bool cameraAvailable() const;
    bool screenShareOn() const { return m_screenShareOn; }
    bool screenSharePending() const { return m_screenSharePending; }
    bool screenShareAvailable() const;
    QString cameraError() const { return m_cameraError; }
    QQmlListProperty<CallScreenSourceView> screenSources() { return viewList(this, &m_screenViews); }
    bool screenPickerOpen() const { return m_screenPickerOpen; }

    Q_INVOKABLE void setLocalVideoSink(Zalos::Core::Media::ZVideoSink* sink);
    Q_INVOKABLE void setCamera(bool on);
    void setScreenShare(bool on);
    Q_INVOKABLE void requestScreenShare();
    Q_INVOKABLE void startScreenShareTarget(const QString& targetId);
    Q_INVOKABLE void closeScreenPicker();

    void prepareCall(bool wantCamera);
    void refreshCamera();
    void setCameraPresent(bool present);
    void planCamera(bool on) { m_cameraOn = on; }
    void setPreferredCamera(const QString& id);
    void setCallConnected(bool connected, bool justConnected);
    void applyEngineState(const QJsonObject& state);
    void requestKeyFrame();
    void stop();
    void openScreenPickerForTesting(const QVariantList& sources);

    static QVariantList buildScreenSourcesFromDescriptors(const QList<ScreenSourceDesc>& screens, const QString& allPreview);

signals:
    void stateChanged();
    void screenSourcesChanged();
    void screenPickerChanged();

private:
    CameraSender* sender();
    bool probeCamera();
    void applyScreenShareTarget(const QString& targetId);
    void syncScreenSourceViews();
    void loadPreviews(QList<ScreenSourceDesc> screens, const QList<QPair<QRect, QImage>>& shots);

    Link m_link;
    CameraSender* m_sender{nullptr};
    QPointer<Media::ZVideoSink> m_localSink;
    QString m_preferredCameraId;
    QString m_cameraError;
    mutable std::optional<bool> m_cameraPresent;
    bool m_cameraOn{false};
    bool m_prevCameraOn{false};
    bool m_screenShareOn{false};
    bool m_screenSharePending{false};
    bool m_screenPickerOpen{false};
    quint64 m_previewRun{0};
    QVariantList m_screenSources;
    QList<CallScreenSourceView*> m_screenViews;
};

}
