#pragma once

#include <QList>
#include <QQuickImageProvider>
#include <QImage>
#include <QString>

namespace Zalos::Core::Platform {

class QrImageProvider : public QQuickImageProvider {
public:
    enum class Style { Plain, ZaloEyes, ZaloBrand };

    QrImageProvider();
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

    static QString publish(int dim, const QList<bool>& modules, Style style);
    static QString publishImage(const QImage& image);
    static void clearRegistry();
};

}
