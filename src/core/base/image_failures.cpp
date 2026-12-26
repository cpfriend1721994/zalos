#include "image_failures.h"

#include <QMutex>
#include <QMutexLocker>
#include <QSet>
#include <QUrl>

namespace Zalos::Core {

namespace {

constexpr int kMaxTooLarge = 256;
constexpr int kMaxTransient = 512;

QMutex s_mutex;
QSet<QString> s_tooLarge;
QSet<QString> s_transient;

}

namespace ImageFailures {

bool isTooLarge(const QString& url) {
    if (url.isEmpty()) return false;
    QMutexLocker locker(&s_mutex);
    return s_tooLarge.contains(url);
}

void markTooLarge(const QString& url) {
    if (url.isEmpty()) return;
    QMutexLocker locker(&s_mutex);
    if (s_tooLarge.size() >= kMaxTooLarge) s_tooLarge.clear();
    s_tooLarge.insert(url);
}

bool isTransient(const QString& url) {
    if (url.isEmpty()) return false;
    const QString key = QUrl(url).toString();
    QMutexLocker locker(&s_mutex);
    return s_transient.contains(key);
}

void markTransient(const QString& url, bool transient) {
    if (url.isEmpty()) return;
    const QString key = QUrl(url).toString();
    QMutexLocker locker(&s_mutex);
    if (!transient) {
        s_transient.remove(key);
        return;
    }
    if (s_transient.size() >= kMaxTransient) s_transient.clear();
    s_transient.insert(key);
}

void clear() {
    QMutexLocker locker(&s_mutex);
    s_tooLarge.clear();
    s_transient.clear();
}

}

ImageRetry* ImageRetry::instance() {
    static ImageRetry retry;
    return &retry;
}

}
