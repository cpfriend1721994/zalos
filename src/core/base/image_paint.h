// SPDX-License-Identifier: MIT
#pragma once

#include <QImage>
#include <QPainter>

#include <utility>

namespace Zalos::Core {

template <typename Paint>
void paintOnImage(QImage& image, Paint&& paint) {
    if (image.isNull()) return;
    QImage canvas(image.bits(), image.width(), image.height(), image.bytesPerLine(), image.format());
    canvas.setDevicePixelRatio(image.devicePixelRatio());
    QPainter painter(&canvas);
    std::forward<Paint>(paint)(painter);
}

}
