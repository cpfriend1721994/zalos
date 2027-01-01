#pragma once

#include <QQuickImageProvider>

namespace Zalos::Core::Platform {

class IconImageProvider : public QQuickImageProvider {
public:
    IconImageProvider();
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

    static QImage render(const QString& id, const QSize& requestedSize);
    static QImage renderIcon(const QString& name, const QColor& color, bool filled, const QSize& size);
    static QImage renderDot(const QColor& ring, const QColor& fill, int innerPermille, const QSize& size);
    static QByteArray svgFor(bool filled, const QColor& color, const QString& pathData);
    static void clearCaches();
    static int cachedKiB();
};

}
