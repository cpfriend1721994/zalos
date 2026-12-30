#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

namespace Zalos::Core::Platform {

class BackgroundPortal : public QObject {
    Q_OBJECT

public:
    explicit BackgroundPortal(QObject* parent = nullptr);

    enum class Result { Failed, Refused, Granted };

    static bool inFlatpak();
    void send(bool autostart, const QString& reason);
    void cancel();

    static void setInFlatpakForTesting(int mode) { s_flatpakOverride = mode; }

signals:
    void finished(Zalos::Core::Platform::BackgroundPortal::Result result, bool autostart);

private slots:
    void onResponse(uint response, const QVariantMap& results);

private:
    void clearRequest();

    static inline int s_flatpakOverride{-1};
    QString m_requestPath;
};

}
