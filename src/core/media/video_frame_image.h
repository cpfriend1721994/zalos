#pragma once

#include <QImage>
#include <QVideoFrame>

namespace Zalos::Core::Media {

bool canConvertVideoFrame(const QVideoFrame& frame);
QImage convertVideoFrame(QVideoFrame frame);

}
