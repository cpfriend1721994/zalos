#pragma once

#include <QObject>
#include <QString>

namespace Zalos::Core::Views {

class FileStateView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString url READ url CONSTANT FINAL)
    Q_PROPERTY(bool downloading READ downloading NOTIFY changed FINAL)
    Q_PROPERTY(double progress READ progress NOTIFY changed FINAL)
    Q_PROPERTY(QString path READ path NOTIFY changed FINAL)
    Q_PROPERTY(bool hasLocalPath READ hasLocalPath NOTIFY changed FINAL)
    Q_PROPERTY(qint64 size READ size NOTIFY changed FINAL)

public:
    FileStateView(const QString& url, const QString& indexKey, QObject* parent = nullptr);
    QString url() const { return m_url; }
    QString indexKey() const { return m_indexKey; }
    bool downloading() const { return m_downloading; }
    double progress() const { return m_progress; }
    QString path() const { return m_path; }
    bool hasLocalPath() const { return !m_path.isEmpty(); }
    qint64 size() const { return m_size; }
    bool watched() const;
    void apply(bool downloading, double progress, const QString& path, qint64 size);

signals:
    void changed();

private:
    QString m_url;
    QString m_indexKey;
    bool m_downloading{false};
    double m_progress{0.0};
    QString m_path;
    qint64 m_size{0};
};

}
