#include "theme_manager.h"
#include "theme_manager_p.h"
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
#include <QSet>
#include <algorithm>
#include <cmath>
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

}

using ThemeDetail::isKdeSession;
using ThemeDetail::pickUiFont;

namespace {

QString stripMatchingQuotes(QString val) {
    val = val.trimmed();
    if (val.size() >= 2) {
        const QChar first = val.front();
        const QChar last = val.back();
        if ((first == QLatin1Char('"') && last == QLatin1Char('"'))
            || (first == QLatin1Char('\'') && last == QLatin1Char('\''))) {
            return val.mid(1, val.size() - 2).trimmed();
        }
    }
    return val;
}

QByteArray readBoundedFile(const QString& path, qint64 maxBytes) {
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.read(maxBytes);
}

QString gtkSettingsIniValue(const QByteArray& content, const QString& targetKey) {
    const QStringList lines = QString::fromUtf8(content).split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char(';'))
            || line.startsWith(QLatin1Char('['))) {
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0) continue;
        if (line.left(eq).trimmed() == targetKey) return stripMatchingQuotes(line.mid(eq + 1));
    }
    return {};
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

QString kdeValue(const QByteArray& content, const QString& group, const QString& key) {
    QString current;
    const QStringList lines = QString::fromUtf8(content).split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            current = line.mid(1, line.size() - 2);
            continue;
        }
        if (current != group) continue;
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0) continue;
        if (line.left(eq).trimmed() == key) return line.mid(eq + 1).trimmed();
    }
    return QString();
}

QColor kdeRgb(const QString& value) {
    const QStringList parts = value.split(QLatin1Char(','));
    if (parts.size() < 3) return QColor();
    bool okR = false, okG = false, okB = false;
    const int r = parts[0].trimmed().toInt(&okR);
    const int g = parts[1].trimmed().toInt(&okG);
    const int b = parts[2].trimmed().toInt(&okB);
    if (!okR || !okG || !okB) return QColor();
    return QColor(r, g, b);
}

QVariant unwrapDbusVariant(QVariant v) {
    for (int i = 0; i < 4 && v.canConvert<QDBusVariant>(); ++i) {
        v = v.value<QDBusVariant>().variant();
    }
    return v;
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

bool ThemeManager::kdeDarkFromGlobals(const QByteArray& content, bool* known) {
    if (known) *known = false;
    const QColor bg = kdeRgb(kdeValue(content, QStringLiteral("Colors:Window"), QStringLiteral("BackgroundNormal")));
    if (bg.isValid()) {
        if (known) *known = true;
        return 0.299 * bg.red() + 0.587 * bg.green() + 0.114 * bg.blue() < 128.0;
    }
    QString scheme = kdeValue(content, QStringLiteral("General"), QStringLiteral("ColorScheme"));
    if (scheme.isEmpty()) scheme = kdeValue(content, QStringLiteral("KDE"), QStringLiteral("LookAndFeelPackage"));
    if (scheme.isEmpty()) return false;
    if (known) *known = true;
    return scheme.contains(QLatin1String("dark"), Qt::CaseInsensitive);
}

QColor ThemeManager::kdeAccentFromGlobals(const QByteArray& content) {
    const QColor accent = kdeRgb(kdeValue(content, QStringLiteral("General"), QStringLiteral("AccentColor")));
    if (accent.isValid()) return accent;
    return kdeRgb(kdeValue(content, QStringLiteral("Colors:Selection"), QStringLiteral("BackgroundNormal")));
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

void ThemeManager::applySystemAccentColor(const QColor& detectedAccent) {
    QColor next = detectedAccent;
    if (!next.isValid()) next = kdeAccentFromGlobals(kdeGlobals());
    if (!next.isValid()) {
        QColor highlight = m_systemPalette.color(QPalette::Highlight);
        if (highlight.isValid() && highlight != Qt::black && highlight != Qt::white) {
            next = highlight;
        }
    }
    if (!next.isValid() || next == m_systemAccentColor) return;
    m_systemAccentColor = next;
    emit systemAccentColorChanged(m_systemAccentColor);
    if (m_themeMode == 2) {
        notifyThemeColorsChanged();
    }
}

bool ThemeManager::gtkDarkFromSettingsIni(const QByteArray& content, bool* known) {
    if (known) *known = false;
    bool hasSetting = false;
    bool preferDark = false;
    bool hasPreferDark = false;
    bool themeDark = false;
    const QStringList lines = QString::fromUtf8(content).split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char(';'))
            || line.startsWith(QLatin1Char('['))) {
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0) continue;
        const QString key = line.left(eq).trimmed();
        const QString val = stripMatchingQuotes(line.mid(eq + 1)).toLower();
        if (key == QLatin1String("gtk-application-prefer-dark-theme")) {
            hasSetting = true;
            hasPreferDark = true;
            preferDark = (val == QLatin1String("1") || val == QLatin1String("true") || val == QLatin1String("yes"));
        } else if (key == QLatin1String("gtk-theme-name")) {
            hasSetting = true;
            themeDark = val.contains(QLatin1String("dark"));
        }
    }
    if (!hasSetting) return false;
    if (known) *known = true;
    return (hasPreferDark && preferDark) || themeDark;
}

bool ThemeManager::portalColorSchemeFromVariant(const QVariant& raw, bool* known) {
    if (known) *known = false;
    const QVariant v = unwrapDbusVariant(raw);
    if (v.typeId() == QMetaType::QString) {
        const QString s = v.toString().trimmed();
        if (s.isEmpty()) return false;
        if (s.contains(QLatin1String("dark"), Qt::CaseInsensitive)) {
            if (known) *known = true;
            return true;
        }
        if (s.compare(QLatin1String("default"), Qt::CaseInsensitive) == 0
            || s.contains(QLatin1String("light"), Qt::CaseInsensitive)) {
            if (known) *known = true;
            return false;
        }
        return false;
    }
    bool ok = false;
    const uint value = v.toUInt(&ok);
    if (!ok) return false;
    if (value == 1) {
        if (known) *known = true;
        return true;
    }
    if (value == 2) {
        if (known) *known = true;
        return false;
    }
    return false;
}

QColor ThemeManager::portalAccentFromVariant(const QVariant& raw) {
    auto colorFromRgb = [](double r, double g, double b) -> QColor {
        if (!std::isfinite(r) || !std::isfinite(g) || !std::isfinite(b)) return QColor();
        if (r < 0.0 || r > 1.0 || g < 0.0 || g > 1.0 || b < 0.0 || b > 1.0) return QColor();
        return QColor::fromRgbF(r, g, b);
    };
    const QVariant v = unwrapDbusVariant(raw);
    if (v.canConvert<QDBusArgument>()) {
        const QDBusArgument arg = v.value<QDBusArgument>();
        if (arg.currentType() != QDBusArgument::StructureType) return QColor();
        double r = -1.0, g = -1.0, b = -1.0;
        arg.beginStructure();
        arg >> r >> g >> b;
        arg.endStructure();
        return colorFromRgb(r, g, b);
    }
    if (v.typeId() == QMetaType::QVariantList) {
        const QVariantList list = v.toList();
        if (list.size() < 3) return QColor();
        bool okR = false, okG = false, okB = false;
        const double r = list.at(0).toDouble(&okR);
        const double g = list.at(1).toDouble(&okG);
        const double b = list.at(2).toDouble(&okB);
        if (!okR || !okG || !okB) return QColor();
        return colorFromRgb(r, g, b);
    }
    return QColor();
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
    bool known = false;
    const bool dark = kdeDarkFromGlobals(raw, &known);
    const QColor winBg = kdeRgb(kdeValue(raw, QStringLiteral("Colors:Window"), QStringLiteral("BackgroundNormal")));
    const QColor winFg = kdeRgb(kdeValue(raw, QStringLiteral("Colors:Window"), QStringLiteral("ForegroundNormal")));
    const QColor viewBg = kdeRgb(kdeValue(raw, QStringLiteral("Colors:View"), QStringLiteral("BackgroundNormal")));
    const QColor viewAlt = kdeRgb(kdeValue(raw, QStringLiteral("Colors:View"), QStringLiteral("BackgroundAlternate")));
    const QColor viewMuted = kdeRgb(kdeValue(raw, QStringLiteral("Colors:View"), QStringLiteral("ForegroundInactive")));
    const QColor btnBg = kdeRgb(kdeValue(raw, QStringLiteral("Colors:Button"), QStringLiteral("BackgroundNormal")));
    const QColor btnFg = kdeRgb(kdeValue(raw, QStringLiteral("Colors:Button"), QStringLiteral("ForegroundNormal")));
    const QColor btnMuted = kdeRgb(kdeValue(raw, QStringLiteral("Colors:Button"), QStringLiteral("ForegroundInactive")));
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
        if (m_themeMode == 2) setDarkMode(m_systemIsDark);
    }
    if (m_themeMode == 2) {
        syncApplicationPalette();
        notifyThemeColorsChanged();
    }
    refreshSystemPreview();
}

void ThemeManager::applyPortalDarkMode(bool dark) {
    m_systemIsDark = dark;
    AppSettings::setValue("appearance/cachedSystemDark", m_systemIsDark);
    if (m_themeMode == 2) setDarkMode(m_systemIsDark);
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

QString ThemeManager::gtkFontFromSettingsIni(const QByteArray& content) {
    return gtkSettingsIniValue(content, QStringLiteral("gtk-font-name"));
}

QString ThemeManager::gtkDecorationLayoutFromSettingsIni(const QByteArray& content) {
    return gtkSettingsIniValue(content, QStringLiteral("gtk-decoration-layout"));
}

ThemeManager::WindowButtonLayout ThemeManager::parseWindowButtonLayout(const QString& spec) {
    WindowButtonLayout def;
    def.right = {QStringLiteral("minimize"), QStringLiteral("maximize"), QStringLiteral("close")};
    const QString trimmed = spec.trimmed().toLower();
    if (trimmed.isEmpty()) return def;

    const int colon = trimmed.indexOf(QLatin1Char(':'));
    const QString leftStr = colon >= 0 ? trimmed.left(colon) : trimmed;
    const QString rightStr = colon >= 0 ? trimmed.mid(colon + 1) : QString();

    QSet<QString> seen;
    auto parseSide = [&seen](const QString& side) -> QStringList {
        QStringList out;
        for (const QString& raw : side.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString tok = raw.trimmed();
            if ((tok == QLatin1String("minimize") || tok == QLatin1String("maximize") || tok == QLatin1String("close"))
                && !seen.contains(tok)) {
                seen.insert(tok);
                out << tok;
            }
        }
        return out;
    };

    WindowButtonLayout parsed;
    parsed.left = parseSide(leftStr);
    parsed.right = parseSide(rightStr);
    if (parsed.left.isEmpty() && parsed.right.isEmpty()) return def;
    return parsed;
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
        });
        connect(m_gtkWatcher, &QFileSystemWatcher::fileChanged, &m_gtkDebounce, qOverload<>(&QTimer::start));
        connect(m_gtkWatcher, &QFileSystemWatcher::directoryChanged, &m_gtkDebounce, qOverload<>(&QTimer::start));
    }
    m_gtkWatcher->addPaths(watchPaths);
}

void ThemeManager::applyWindowButtonLayout(const QString& spec, bool persist) {
    const WindowButtonLayout layout = parseWindowButtonLayout(spec);
    if (persist && !spec.trimmed().isEmpty()) {
        AppSettings::setValue(QStringLiteral("appearance/cachedButtonLayout"), spec.trimmed());
    }
    if (m_titleBarLeftButtons != layout.left || m_titleBarRightButtons != layout.right) {
        m_titleBarLeftButtons = layout.left;
        m_titleBarRightButtons = layout.right;
        emit windowButtonLayoutChanged();
    }
}

void ThemeManager::detectWindowButtonLayout() {
    if (isKdeSession()) return;
    readPortalSetting(this, QStringLiteral("org.gnome.desktop.wm.preferences"), QStringLiteral("button-layout"),
        [](ThemeManager* self, const QDBusPendingReply<QDBusVariant>& reply) {
            QString spec;
            if (reply.isValid()) {
                spec = unwrapDbusVariant(reply.value().variant()).toString().trimmed();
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

void ThemeManager::setWindowButtonLayoutForTesting(const QString& spec) {
    applyWindowButtonLayout(spec, false);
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
            if (reply.isValid()) portalSpec = unwrapDbusVariant(reply.value().variant()).toString();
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
    } else if (gnomeInterface && key == QLatin1String("accent-color")) {
        detectSystemAccentColor();
    } else if (gnomeInterface && key == QLatin1String("gtk-theme")) {
        detectGnomeOrPortalTheme();
    } else if (gnomeInterface && key == QLatin1String("font-name")) {
        if (raw.isValid() && !isKdeSession()) {
            const QString spec = unwrapDbusVariant(raw).toString();
            applyDetectedFont(pickUiFont({spec, readGtkIniValue(QStringLiteral("gtk-font-name"))}));
            return;
        }
        detectSystemFont();
    } else if (ns == QLatin1String("org.gnome.desktop.wm.preferences") && key == QLatin1String("button-layout")) {
        if (raw.isValid()) {
            const QString spec = unwrapDbusVariant(raw).toString().trimmed();
            if (!spec.isEmpty()) {
                applyWindowButtonLayout(spec, true);
                return;
            }
        }
        detectWindowButtonLayout();
    }
}

}
