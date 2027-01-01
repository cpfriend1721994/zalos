#include "platform/theme_manager.h"
#include "platform/theme_manager_p.h"
#include "platform/theme_system_p.h"
#include "base/app_settings.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDBusArgument>
#include <QPointer>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QRegularExpression>
#include <algorithm>
#include <functional>

namespace Zalos::Core::Platform {

namespace ThemeDetail {

bool isKdeSession() {
    static const bool kde = []() {
        const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
        return desktop.contains(QLatin1String("kde")) || desktop.contains(QLatin1String("plasma"))
               || !qEnvironmentVariableIsEmpty("KDE_FULL_SESSION");
    }();
    return kde;
}

QVariant plainPortalValue(const QVariant& raw) {
    QVariant v = raw;
    for (int i = 0; i < 4 && v.canConvert<QDBusVariant>(); ++i) v = v.value<QDBusVariant>().variant();
    if (!v.canConvert<QDBusArgument>()) return v;
    const QDBusArgument arg = v.value<QDBusArgument>();
    if (arg.currentType() != QDBusArgument::StructureType) return v;
    double r = -1.0, g = -1.0, b = -1.0;
    arg.beginStructure();
    arg >> r >> g >> b;
    arg.endStructure();
    return QVariantList{r, g, b};
}

}

using ThemeDetail::gtkSettingsIniValue;
using ThemeDetail::isKdeSession;
using ThemeDetail::kdeLookup;
using ThemeDetail::kdeRgb;
using ThemeDetail::kdeValue;
using ThemeDetail::parseKdeGlobals;
using ThemeDetail::pickUiFont;
using ThemeDetail::plainPortalValue;

namespace {

QByteArray readBoundedFile(const QString& path, qint64 maxBytes) {
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.read(maxBytes);
}

QStringList gtkConfigDirs() {
    return {
        QDir::homePath() + QStringLiteral("/.config/gtk-4.0"),
        QDir::homePath() + QStringLiteral("/.config/gtk-3.0")
    };
}

constexpr qint64 kMaxSettingsFileBytes = 64 * 1024;
constexpr qint64 kMaxKdeGlobalsBytes = 256 * 1024;

QString kdeGlobalsPath() {
    return QDir::homePath() + QStringLiteral("/.config/kdeglobals");
}

using PortalReadHandler = std::function<void(ThemeManager*, const QDBusPendingReply<QDBusVariant>&)>;

void readPortalSetting(ThemeManager* owner, const QString& ns, const QString& key, PortalReadHandler onReply) {
    QDBusMessage msg = QDBusMessage::createMethodCall(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.Settings",
        "Read"
    );
    msg << ns << key;

    QDBusPendingCall pending = QDBusConnection::sessionBus().asyncCall(msg, 3000);
    auto* watcher = new QDBusPendingCallWatcher(pending, owner);
    QPointer<ThemeManager> self(owner);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, owner, [self, watcher, onReply]() {
        watcher->deleteLater();
        if (!self) return;
        onReply(self.data(), QDBusPendingReply<QDBusVariant>(*watcher));
    });
}

QString kdeFontSpec(const QByteArray& content) {
    return kdeValue(content, QStringLiteral("General"), QStringLiteral("font"));
}

QString readGtkIniValue(const QString& key) {
    for (const QString& dir : gtkConfigDirs()) {
        const QByteArray raw = readBoundedFile(dir + QStringLiteral("/settings.ini"), kMaxSettingsFileBytes);
        if (raw.isEmpty()) continue;
        const QString val = gtkSettingsIniValue(raw, key);
        if (!val.isEmpty()) return val;
    }
    return {};
}

bool isSwitchedOff(const QString& value) {
    return value == QLatin1String("0") || value.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0;
}

bool gtkAnimationsOff() {
    return isSwitchedOff(readGtkIniValue(QStringLiteral("gtk-enable-animations")));
}

}

const QByteArray& ThemeManager::kdeGlobals() {
    if (!m_kdeGlobalsLoaded) {
        m_kdeGlobals = readBoundedFile(kdeGlobalsPath(), kMaxKdeGlobalsBytes);
        m_kdeGlobalsLoaded = true;
    }
    return m_kdeGlobals;
}

void ThemeManager::initSystemThemeDetection() {
    detectGnomeOrPortalTheme();
    detectKdeTheme();
    detectSystemAccentColor();

    QTimer::singleShot(0, this, [this]() {
        QDBusConnection::sessionBus().connect(
            "org.freedesktop.portal.Desktop",
            "/org/freedesktop/portal/desktop",
            "org.freedesktop.portal.Settings",
            "SettingChanged",
            this,
            SLOT(onPortalSettingChanged(QString, QString, QDBusVariant))
        );
    });

    watchKdeGlobals();
    if (m_isGtkEnv && !isKdeSession()) watchGtkConfigs();
}

void ThemeManager::watchKdeGlobals() {
    const QString path = kdeGlobalsPath();
    const QString dir = QFileInfo(path).absolutePath();
    if (!QFile::exists(path) && !QDir(dir).exists()) return;
    if (!m_kdeWatcher) {
        m_kdeWatcher = new QFileSystemWatcher(this);
        m_kdeDebounce.setSingleShot(true);
        m_kdeDebounce.setInterval(150);
        connect(&m_kdeDebounce, &QTimer::timeout, this, [this]() {
            m_kdeGlobalsLoaded = false;
            const QString file = kdeGlobalsPath();
            if (QFile::exists(file) && !m_kdeWatcher->files().contains(file)) m_kdeWatcher->addPath(file);
            detectKdeTheme();
            detectSystemAccentColor();
            detectSystemFont();
            detectReducedMotion();
        });
        connect(m_kdeWatcher, &QFileSystemWatcher::fileChanged, &m_kdeDebounce, qOverload<>(&QTimer::start));
        connect(m_kdeWatcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString&) {
            const QString file = kdeGlobalsPath();
            if (QFile::exists(file) && !m_kdeWatcher->files().contains(file)) m_kdeDebounce.start();
        });
    }
    if (QFile::exists(path)) m_kdeWatcher->addPath(path);
    if (QDir(dir).exists()) m_kdeWatcher->addPath(dir);
}

void ThemeManager::detectSystemAccentColor() {
    if (!m_systemAccentColor.isValid()) {
        applySystemAccentColor(QColor());
    }

    readPortalSetting(this, QStringLiteral("org.freedesktop.appearance"), QStringLiteral("accent-color"),
        [](ThemeManager* self, const QDBusPendingReply<QDBusVariant>& reply) {
            QColor detectedAccent;
            if (reply.isValid()) {
                detectedAccent = portalAccentFromVariant(reply.value().variant());
            }
            if (detectedAccent.isValid()) {
                AppSettings::setValue("appearance/cachedAccentColor", detectedAccent.name());
                self->applySystemAccentColor(detectedAccent);
            } else {
                self->applySystemAccentColor(QColor());
            }
        });
}

void ThemeManager::detectKdeTheme() {
    const QByteArray raw = kdeGlobals();
    if (raw.isEmpty()) return;
    const QHash<QString, QString> parsed = parseKdeGlobals(raw);
    bool known = false;
    const bool dark = kdeDarkFromGlobals(raw, &known);
    const QColor winBg = kdeRgb(kdeLookup(parsed, QStringLiteral("Colors:Window"), QStringLiteral("BackgroundNormal")));
    const QColor winFg = kdeRgb(kdeLookup(parsed, QStringLiteral("Colors:Window"), QStringLiteral("ForegroundNormal")));
    const QColor viewBg = kdeRgb(kdeLookup(parsed, QStringLiteral("Colors:View"), QStringLiteral("BackgroundNormal")));
    const QColor viewAlt = kdeRgb(kdeLookup(parsed, QStringLiteral("Colors:View"), QStringLiteral("BackgroundAlternate")));
    const QColor viewMuted = kdeRgb(kdeLookup(parsed, QStringLiteral("Colors:View"), QStringLiteral("ForegroundInactive")));
    const QColor btnBg = kdeRgb(kdeLookup(parsed, QStringLiteral("Colors:Button"), QStringLiteral("BackgroundNormal")));
    const QColor btnFg = kdeRgb(kdeLookup(parsed, QStringLiteral("Colors:Button"), QStringLiteral("ForegroundNormal")));
    const QColor btnMuted = kdeRgb(kdeLookup(parsed, QStringLiteral("Colors:Button"), QStringLiteral("ForegroundInactive")));
    if (winBg.isValid()) m_systemPalette.setColor(QPalette::Window, winBg);
    if (winFg.isValid()) m_systemPalette.setColor(QPalette::WindowText, winFg);
    if (viewBg.isValid()) m_systemPalette.setColor(QPalette::Base, viewBg);
    if (viewAlt.isValid()) m_systemPalette.setColor(QPalette::AlternateBase, viewAlt);
    if (viewMuted.isValid()) m_systemPalette.setColor(QPalette::PlaceholderText, viewMuted);
    if (btnBg.isValid()) m_systemPalette.setColor(QPalette::Button, btnBg);
    if (btnFg.isValid()) m_systemPalette.setColor(QPalette::ButtonText, btnFg);
    if (btnMuted.isValid()) m_systemPalette.setColor(QPalette::Disabled, QPalette::ButtonText, btnMuted);
    if (winBg.isValid() || winFg.isValid() || viewBg.isValid() || viewAlt.isValid() || viewMuted.isValid()
        || btnBg.isValid() || btnFg.isValid() || btnMuted.isValid()) {
        m_hasExplicitSystemPalette = true;
    }
    if (known) {
        m_systemIsDark = dark;
        AppSettings::setValue("appearance/cachedSystemDark", m_systemIsDark);
    }
    if (m_themeMode == SystemTheme) applyTheme(known ? m_systemIsDark : m_isDarkMode);
    refreshSystemPreview();
}

bool ThemeManager::fallbackLocalDarkMode() {
    const QString gtkTheme = qEnvironmentVariable("GTK_THEME");
    if (!gtkTheme.isEmpty()) {
        applyPortalDarkMode(gtkTheme.contains("dark", Qt::CaseInsensitive));
        return true;
    }
    const QStringList gtkFiles{
        QDir::homePath() + QStringLiteral("/.config/gtk-4.0/settings.ini"),
        QDir::homePath() + QStringLiteral("/.config/gtk-3.0/settings.ini")
    };
    for (const QString& path : gtkFiles) {
        const QByteArray content = readBoundedFile(path, kMaxSettingsFileBytes);
        if (content.isEmpty()) continue;
        bool known = false;
        const bool dark = gtkDarkFromSettingsIni(content, &known);
        if (known) {
            applyPortalDarkMode(dark);
            return true;
        }
    }
    bool known = false;
    const bool dark = kdeDarkFromGlobals(kdeGlobals(), &known);
    if (known) {
        applyPortalDarkMode(dark);
        return true;
    }
    return false;
}

void ThemeManager::detectGnomeOrPortalTheme() {
    readPortalSetting(this, QStringLiteral("org.freedesktop.appearance"), QStringLiteral("color-scheme"),
        [](ThemeManager* self, const QDBusPendingReply<QDBusVariant>& reply) {
            const bool portalReplied = reply.isValid();
            if (portalReplied) {
                bool known = false;
                const bool dark = portalColorSchemeFromVariant(reply.value().variant(), &known);
                if (known) {
                    self->applyPortalDarkMode(dark);
                    return;
                }
            }

            readPortalSetting(self, QStringLiteral("org.gnome.desktop.interface"), QStringLiteral("color-scheme"),
                [portalReplied](ThemeManager* s, const QDBusPendingReply<QDBusVariant>& gnomeReply) {
                    if (gnomeReply.isValid()) {
                        bool known = false;
                        const bool dark = portalColorSchemeFromVariant(gnomeReply.value().variant(), &known);
                        if (known) {
                            s->applyPortalDarkMode(dark);
                            return;
                        }
                    }
                    if (!s->fallbackLocalDarkMode() && portalReplied) {
                        s->applyPortalDarkMode(false);
                    }
                });
        });
}

void ThemeManager::watchGtkConfigs() {
    const QStringList dirs = gtkConfigDirs();
    QStringList watchPaths;
    for (const QString& dir : dirs) {
        if (QDir(dir).exists()) watchPaths << dir;
        for (const QString& name : {QStringLiteral("/settings.ini")}) {
            const QString filePath = dir + name;
            if (QFile::exists(filePath)) watchPaths << filePath;
        }
    }
    if (watchPaths.isEmpty()) return;
    if (!m_gtkWatcher) {
        m_gtkWatcher = new QFileSystemWatcher(this);
        m_gtkDebounce.setSingleShot(true);
        m_gtkDebounce.setInterval(150);
        connect(&m_gtkDebounce, &QTimer::timeout, this, [this]() {
            for (const QString& dir : gtkConfigDirs()) {
                for (const QString& name : {QStringLiteral("/settings.ini")}) {
                    const QString filePath = dir + name;
                    if (QFile::exists(filePath) && !m_gtkWatcher->files().contains(filePath)) {
                        m_gtkWatcher->addPath(filePath);
                    }
                }
            }
            detectGnomeOrPortalTheme();
            detectSystemAccentColor();
            detectSystemFont();
            detectWindowButtonLayout();
            detectReducedMotion();
        });
        connect(m_gtkWatcher, &QFileSystemWatcher::fileChanged, &m_gtkDebounce, qOverload<>(&QTimer::start));
        connect(m_gtkWatcher, &QFileSystemWatcher::directoryChanged, &m_gtkDebounce, qOverload<>(&QTimer::start));
    }
    m_gtkWatcher->addPaths(watchPaths);
}

void ThemeManager::detectWindowButtonLayout() {
    if (isKdeSession()) return;
    readPortalSetting(this, QStringLiteral("org.gnome.desktop.wm.preferences"), QStringLiteral("button-layout"),
        [](ThemeManager* self, const QDBusPendingReply<QDBusVariant>& reply) {
            QString spec;
            if (reply.isValid()) {
                spec = plainPortalValue(reply.value().variant()).toString().trimmed();
            }
            if (spec.isEmpty()) {
                spec = readGtkIniValue(QStringLiteral("gtk-decoration-layout"));
            }
            if (!spec.isEmpty()) {
                self->applyWindowButtonLayout(spec, true);
            } else {
                AppSettings::removeKey(QStringLiteral("appearance/cachedButtonLayout"));
                self->applyWindowButtonLayout(QString(), false);
            }
        });
}

void ThemeManager::detectReducedMotion() {
    if (isKdeSession()) {
        bool known = false;
        const double factor = kdeValue(kdeGlobals(), QStringLiteral("KDE"), QStringLiteral("AnimationDurationFactor")).toDouble(&known);
        applyReducedMotion(known && factor <= 0.0);
        return;
    }
    if (!QDBusConnection::sessionBus().isConnected()) {
        applyReducedMotion(gtkAnimationsOff());
        return;
    }
    readPortalSetting(this, QStringLiteral("org.freedesktop.appearance"), QStringLiteral("reduced-motion"),
        [](ThemeManager* self, const QDBusPendingReply<QDBusVariant>& reply) {
            if (reply.isValid() && plainPortalValue(reply.value().variant()).toUInt() == 1) {
                self->applyReducedMotion(true);
                return;
            }
            readPortalSetting(self, QStringLiteral("org.gnome.desktop.interface"), QStringLiteral("enable-animations"),
                [](ThemeManager* s, const QDBusPendingReply<QDBusVariant>& gnomeReply) {
                    s->applyReducedMotion(gnomeReply.isValid() ? isSwitchedOff(plainPortalValue(gnomeReply.value().variant()).toString())
                                                               : gtkAnimationsOff());
                });
        });
}

void ThemeManager::detectSystemFont() {
    const QString kdeSpec = kdeFontSpec(kdeGlobals());
    if (isKdeSession()) {
        applyDetectedFont(pickUiFont({kdeSpec}));
        return;
    }
    const QString gtkSpec = readGtkIniValue(QStringLiteral("gtk-font-name"));
    if (m_desktopFontFamily.isEmpty() || !isUsableUiFamily(m_desktopFontFamily)) {
        applyDetectedFont(pickUiFont({gtkSpec, kdeSpec}));
    }

    readPortalSetting(this, QStringLiteral("org.gnome.desktop.interface"), QStringLiteral("font-name"),
        [gtkSpec, kdeSpec](ThemeManager* self, const QDBusPendingReply<QDBusVariant>& reply) {
            QString portalSpec;
            if (reply.isValid()) portalSpec = plainPortalValue(reply.value().variant()).toString();
            self->applyDetectedFont(pickUiFont({portalSpec, gtkSpec, kdeSpec}));
        });
}

void ThemeManager::onPortalSettingChanged(const QString& ns, const QString& key) {
    onPortalSettingChanged(ns, key, QDBusVariant());
}

void ThemeManager::onPortalSettingChanged(const QString& ns, const QString& key, const QDBusVariant& value) {
    const QVariant raw = value.variant();
    const bool appearance = ns == QLatin1String("org.freedesktop.appearance");
    const bool gnomeInterface = ns == QLatin1String("org.gnome.desktop.interface");
    if ((appearance || gnomeInterface) && key == QLatin1String("color-scheme")) {
        if (raw.isValid()) {
            bool known = false;
            const bool dark = portalColorSchemeFromVariant(raw, &known);
            if (known) {
                applyPortalDarkMode(dark);
                return;
            }
        }
        detectGnomeOrPortalTheme();
    } else if (appearance && key == QLatin1String("accent-color")) {
        if (raw.isValid()) {
            const QColor detectedAccent = portalAccentFromVariant(raw);
            if (detectedAccent.isValid()) {
                AppSettings::setValue("appearance/cachedAccentColor", detectedAccent.name());
                applySystemAccentColor(detectedAccent);
                return;
            }
        }
        detectSystemAccentColor();
    } else if (appearance && key == QLatin1String("reduced-motion")) {
        if (plainPortalValue(raw).toUInt() == 1) applyReducedMotion(true);
        else detectReducedMotion();
    } else if (gnomeInterface && key == QLatin1String("enable-animations")) {
        detectReducedMotion();
    } else if (gnomeInterface && key == QLatin1String("accent-color")) {
        detectSystemAccentColor();
    } else if (gnomeInterface && key == QLatin1String("gtk-theme")) {
        detectGnomeOrPortalTheme();
    } else if (gnomeInterface && key == QLatin1String("font-name")) {
        if (raw.isValid() && !isKdeSession()) {
            const QString spec = plainPortalValue(raw).toString();
            applyDetectedFont(pickUiFont({spec, readGtkIniValue(QStringLiteral("gtk-font-name"))}));
            return;
        }
        detectSystemFont();
    } else if (ns == QLatin1String("org.gnome.desktop.wm.preferences") && key == QLatin1String("button-layout")) {
        if (raw.isValid()) {
            const QString spec = plainPortalValue(raw).toString().trimmed();
            if (!spec.isEmpty()) {
                applyWindowButtonLayout(spec, true);
                return;
            }
        }
        detectWindowButtonLayout();
    }
}

}
