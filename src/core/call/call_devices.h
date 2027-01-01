#pragma once

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "call_views.h"

class QTimer;

namespace Zalos::Core::Call {

class CallDevices : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(int micVolume READ micVolume NOTIFY micChanged FINAL)
    Q_PROPERTY(bool micAutoGain READ micAutoGain NOTIFY micChanged FINAL)
    Q_PROPERTY(int micLevel READ micLevel NOTIFY micChanged FINAL)
    Q_PROPERTY(bool noiseSuppression READ noiseSuppression NOTIFY micChanged FINAL)
    Q_PROPERTY(bool noiseSuppressionAvailable READ noiseSuppressionAvailable NOTIFY micChanged FINAL)
    Q_PROPERTY(QString selectedMicId READ selectedMicId NOTIFY changed FINAL)
    Q_PROPERTY(QString selectedSpeakerId READ selectedSpeakerId NOTIFY changed FINAL)
    Q_PROPERTY(QString selectedCameraId READ selectedCameraId NOTIFY changed FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)

public:
    explicit CallDevices(QObject* parent = nullptr);

    int micVolume() const { return m_micVolume; }
    bool micAutoGain() const { return m_micAutoGain; }
    int micLevel() const { return m_micLevel; }
    bool noiseSuppression() const { return m_noiseSuppression; }
    bool noiseSuppressionAvailable() const { return m_noiseSuppressionAvailable; }
    QString selectedMicId() const { return m_selectedMicId; }
    QString selectedSpeakerId() const { return m_selectedSpeakerId; }
    QString selectedCameraId() const { return m_selectedCameraId; }
    int revision() const { return m_revision; }

    Q_INVOKABLE QStringList labels(const QString& kind, const QString& defaultLabel);
    Q_INVOKABLE int indexOf(const QString& kind, const QString& selectedId);
    Q_INVOKABLE QString idAt(const QString& kind, int index);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void chooseAt(const QString& kind, int index);
    Q_INVOKABLE void selectAudioDevice(const QString& kind, const QString& id);
    Q_INVOKABLE void selectCameraDevice(const QString& id);
    Q_INVOKABLE void setMicVolume(int pct);
    Q_INVOKABLE void setMicAutoGain(bool on);
    Q_INVOKABLE void setNoiseSuppression(bool on);

    void sendSelection();
    void applyEngineState(const QJsonObject& state);
    void applyMicLevel(int level);
    void resetMic();
    void cancelPendingVolume();
    void setForTesting(const QVariantList& mics, const QVariantList& speakers, const QVariantList& cameras);

signals:
    void changed();
    void micChanged();
    void engineAction(const QJsonObject& action);
    void cameraSelected(const QString& id);
    void camerasScanned(bool present);

private:
    void requestIfNeeded();
    void flushMicVolume();
    void syncViewLists();
    QList<CallDeviceView*> views(const QString& kind);

    QList<CallDeviceView*> m_audioInputViews;
    QList<CallDeviceView*> m_audioOutputViews;
    QList<CallDeviceView*> m_cameraViews;
    QVariantList m_audioInputs;
    QVariantList m_audioOutputs;
    QVariantList m_cameras;
    bool m_scanning{false};
    bool m_cached{false};
    int m_revision{0};
    QString m_selectedMicId;
    QString m_selectedSpeakerId;
    QString m_selectedCameraId;
    int m_micVolume{100};
    bool m_micAutoGain{true};
    bool m_noiseSuppression{false};
    bool m_noiseSuppressionAvailable{true};
    int m_micLevel{60};
    int m_micVolumeRequested{-1};
    QTimer* m_micVolumeTimer{nullptr};
};

}
