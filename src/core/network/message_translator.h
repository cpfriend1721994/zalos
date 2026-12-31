#pragma once

#include <QtQml/qqmlregistration.h>

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <functional>
#include <optional>

#include "base/bounded_hash.h"

class QNetworkAccessManager;
class QNetworkReply;

namespace Zalos::Core::Network {

class MessageTranslator : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString mode READ mode NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString targetLanguage READ targetLanguage WRITE setTargetLanguage NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString choice READ choice WRITE setChoice NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QStringList targetLanguages READ targetLanguages CONSTANT FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)

public:
    using SaveFn = std::function<void(const QString& key, const QString& value)>;

    struct Translation {
        QString text;
        QString source;
    };

    static constexpr int kMaxChars = 10000;

    explicit MessageTranslator(SaveFn save, QObject* parent = nullptr);

    QString mode() const { return m_mode; }
    bool enabled() const { return m_mode != QLatin1String("off"); }
    void setEnabled(bool enabled);
    QString targetLanguage() const { return m_target; }
    void setTargetLanguage(const QString& language);
    QString choice() const { return enabled() ? m_target : QStringLiteral("off"); }
    void setChoice(const QString& choice);
    static QStringList targetLanguages();
    int revision() const { return m_revision; }

    void restore(const QString& mode, const QString& target);
    void reset();

    Q_INVOKABLE void acceptConsent();
    Q_INVOKABLE void translate(const QString& msgId, const QString& text);
    Q_INVOKABLE void hide(const QString& msgId);
    Q_INVOKABLE QString stateOf(const QString& msgId) const;
    Q_INVOKABLE QString textOf(const QString& msgId) const;
    Q_INVOKABLE QString sourceOf(const QString& msgId) const;
    Q_INVOKABLE QString languageName(const QString& code, bool english) const;
    Q_INVOKABLE QString webUrl(const QString& text) const;
    Q_INVOKABLE QString noteText(const QString& state, const QString& sourceName, const QString& targetName, bool english) const;

    static std::optional<Translation> parsePrimary(const QByteArray& body);
    static std::optional<Translation> parseFallback(const QByteArray& body);
    static int leftoverEnglish(const QString& source, const QString& translated, const QString& target);

    void setEndpointsForTesting(const QUrl& primary, const QUrl& fallback);

signals:
    void settingsChanged();
    void changed();

public:
    void trimMemory() {
        m_entries.clear();
        touch();
    }

private:
    enum class Endpoint { Primary, Fallback };

    struct Entry {
        QString state;
        QString text;
        QString source;
        quint64 token = 0;
    };

    void request(const QString& msgId, quint64 token, const QString& text, Endpoint endpoint,
                 const std::optional<Translation>& draft = std::nullopt);
    void handleReply(QNetworkReply* reply, const QString& msgId, quint64 token, const QString& text, Endpoint endpoint,
                     const std::optional<Translation>& draft);
    void finish(const QString& msgId, quint64 token, const Entry& result);
    void setMode(const QString& mode);
    void touch();

    SaveFn m_save;
    QString m_mode{QStringLiteral("ask")};
    QString m_target{QStringLiteral("vi")};
    BoundedHash<QString, Entry> m_entries;
    QNetworkAccessManager* m_network = nullptr;
    QUrl m_primaryUrl;
    QUrl m_fallbackUrl;
    quint64 m_nextToken = 0;
    Endpoint m_preferred = Endpoint::Primary;
    int m_revision = 0;
};

}
