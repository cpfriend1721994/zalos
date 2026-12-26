#include "views/file_state_views.h"

#include <QMetaMethod>

namespace Zalos::Core::Views {

FileStateView::FileStateView(const QString& url, const QString& indexKey, QObject* parent)
    : QObject(parent), m_url(url), m_indexKey(indexKey) {}

bool FileStateView::watched() const {
    return isSignalConnected(QMetaMethod::fromSignal(&FileStateView::changed));
}

void FileStateView::apply(bool downloading, double progress, const QString& path, qint64 size) {
    if (m_downloading == downloading && m_progress == progress && m_path == path && m_size == size) return;
    m_downloading = downloading;
    m_progress = progress;
    m_path = path;
    m_size = size;
    emit changed();
}

}
