#pragma once

#include <QList>
#include <QQuickImageProvider>
#include <QImage>
#include <QString>

namespace Zalos::Core::Platform {

class QrImageProvider : public QQuickImageProvider {
public:
    enum class Style { Plain, ZaloEyes, ZaloBrand };
    enum class BadgeShape { Pill, Circle };

    QrImageProvider();
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

    static QString publish(int dim, const QList<bool>& modules, Style style, const QImage& badge = {},
                           BadgeShape badgeShape = BadgeShape::Pill);
    static QString publishImage(const QImage& image, const QImage& badge = {},
                                BadgeShape badgeShape = BadgeShape::Circle);
    static QImage initialsAvatar(const QString& name, const QColor& fill, int diameter = 256);
    static void clearRegistry();
};

}
