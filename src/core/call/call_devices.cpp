#include "call_devices.h"

#include <QAudioDevice>
#include <QCameraDevice>
#include <QMediaDevices>
#include <QPointer>
#include <QTimer>

#include <algorithm>

#include "core/media/media_utils.h"
#include "platform/app_settings.h"
#include "platform/multimedia_support.h"

namespace Zalos::Core::Call {

namespace AppSettings = Zalos::Core::Platform::AppSettings;

namespace {

QVariantList audioRows(const QList<QAudioDevice>& devices) {
    QVariantList rows;
    for (const QAudioDevice& device : devices) {
        const QString id = QString::fromUtf8(device.id());
        if (id.isEmpty() || id.endsWith(QLatin1String(".monitor")) || id.startsWith(QLatin1String("zcall_ec_"))
            || id.startsWith(QLatin1String("raop_sink."))) {
            continue;
        }
        const QString name = device.description().isEmpty() ? id : device.description();
        rows.append(QVariantMap{{"id", id}, {"name", name}});
    }
    return rows;
}

}

CallDevices::CallDevices(QObject* parent) : QObject(parent) {
    connect(this, &CallDevices::changed, this, &CallDevices::syncViewLists);
    m_selectedMicId = AppSettings::readString(QStringLiteral("call/micDevice"));
    m_selectedSpeakerId = AppSettings::readString(QStringLiteral("call/speakerDevice"));
    m_selectedCameraId = AppSettings::readString(QStringLiteral("call/cameraDevice"));
    m_noiseSuppression = AppSettings::readBool(QStringLiteral("call/noiseSuppression"),
                                               qEnvironmentVariable("ZCALL_NOISE_SUPPRESSION") == QLatin1String("1"));
    m_micVolumeTimer = new QTimer(this);
    m_micVolumeTimer->setSingleShot(true);
    m_micVolumeTimer->setInterval(50);
    connect(m_micVolumeTimer, &QTimer::timeout, this, &CallDevices::flushMicVolume);
}

void CallDevices::sendSelection() {
    if (!m_selectedMicId.isEmpty())
        emit engineAction({{"action", "device"}, {"kind", "mic"}, {"id", m_selectedMicId}});
    if (!m_selectedSpeakerId.isEmpty())
        emit engineAction({{"action", "device"}, {"kind", "speaker"}, {"id", m_selectedSpeakerId}});
    emit engineAction({{"action", "noiseSuppression"}, {"on", m_noiseSuppression}});
}

void CallDevices::applyEngineState(const QJsonObject& state) {
    bool different = false;
    const QJsonValue volume = state.value("micVolume");
    if (volume.isDouble()) {
        const int value = std::clamp(volume.toInt(100), 0, 100);
        different = value != m_micVolume;
        m_micVolume = value;
    }
    const QJsonValue autoGain = state.value("micAutoGain");
    if (autoGain.isBool()) {
        different = different || autoGain.toBool() != m_micAutoGain;
        m_micAutoGain = autoGain.toBool();
    }
    const QJsonValue noiseAvailable = state.value("noiseSuppressionAvailable");
    if (noiseAvailable.isBool()) {
        different = different || noiseAvailable.toBool() != m_noiseSuppressionAvailable;
        m_noiseSuppressionAvailable = noiseAvailable.toBool();
    }
    if (different) emit micChanged();
}

void CallDevices::applyMicLevel(int level) {
    const int value = std::clamp(level, 0, 127);
    if (m_micLevel == value) return;
    m_micLevel = value;
    emit micChanged();
}

void CallDevices::resetMic() {
    m_micLevel = 60;
    m_micVolume = 100;
    m_micAutoGain = true;
    m_noiseSuppressionAvailable = true;
    emit micChanged();
}

void CallDevices::cancelPendingVolume() {
    m_micVolumeTimer->stop();
    m_micVolumeRequested = -1;
}

void CallDevices::refresh() {
    if (!Platform::MultimediaSupport::available()) return;
    if (!m_mediaDevices) {
        m_mediaDevices = new QMediaDevices(this);
        connect(m_mediaDevices, &QMediaDevices::audioInputsChanged, this, &CallDevices::refresh);
        connect(m_mediaDevices, &QMediaDevices::audioOutputsChanged, this, &CallDevices::refresh);
    }
    if (m_scanning) return;
    m_scanning = true;
    const QPointer<CallDevices> self(this);
    QMetaObject::invokeMethod(this, [self]() {
        if (!self) return;
        const QVariantList ins = audioRows(QMediaDevices::audioInputs());
        const QVariantList outs = audioRows(QMediaDevices::audioOutputs());
        QVariantList nonIr;
        QVariantList allCams;
        for (const QCameraDevice& dev : QMediaDevices::videoInputs()) {
            const QString id = QString::fromUtf8(dev.id());
            const QString name = dev.description().isEmpty() ? id : dev.description();
            const QVariantMap item{{"id", id}, {"name", name}};
            allCams.append(item);
            if (!Media::MediaUtils::isIrCamera(name)) nonIr.append(item);
        }
        const QVariantList cams = nonIr.isEmpty() ? allCams : nonIr;

        const bool different = !self->m_cached
                               || self->m_audioInputs != ins
                               || self->m_audioOutputs != outs
                               || self->m_cameras != cams;
        self->m_audioInputs = ins;
        self->m_audioOutputs = outs;
        self->m_cameras = cams;
        self->m_cached = true;
        self->m_scanning = false;
        if (different) emit self->changed();
    }, Qt::QueuedConnection);
}

void CallDevices::requestIfNeeded() {
    if (!Platform::MultimediaSupport::available() || m_cached) return;
    refresh();
}

QList<CallDeviceView*> CallDevices::views(const QString& kind) {
    requestIfNeeded();
    if (kind == QLatin1String("mic")) return m_audioInputViews;
    if (kind == QLatin1String("speaker")) return m_audioOutputViews;
    if (kind == QLatin1String("camera")) return m_cameraViews;
    return {};
}

QStringList CallDevices::labels(const QString& kind, const QString& defaultLabel) {
    QStringList labels{defaultLabel};
    for (const CallDeviceView* device : views(kind)) labels.append(device->name());
    return labels;
}

int CallDevices::indexOf(const QString& kind, const QString& selectedId) {
    if (selectedId.isEmpty()) return 0;
    const QList<CallDeviceView*> found = views(kind);
    for (qsizetype i = 0; i < found.size(); ++i) {
        if (found.at(i)->deviceId() == selectedId) return static_cast<int>(i) + 1;
    }
    return 0;
}

QString CallDevices::idAt(const QString& kind, int index) {
    const QList<CallDeviceView*> found = views(kind);
    if (index <= 0 || index > found.size()) return {};
    return found.at(index - 1)->deviceId();
}

void CallDevices::setForTesting(const QVariantList& mics, const QVariantList& speakers, const QVariantList& cameras) {
    m_audioInputs = mics;
    m_audioOutputs = speakers;
    m_cameras = cameras;
    m_cached = true;
    emit changed();
}

void CallDevices::setMicVolume(int pct) {
    const int clamped = std::clamp(pct, 0, 100);
    const bool autoGainWasOn = m_micAutoGain;
    bool changed = false;
    if (m_micVolume != clamped) {
        m_micVolume = clamped;
        changed = true;
    }
    if (m_micAutoGain) {
        m_micAutoGain = false;
        changed = true;
    }
    if (changed) emit micChanged();
    if (clamped == m_micVolumeRequested && !autoGainWasOn) return;
    m_micVolumeRequested = clamped;
    if (!m_micVolumeTimer->isActive()) m_micVolumeTimer->start();
}

void CallDevices::flushMicVolume() {
    emit engineAction({{"action", "micVolume"}, {"value", m_micVolumeRequested}});
}

void CallDevices::syncViewLists() {
    syncViews(m_audioInputViews, this, m_audioInputs);
    syncViews(m_audioOutputViews, this, m_audioOutputs);
    syncViews(m_cameraViews, this, m_cameras);
    ++m_revision;
}

void CallDevices::selectAudioDevice(const QString& kind, const QString& id) {
    if (kind != QLatin1String("mic") && kind != QLatin1String("speaker")) return;
    if (kind == QLatin1String("mic")) {
        m_selectedMicId = id;
        AppSettings::writeString(QStringLiteral("call/micDevice"), id);
    } else {
        m_selectedSpeakerId = id;
        AppSettings::writeString(QStringLiteral("call/speakerDevice"), id);
    }
    emit changed();
    emit engineAction({{"action", "device"}, {"kind", kind}, {"id", id}});
}

void CallDevices::selectCameraDevice(const QString& id) {
    m_selectedCameraId = id;
    AppSettings::writeString(QStringLiteral("call/cameraDevice"), id);
    emit changed();
    emit cameraSelected(id);
}

void CallDevices::setMicAutoGain(bool on) {
    if (m_micAutoGain != on) {
        m_micAutoGain = on;
        emit micChanged();
    }
    emit engineAction({{"action", "micAutoGain"}, {"on", on}});
}

void CallDevices::setNoiseSuppression(bool on) {
    if (!m_noiseSuppressionAvailable || m_noiseSuppression == on) return;
    m_noiseSuppression = on;
    AppSettings::writeBool(QStringLiteral("call/noiseSuppression"), on);
    emit micChanged();
    emit engineAction({{"action", "noiseSuppression"}, {"on", on}});
}

}
