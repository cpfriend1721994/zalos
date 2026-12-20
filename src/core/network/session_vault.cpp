#include "session_vault.h"

#include "zalo_crypto.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDBusVariant>
#include <QFile>
#include <QFileDevice>
#include <QList>
#include <QMap>
#include <QMutex>
#include <QMutexLocker>
#include <QSaveFile>
#include <QVariant>
#include <QVariantMap>

#include <openssl/rand.h>
#include <unistd.h>

namespace Zalos::Core::Network::SessionVault {

namespace Detail {

struct SecretValue {
    QDBusObjectPath session;
    QByteArray parameters;
    QByteArray value;
    QString contentType;
};

QDBusArgument& operator<<(QDBusArgument& arg, const SecretValue& secret) {
    arg.beginStructure();
    arg << secret.session << secret.parameters << secret.value << secret.contentType;
    arg.endStructure();
    return arg;
}

const QDBusArgument& operator>>(const QDBusArgument& arg, SecretValue& secret) {
    arg.beginStructure();
    arg >> secret.session >> secret.parameters >> secret.value >> secret.contentType;
    arg.endStructure();
    return arg;
}

}

}

Q_DECLARE_METATYPE(Zalos::Core::Network::SessionVault::Detail::SecretValue)

namespace Zalos::Core::Network::SessionVault {

namespace {

using Detail::SecretValue;

constexpr int kDbusTimeoutMs = 1500;
constexpr int kKeySize = 32;
constexpr int kIvSize = 12;
constexpr int kTagSize = 16;

const QString kServiceName = QStringLiteral("org.freedesktop.secrets");
const QString kServicePath = QStringLiteral("/org/freedesktop/secrets");
const QString kServiceIface = QStringLiteral("org.freedesktop.Secret.Service");
const QString kCollectionIface = QStringLiteral("org.freedesktop.Secret.Collection");
const QString kItemIface = QStringLiteral("org.freedesktop.Secret.Item");
const QString kSessionIface = QStringLiteral("org.freedesktop.Secret.Session");
const QString kLabelProperty = QStringLiteral("org.freedesktop.Secret.Item.Label");
const QString kAttributesProperty = QStringLiteral("org.freedesktop.Secret.Item.Attributes");
const QString kRootPath = QStringLiteral("/");

enum class KeyState { Found, Absent, Unavailable };

QByteArray magic() {
    return QByteArrayLiteral("ZLSESS01");
}

QMutex& vaultMutex() {
    static QMutex mutex;
    return mutex;
}

QByteArray& cachedKey() {
    static QByteArray key;
    return key;
}

void setOk(bool* ok, bool value) {
    if (ok) *ok = value;
}

QByteArray randomBytes(int size) {
    QByteArray bytes(size, Qt::Uninitialized);
    if (RAND_bytes(reinterpret_cast<unsigned char*>(bytes.data()), size) != 1) return {};
    return bytes;
}

QMap<QString, QString> keyAttributes() {
    return {{QStringLiteral("application"), QStringLiteral("zalos")},
            {QStringLiteral("purpose"), QStringLiteral("session-key")}};
}

bool serviceRegistered(const QDBusConnection& bus) {
    return bus.isConnected() && bus.interface() && bus.interface()->isServiceRegistered(kServiceName).value();
}

class SecretSession {
public:
    explicit SecretSession(const QDBusConnection& bus)
        : m_bus(bus) {
        QDBusInterface service(kServiceName, kServicePath, kServiceIface, m_bus);
        service.setTimeout(kDbusTimeoutMs);
        const QDBusMessage opened = service.call(QStringLiteral("OpenSession"), QStringLiteral("plain"),
                                                 QVariant::fromValue(QDBusVariant(QString())));
        if (opened.type() != QDBusMessage::ReplyMessage || opened.arguments().size() < 2) return;
        m_path = qdbus_cast<QDBusObjectPath>(opened.arguments().at(1));
        m_valid = !m_path.path().isEmpty() && m_path.path() != kRootPath;
    }

    ~SecretSession() {
        if (!m_valid) return;
        QDBusInterface(kServiceName, m_path.path(), kSessionIface, m_bus).call(QDBus::NoBlock, QStringLiteral("Close"));
    }

    SecretSession(const SecretSession&) = delete;
    SecretSession& operator=(const SecretSession&) = delete;

    bool isValid() const { return m_valid; }
    const QDBusObjectPath& path() const { return m_path; }

private:
    QDBusConnection m_bus;
    QDBusObjectPath m_path;
    bool m_valid{false};
};

QByteArray readSecret(const QDBusConnection& bus, const QDBusObjectPath& item, const QDBusObjectPath& session) {
    QDBusInterface entry(kServiceName, item.path(), kItemIface, bus);
    entry.setTimeout(kDbusTimeoutMs);
    const QDBusMessage reply = entry.call(QStringLiteral("GetSecret"), QVariant::fromValue(session));
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) return {};
    return qdbus_cast<SecretValue>(reply.arguments().at(0)).value;
}

KeyState lookupKey(const QDBusConnection& bus, QByteArray* key) {
    if (!serviceRegistered(bus)) return KeyState::Unavailable;
    const SecretSession session(bus);
    if (!session.isValid()) return KeyState::Unavailable;
    QDBusInterface service(kServiceName, kServicePath, kServiceIface, bus);
    service.setTimeout(kDbusTimeoutMs);
    const QDBusMessage found = service.call(QStringLiteral("SearchItems"), QVariant::fromValue(keyAttributes()));
    if (found.type() != QDBusMessage::ReplyMessage || found.arguments().size() < 2) return KeyState::Unavailable;
    const auto unlocked = qdbus_cast<QList<QDBusObjectPath>>(found.arguments().at(0));
    const auto locked = qdbus_cast<QList<QDBusObjectPath>>(found.arguments().at(1));
    if (unlocked.isEmpty()) return locked.isEmpty() ? KeyState::Absent : KeyState::Unavailable;
    for (const QDBusObjectPath& item : unlocked) {
        const QByteArray secret = readSecret(bus, item, session.path());
        if (secret.size() == kKeySize) {
            *key = secret;
            return KeyState::Found;
        }
    }
    return KeyState::Unavailable;
}

bool createKeyItem(const QDBusConnection& bus, const QByteArray& key) {
    if (!serviceRegistered(bus)) return false;
    const SecretSession session(bus);
    if (!session.isValid()) return false;
    QDBusInterface service(kServiceName, kServicePath, kServiceIface, bus);
    service.setTimeout(kDbusTimeoutMs);
    const QDBusMessage alias = service.call(QStringLiteral("ReadAlias"), QStringLiteral("default"));
    if (alias.type() != QDBusMessage::ReplyMessage || alias.arguments().isEmpty()) return false;
    const QDBusObjectPath collection = qdbus_cast<QDBusObjectPath>(alias.arguments().at(0));
    if (collection.path().isEmpty() || collection.path() == kRootPath) return false;
    QDBusInterface store(kServiceName, collection.path(), kCollectionIface, bus);
    store.setTimeout(kDbusTimeoutMs);
    const QVariantMap properties{{kLabelProperty, QStringLiteral("Zalos session key")},
                                 {kAttributesProperty, QVariant::fromValue(keyAttributes())}};
    const SecretValue secret{session.path(), QByteArray(), key, QStringLiteral("application/octet-stream")};
    const QDBusMessage created = store.call(QStringLiteral("CreateItem"), QVariant::fromValue(properties),
                                            QVariant::fromValue(secret), false);
    if (created.type() != QDBusMessage::ReplyMessage || created.arguments().size() < 2) return false;
    const QDBusObjectPath item = qdbus_cast<QDBusObjectPath>(created.arguments().at(0));
    const QDBusObjectPath prompt = qdbus_cast<QDBusObjectPath>(created.arguments().at(1));
    return item.path() != kRootPath && prompt.path() == kRootPath;
}

QByteArray keyFor(bool create) {
    QByteArray& cached = cachedKey();
    if (!cached.isEmpty()) return cached;
    const QDBusConnection bus = QDBusConnection::sessionBus();
    qDBusRegisterMetaType<QMap<QString, QString>>();
    qDBusRegisterMetaType<SecretValue>();
    QByteArray found;
    const KeyState state = lookupKey(bus, &found);
    if (state == KeyState::Found) {
        cached = found;
        return cached;
    }
    if (state == KeyState::Absent && create) {
        const QByteArray fresh = randomBytes(kKeySize);
        if (!fresh.isEmpty() && createKeyItem(bus, fresh)) {
            cached = fresh;
            return cached;
        }
    }
    return {};
}

QByteArray seal(const QByteArray& key, const QByteArray& plain) {
    const QByteArray iv = randomBytes(kIvSize);
    if (iv.isEmpty()) return {};
    bool encrypted = false;
    const QByteArray cipher = ZaloCrypto::aesGcmEncrypt(key, iv, magic(), plain, &encrypted);
    if (!encrypted) return {};
    return magic() + iv + cipher;
}

bool writeAtomic(const QString& path, const QByteArray& bytes) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    if (file.write(bytes) != bytes.size()) return false;
    if (!file.flush() || ::fsync(file.handle()) != 0) return false;
    return file.commit();
}

}

Protection protectionOf(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return Protection::PlainWithNotice;
    return file.read(magic().size()) == magic() ? Protection::Protected : Protection::PlainWithNotice;
}

QByteArray readFile(const QString& path, bool* ok) {
    QMutexLocker lock(&vaultMutex());
    setOk(ok, false);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    const QByteArray raw = file.readAll();
    file.close();
    if (raw.isEmpty()) return {};

    if (raw.startsWith(magic())) {
        const QByteArray key = keyFor(false);
        const qsizetype headerSize = magic().size() + kIvSize;
        if (key.isEmpty() || raw.size() < headerSize + kTagSize) return {};
        bool decrypted = false;
        const QByteArray plain = ZaloCrypto::aesGcmDecrypt(key, raw.mid(magic().size(), kIvSize), magic(),
                                                           raw.mid(headerSize), &decrypted);
        setOk(ok, decrypted);
        return plain;
    }

    const QByteArray key = keyFor(true);
    if (!key.isEmpty()) {
        const QByteArray sealed = seal(key, raw);
        if (!sealed.isEmpty()) writeAtomic(path, sealed);
    }
    setOk(ok, true);
    return raw;
}

bool writeFile(const QString& path, const QByteArray& plain) {
    QMutexLocker lock(&vaultMutex());
    const QByteArray key = keyFor(true);
    if (key.isEmpty()) return writeAtomic(path, plain);
    const QByteArray sealed = seal(key, plain);
    return !sealed.isEmpty() && writeAtomic(path, sealed);
}

}
