#pragma once

#include <QObject>
#include <QString>

namespace Zalos::Core {

namespace ImageFailures {

bool isTooLarge(const QString& url);
void markTooLarge(const QString& url);
bool isTransient(const QString& url);
void markTransient(const QString& url, bool transient);
void clear();

}

class ImageRetry : public QObject {
    Q_OBJECT

public:
    static ImageRetry* instance();

signals:
    void requested();

private:
    ImageRetry() = default;
};

}
