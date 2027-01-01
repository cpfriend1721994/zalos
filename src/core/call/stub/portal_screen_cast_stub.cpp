// SPDX-License-Identifier: MIT
#include "../portal_screen_cast.h"

namespace Zalos::Core::Call {

PipeWireVideoStream::PipeWireVideoStream(Callbacks callbacks) : m_callbacks(std::move(callbacks)) {}

PipeWireVideoStream::~PipeWireVideoStream() = default;

bool PipeWireVideoStream::available() {
    return false;
}

QByteArray PipeWireVideoStream::buildVideoFormatPod() {
    return {};
}

QByteArray PipeWireVideoStream::buildBuffersParamPod() {
    return {};
}

bool PipeWireVideoStream::parseVideoFormatPod(const void*, quint32*, int*, int*) {
    return false;
}

QImage PipeWireVideoStream::convertVideoBuffer(quint32, int, int, const uchar*, int, int) {
    return {};
}

QImage PipeWireVideoStream::convertVideoBuffer(quint32, int, int, const uchar*, int, int, int, int) {
    return {};
}

int PipeWireVideoStream::downscaleFactor(int, int, int, int) {
    return 1;
}

void PipeWireVideoStream::setMaxFrameSize(int maxSide, int maxShort) {
    m_maxSide.store(maxSide);
    m_maxShort.store(maxShort);
}

void PipeWireVideoStream::resetStreamingState() {
    m_streamingStarted = false;
    m_videoFormat = 0;
    m_videoWidth = 0;
    m_videoHeight = 0;
}

bool PipeWireVideoStream::start(int, quint32, QString* errorOut) {
    if (errorOut) *errorOut = QStringLiteral("pipewire_unavailable");
    return false;
}

void PipeWireVideoStream::teardown() {}

void PipeWireVideoStream::clearMappedBuffers() {
    m_mappedBuffers.clear();
}

void PipeWireVideoStream::handleParamChanged(quint32, const void*) {}

void PipeWireVideoStream::handleStateChanged(int, const char*) {}

void PipeWireVideoStream::handleAddBuffer(void*) {}

void PipeWireVideoStream::handleRemoveBuffer(void*) {}

void PipeWireVideoStream::handleProcess() {}

PortalScreenCast::PortalScreenCast(QObject* parent) : QObject(parent) {}

PortalScreenCast::~PortalScreenCast() = default;

bool PortalScreenCast::pipeWireAvailable() {
    return false;
}

bool PortalScreenCast::available() {
    return false;
}

bool PortalScreenCast::start() {
    m_active = false;
    m_stage = Stage::Idle;
    emit failed(QStringLiteral("portal_unavailable"));
    return false;
}

void PortalScreenCast::stop() {
    ++m_generation;
    m_stage = Stage::Idle;
    m_active = false;
    m_nextDueMs = -1;
}

QByteArray PortalScreenCast::buildVideoFormatPod() {
    return {};
}

QByteArray PortalScreenCast::buildBuffersParamPod() {
    return {};
}

bool PortalScreenCast::parseVideoFormatPod(const void*, quint32*, int*, int*) {
    return false;
}

QImage PortalScreenCast::convertVideoBuffer(quint32, int, int, const uchar*, int, int) {
    return {};
}

QImage PortalScreenCast::convertVideoBuffer(quint32, int, int, const uchar*, int, int, int, int) {
    return {};
}

int PortalScreenCast::downscaleFactor(int, int, int, int) {
    return 1;
}

void PortalScreenCast::setMaxFrameSize(int maxSide, int maxShort) {
    m_stream.setMaxFrameSize(maxSide, maxShort);
}

void PortalScreenCast::setMaxFrameRate(int fps) {
    m_maxFps.store(fps);
}

bool PortalScreenCast::admitFrame(qint64) {
    return false;
}

void PortalScreenCast::onPortalResponse(uint, const QVariantMap&) {}

void PortalScreenCast::callCreateSession() {}

void PortalScreenCast::callSelectSources() {}

void PortalScreenCast::callStart() {}

void PortalScreenCast::callOpenPipeWireRemote(quint32) {}

void PortalScreenCast::startPipeWireStream(int, quint32) {}

void PortalScreenCast::teardownPipeWire() {}

void PortalScreenCast::closePortalSession() {}

void PortalScreenCast::bindPortalRequest(const QString&) {}

void PortalScreenCast::clearPortalRequest() {}

}
