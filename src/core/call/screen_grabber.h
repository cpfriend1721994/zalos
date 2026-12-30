// SPDX-License-Identifier: MIT
#pragma once

#include <QByteArray>
#include <QImage>
#include <QList>
#include <QObject>
#include <QPair>
#include <QProcessEnvironment>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>

#include <functional>

class QProcess;

namespace Zalos::Core::Call {

class ScreenGrabber : public QObject {
    Q_OBJECT

public:
    using ScreenParts = QList<QPair<QRect, QImage>>;

    explicit ScreenGrabber(QObject* parent = nullptr);
    ~ScreenGrabber() override;

    static QSize screenEncodeSize(const QSize& source, int maxSide, int maxShort);
    static QImage stitchScreenCaptures(const ScreenParts& parts, int maxSide = 0, int maxShort = 0);
    static QString encodePreviewDataUrl(const QImage& image);
    static QString previewOf(const ScreenParts& parts);
    static size_t sampledImageSignature(const QImage& img);
    static QImage decodeGrabOutput(bool ppm, const QByteArray& bytes, const QString& file);

    void setTarget(const QString& target) { m_screenTarget = target; }
    QString target() const { return m_screenTarget; }

    ScreenParts grabScreens() const;
    void resetTools();
    void stop();
    bool exhausted() const;
    const QImage& lastCapturedDesktop() const { return m_lastCapturedDesktop; }

    void startWaylandGrab(std::function<void(std::function<void()>)> runOffThread,
                          std::function<bool()> isCurrentRun);

private:
    QString m_screenTarget;
    QProcess* m_grabProcess{nullptr};
    QString m_grabTempFile;
    QProcessEnvironment m_grabEnv;
    bool m_grabEnvReady{false};
    QStringList m_grabTools;
    int m_grabToolIndex{0};
    int m_grabFailures{0};
    bool m_grabToolsInitialized{false};
    bool m_grabDecoding{false};
    QImage m_lastCapturedDesktop;
};

}
