#include "theme_manager.h"

#include <QJSEngine>
#include <QGuiApplication>
#include <QFont>
#include <QFontDatabase>
#include <QRawFont>
#include <QProcessEnvironment>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDBusArgument>
#include <QPointer>
#include <QPalette>
#include <QSettings>
#include <QFile>
#include <QDir>
#include <QFileSystemWatcher>
#include <QFileInfo>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDebug>
#include <algorithm>
#include <cmath>

namespace Zalos::Core::Platform {

ThemeManager::ThemeManager(QObject* parent)
    : QObject(parent) {
    s_instance = this;
    QObject::connect(this, &QObject::destroyed, [](QObject* gone) {
        if (static_cast<QObject*>(s_instance) == gone) s_instance = nullptr;
    });
    QSettings settings;
    m_themeMode = settings.value("appearance/themeMode", 2).toInt();
    m_configuredScale = normalizeScalePercent(settings.value("appearance/interfaceScale", 100).toInt());
    recomputeUiScale();
    m_systemIsDark = settings.value("appearance/cachedSystemDark", false).toBool();
    m_systemPalette = QGuiApplication::palette();
    if (paletteIsDark(m_systemPalette)) {
        m_systemIsDark = true;
    }
    const QString cachedAccent = settings.value("appearance/cachedAccentColor").toString();
    if (!cachedAccent.isEmpty()) {
        const QColor c(cachedAccent);
        if (c.isValid()) m_systemAccentColor = c;
    }
    settings.remove("appearance/cachedSystemFont");
    const QString cachedFont = installedFamilyName(settings.value("appearance/cachedDesktopFont").toString());
    if (isUsableUiFamily(cachedFont)) {
        setSystemFontFamily(cachedFont);
    }

    initSystemThemeDetection();
    detectSystemFont();

    if (m_themeMode == 0) {
        setDarkMode(false);
    } else if (m_themeMode == 1) {
        setDarkMode(true);
    } else {
        setDarkMode(m_systemIsDark);
    }
    syncApplicationPalette();
}

void ThemeManager::setThemeMode(int mode) {
    m_themeMode = mode;
    QSettings settings;
    settings.setValue("appearance/themeMode", m_themeMode);
    emit themeModeChanged(m_themeMode);

    if (m_themeMode == 0) {
        setDarkMode(false);
    } else if (m_themeMode == 1) {
        setDarkMode(true);
    } else {
        detectGnomeOrPortalTheme();
        detectKdeTheme();
        detectSystemAccentColor();
        setDarkMode(m_systemIsDark);
    }
    syncApplicationPalette();
    emit themeColorsChanged();
}

void ThemeManager::setDarkMode(bool dark) {
    if (m_isDarkMode != dark) {
        m_isDarkMode = dark;
        syncApplicationPalette();
        emit darkModeChanged(m_isDarkMode);
        emit themeColorsChanged();
    }
}

void ThemeManager::setSystemFontFamily(const QString& family) {
    if (m_systemFontFamily != family && !family.isEmpty()) {
        m_systemFontFamily = family;
        applyEmojiFallbackToFamily(m_systemFontFamily);
        QFont font = QGuiApplication::font();
        const QString fallback = fallbackUiFamily();
        QStringList families{m_systemFontFamily};
        if (!fallback.isEmpty() && fallback.compare(m_systemFontFamily, Qt::CaseInsensitive) != 0) families << fallback;
        font.setFamilies(families);
        QGuiApplication::setFont(font);
        emit systemFontFamilyChanged(m_systemFontFamily);
    }
}

namespace {

QString& cachedEmojiFallbackFamily() {
    static QString family;
    return family;
}

QString findBundledFontPath(const QString& fileName) {
    const QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates{
        appDir + QStringLiteral("/../share/zalos/fonts/") + fileName,
        appDir + QStringLiteral("/assets/fonts/") + fileName,
        appDir + QStringLiteral("/../assets/fonts/") + fileName,
    };
    const QString located = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                   QStringLiteral("zalos/fonts/") + fileName);
    if (!located.isEmpty()) candidates << located;
#ifdef ZALOS_SOURCE_DIR
    candidates << QStringLiteral(ZALOS_SOURCE_DIR "/assets/fonts/") + fileName;
#endif
    for (const QString& path : candidates) {
        if (!path.isEmpty() && QFileInfo::exists(path)) return path;
    }
    return {};
}

QString findBundledEmojiFontPath() {
    return findBundledFontPath(QStringLiteral("ZalosEmoji-CBDT.ttf"));
}

}

QString ThemeManager::registerEmojiFallbackFont() {
    QString& family = cachedEmojiFallbackFamily();
    if (family.isEmpty()) {
        const QString path = findBundledEmojiFontPath();
        if (!path.isEmpty()) {
            const int id = QFontDatabase::addApplicationFont(path);
            if (id >= 0) {
                const QStringList families = QFontDatabase::applicationFontFamilies(id);
                if (!families.isEmpty()) family = families.first();
            }
        }
    }
    if (!family.isEmpty()) {
        const QStringList bases{
            QGuiApplication::font().family(),
            QStringLiteral("Sans Serif"),
            QStringLiteral("sans-serif"),
            QStringLiteral("Inter"),
            QStringLiteral("Noto Sans"),
            QStringLiteral("Cantarell"),
            QStringLiteral("Ubuntu"),
            QStringLiteral("Liberation Sans"),
            QStringLiteral("DejaVu Sans"),
        };
        for (const QString& base : bases) {
            applyEmojiFallbackToFamily(base);
        }
    }
    return family;
}

QString ThemeManager::installedFamilyName(const QString& family) {
    const QString wanted = family.trimmed();
    if (wanted.isEmpty()) return {};
    for (const QString& entry : QFontDatabase::families()) {
        QString name = entry;
        const int bracket = name.indexOf(QLatin1String(" ["));
        if (bracket > 0) name.truncate(bracket);
        if (name.compare(wanted, Qt::CaseInsensitive) == 0) return name;
    }
    return {};
}

bool ThemeManager::isEmojiOrSymbolFamily(const QString& family) {
    const QString f = family.trimmed();
    if (f.isEmpty()) return false;
    if (f.contains(QLatin1String("emoji"), Qt::CaseInsensitive)) return true;
    const QString& bundledEmoji = cachedEmojiFallbackFamily();
    if (!bundledEmoji.isEmpty() && f.compare(bundledEmoji, Qt::CaseInsensitive) == 0) return true;
    static const QStringList kSymbolFamilies{
        QStringLiteral("Symbol"), QStringLiteral("Standard Symbols PS"), QStringLiteral("Standard Symbols L"),
        QStringLiteral("OpenSymbol"), QStringLiteral("Webdings"), QStringLiteral("Wingdings"),
        QStringLiteral("Noto Sans Symbols"), QStringLiteral("Noto Sans Symbols 2"), QStringLiteral("Noto Sans Math"),
        QStringLiteral("Noto Music")};
    for (const QString& s : kSymbolFamilies) {
        if (f.compare(s, Qt::CaseInsensitive) == 0) return true;
    }
    const QList<QFontDatabase::WritingSystem> systems = QFontDatabase::writingSystems(f);
    return systems.size() == 1 && systems.first() == QFontDatabase::Symbol;
}

bool ThemeManager::isUsableUiFamily(const QString& family) {
    const QString name = installedFamilyName(family);
    if (name.isEmpty() || isEmojiOrSymbolFamily(name)) return false;
    QFont probe(name);
    probe.setStyleStrategy(QFont::NoFontMerging);
    const QRawFont raw = QRawFont::fromFont(probe);
    if (!raw.isValid()) return false;
    for (const char16_t c : {u'a', u'\u1EA1', u'\u01B0', u'\u01A1', u'\u0111', u'\u1EC5'}) {
        if (!raw.supportsCharacter(QChar(c))) return false;
    }
    return true;
}

QString ThemeManager::chooseUiFont(const QStringList& specs, const std::function<bool(const QString&)>& usable,
                                   const QString& fallback) {
    for (const QString& spec : specs) {
        const QString family = familyFromFontSpec(spec);
        if (!family.isEmpty() && usable && usable(family)) return family;
    }
    return fallback;
}

QString ThemeManager::fallbackUiFamily() {
    static QString family;
    if (!family.isEmpty()) return family;
    const QString noto = QStringLiteral("Noto Sans");
    const QString installed = installedFamilyName(noto);
    if (!installed.isEmpty()) {
        family = installed;
        return family;
    }
    const QString path = findBundledFontPath(QStringLiteral("NotoSans-VF.ttf"));
    if (!path.isEmpty()) {
        const int id = QFontDatabase::addApplicationFont(path);
        const QStringList families = id >= 0 ? QFontDatabase::applicationFontFamilies(id) : QStringList();
        if (!families.isEmpty()) {
            family = families.first();
            return family;
        }
    }
    return QGuiApplication::font().family();
}

void ThemeManager::applyEmojiFallbackToFamily(const QString& family) {
    const QString& emojiFamily = cachedEmojiFallbackFamily();
    if (emojiFamily.isEmpty() || family.isEmpty() || family == emojiFamily) return;
    QStringList subs = QFont::substitutes(family);
    if (!subs.contains(emojiFamily)) {
        QFont::insertSubstitution(family, emojiFamily);
    }
}

void ThemeManager::syncApplicationPalette() {
    QPalette pal;
    const QColor bg = backgroundColor();
    const QColor txt = textColor();
    const QColor base = inputFillColor();
    const QColor card = cardBackgroundColor();
    const QColor accent = accentColor();
    const QColor placeholder = placeholderColor();

    pal.setColor(QPalette::Window, bg);
    pal.setColor(QPalette::WindowText, txt);
    pal.setColor(QPalette::Base, base);
    pal.setColor(QPalette::AlternateBase, card);
    pal.setColor(QPalette::Text, txt);
    pal.setColor(QPalette::Button, card);
    pal.setColor(QPalette::ButtonText, txt);
    pal.setColor(QPalette::PlaceholderText, placeholder);
    pal.setColor(QPalette::Highlight, accent);
    pal.setColor(QPalette::HighlightedText, Qt::white);
    pal.setColor(QPalette::ToolTipBase, m_isDarkMode ? QColor("#2B2E33") : QColor("#FFFFFF"));
    pal.setColor(QPalette::ToolTipText, txt);
    pal.setColor(QPalette::Mid, borderColor());

    const QColor disabledTxt = m_isDarkMode ? QColor("#666D77") : QColor("#9AA4B2");
    pal.setColor(QPalette::Disabled, QPalette::WindowText, disabledTxt);
    pal.setColor(QPalette::Disabled, QPalette::Text, disabledTxt);
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, disabledTxt);
    pal.setColor(QPalette::Disabled, QPalette::Highlight, m_isDarkMode ? QColor("#2A3E59") : QColor("#BDD7FF"));

    QGuiApplication::setPalette(pal);
}

void ThemeManager::toggleTheme() {
    setThemeMode(m_isDarkMode ? 0 : 1);
}

bool ThemeManager::isWayland() const {
    const QString platformName = QGuiApplication::platformName();
    if (platformName.contains("wayland", Qt::CaseInsensitive)) {
        return true;
    }
    const auto env = QProcessEnvironment::systemEnvironment();
    return env.value("XDG_SESSION_TYPE").compare("wayland", Qt::CaseInsensitive) == 0;
}

bool ThemeManager::isGtkEnvironment() const {
    const auto env = QProcessEnvironment::systemEnvironment();
    const QString desktop = env.value("XDG_CURRENT_DESKTOP").toLower();
    return desktop.contains("gnome") || desktop.contains("ubuntu") || desktop.contains("unity") || desktop.contains("cinnamon") || desktop.contains("xfce");
}

bool ThemeManager::paletteIsDark(const QPalette& pal) {
    const QColor win = pal.color(QPalette::Window);
    if (!win.isValid()) return false;
    return 0.299 * win.red() + 0.587 * win.green() + 0.114 * win.blue() < 128.0;
}

QColor ThemeManager::systemPaletteColor(QPalette::ColorRole role) const {
    const QColor win = m_systemPalette.color(QPalette::Window);
    if (!win.isValid() || paletteIsDark(m_systemPalette) != m_isDarkMode) return QColor();
    return m_systemPalette.color(role);
}

QColor ThemeManager::resolveColor(const QString& lightZalo, const QString& darkZalo, const QColor& systemColor) const {
    if (m_themeMode == 0) {
        return QColor(lightZalo);
    }
    if (m_themeMode == 1) {
        return QColor(darkZalo);
    }
    if (systemColor.isValid()) {
        return systemColor;
    }
    return m_isDarkMode ? QColor(darkZalo) : QColor(lightZalo);
}

QColor ThemeManager::primaryColor() const {
    if (m_themeMode == 2 && m_systemAccentColor.isValid()) {
        return m_systemAccentColor;
    }
    return QColor("#0068FF");
}

QColor ThemeManager::accentColor() const {
    if (m_themeMode == 0) return QColor("#0068FF");
    if (m_themeMode == 1) return QColor("#005AE0");
    if (m_systemAccentColor.isValid()) return m_systemAccentColor;
    return m_isDarkMode ? QColor("#3384FF") : QColor("#0068FF");
}

namespace {

double srgbToLinear(double c) {
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double linearToSrgb(double c) {
    c = std::clamp(c, 0.0, 1.0);
    return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1.0 / 2.4) - 0.055;
}

double relativeLuminance(const QColor& c) {
    return 0.2126 * srgbToLinear(c.redF()) + 0.7152 * srgbToLinear(c.greenF()) + 0.0722 * srgbToLinear(c.blueF());
}

QColor compositeOver(const QColor& fg, const QColor& bg) {
    if (fg.alpha() >= 255) return fg;
    const double a = fg.alphaF();
    return QColor::fromRgbF(
        fg.redF() * a + bg.redF() * (1.0 - a),
        fg.greenF() * a + bg.greenF() * (1.0 - a),
        fg.blueF() * a + bg.blueF() * (1.0 - a),
        1.0);
}

struct OklabColor {
    double L{0.0};
    double a{0.0};
    double b{0.0};
};

OklabColor rgbToOklab(const QColor& c) {
    const double r = srgbToLinear(c.redF());
    const double g = srgbToLinear(c.greenF());
    const double b = srgbToLinear(c.blueF());
    const double l = 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b;
    const double m = 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b;
    const double s = 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b;
    const double l_ = std::cbrt(std::max(0.0, l));
    const double m_ = std::cbrt(std::max(0.0, m));
    const double s_ = std::cbrt(std::max(0.0, s));
    return {
        0.2104542553 * l_ + 0.7936177850 * m_ - 0.0040720468 * s_,
        1.9779984951 * l_ - 2.4285922050 * m_ + 0.4505937099 * s_,
        0.0259040371 * l_ + 0.7827717662 * m_ - 0.8086757660 * s_
    };
}

bool oklabToLinearRgb(double L, double a, double b, double* outR, double* outG, double* outB) {
    const double l_ = L + 0.3963377774 * a + 0.2158037573 * b;
    const double m_ = L - 0.1055613458 * a - 0.0638541728 * b;
    const double s_ = L - 0.0894841775 * a - 1.2914855480 * b;
    const double l = l_ * l_ * l_;
    const double m = m_ * m_ * m_;
    const double s = s_ * s_ * s_;
    *outR = 4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s;
    *outG = -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s;
    *outB = -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s;
    return *outR >= -1e-6 && *outR <= 1.0 + 1e-6
           && *outG >= -1e-6 && *outG <= 1.0 + 1.0e-6
           && *outB >= -1e-6 && *outB <= 1.0 + 1e-6;
}

}

int ThemeManager::normalizeScalePercent(int pct) {
    switch (pct) {
    case 80:
    case 90:
    case 100:
    case 110:
    case 125:
    case 150:
        return pct;
    default:
        return 100;
    }
}

void ThemeManager::setInterfaceScalePercent(int pct) {
    const int normalized = normalizeScalePercent(pct);
    if (m_configuredScale == normalized) return;
    m_configuredScale = normalized;
    recomputeUiScale();
}

void ThemeManager::recomputeUiScale() {
    const int nextEff = m_configuredScale;
    const qreal nextUi = nextEff / 100.0;
    const bool changed = (m_effectiveScale != nextEff) || (std::abs(m_uiScale - nextUi) > 0.0001);
    m_effectiveScale = nextEff;
    m_uiScale = nextUi;
    if (changed) emit uiScaleChanged();
}

double ThemeManager::contrastRatio(const QColor& fg, const QColor& bg) {
    if (!fg.isValid() || !bg.isValid()) return 1.0;
    const QColor effBg = bg.alpha() < 255 ? QColor(bg.red(), bg.green(), bg.blue(), 255) : bg;
    const QColor effFg = fg.alpha() < 255 ? compositeOver(fg, effBg) : fg;
    const double l1 = relativeLuminance(effFg);
    const double l2 = relativeLuminance(effBg);
    return (std::max(l1, l2) + 0.05) / (std::min(l1, l2) + 0.05);
}

double ThemeManager::oklabLightness(const QColor& color) {
    if (!color.isValid()) return 0.0;
    return rgbToOklab(color).L;
}

QColor ThemeManager::liftLightness(const QColor& color, double deltaL) {
    if (!color.isValid()) return color;
    const OklabColor lab = rgbToOklab(color);
    const double targetL = std::clamp(lab.L + deltaL, 0.0, 1.0);
    double r = 0.0, g = 0.0, b = 0.0;
    if (!oklabToLinearRgb(targetL, lab.a, lab.b, &r, &g, &b)) {
        double lo = 0.0;
        double hi = 1.0;
        for (int i = 0; i < 16; ++i) {
            const double mid = 0.5 * (lo + hi);
            double tr = 0.0, tg = 0.0, tb = 0.0;
            if (oklabToLinearRgb(targetL, lab.a * mid, lab.b * mid, &tr, &tg, &tb)) lo = mid;
            else hi = mid;
        }
        oklabToLinearRgb(targetL, lab.a * lo, lab.b * lo, &r, &g, &b);
    }
    return QColor::fromRgbF(linearToSrgb(r), linearToSrgb(g), linearToSrgb(b), color.alphaF());
}

QColor ThemeManager::ensureContrast(const QColor& fg, const QColor& bg, double minRatio, bool preferLighter) {
    if (!bg.isValid()) return fg;
    const QColor base = fg.isValid() ? compositeOver(fg, bg) : (preferLighter ? QColor("#FFFFFF") : QColor("#000000"));
    if (contrastRatio(base, bg) >= minRatio) return base;

    auto searchDirection = [&](bool lighter) -> QColor {
        const double curL = oklabLightness(base);
        const double maxSpan = lighter ? (1.0 - curL) : curL;
        if (maxSpan <= 1e-4) return {};
        const QColor limit = liftLightness(base, lighter ? maxSpan : -maxSpan);
        if (contrastRatio(limit, bg) < minRatio) return {};
        double lo = 0.0;
        double hi = maxSpan;
        QColor best = limit;
        for (int i = 0; i < 16; ++i) {
            const double mid = 0.5 * (lo + hi);
            const QColor cand = liftLightness(base, lighter ? mid : -mid);
            if (contrastRatio(cand, bg) >= minRatio) {
                best = cand;
                hi = mid;
            } else {
                lo = mid;
            }
        }
        return best;
    };

    const QColor primary = searchDirection(preferLighter);
    if (primary.isValid()) return primary;
    const QColor fallback = searchDirection(!preferLighter);
    if (fallback.isValid()) return fallback;
    return contrastRatio(QColor("#FFFFFF"), bg) >= contrastRatio(QColor("#000000"), bg)
        ? QColor("#FFFFFF") : QColor("#000000");
}

QColor ThemeManager::accentHoverColor() const {
    if (m_themeMode == 0) return QColor("#0045AD");
    if (m_themeMode == 1) return QColor("#3384FF");
    return liftLightness(accentColor(), m_isDarkMode ? 0.07 : -0.07);
}

QColor ThemeManager::accentTonalColor() const {
    if (m_themeMode == 0) return QColor("#E5F1FF");
    if (m_themeMode == 1) return QColor("#00378A");
    QColor acc = accentColor();
    return m_isDarkMode ? QColor(acc.red(), acc.green(), acc.blue(), 60)
                        : QColor(acc.red(), acc.green(), acc.blue(), 35);
}

QColor ThemeManager::accentTonalTextColor() const {
    if (m_themeMode == 0) return QColor("#0045AD");
    if (m_themeMode == 1) return QColor("#8FBFFF");
    return accentColor();
}

QColor ThemeManager::railBackgroundColor() const {
    if (m_themeMode == 0) return QColor("#005AE0");
    if (m_themeMode == 1) return QColor("#121416");
    if (m_isDarkMode) {
        const QColor surf = surfaceColor();
        return oklabLightness(surf) >= 0.21 ? liftLightness(surf, -0.055) : liftLightness(surf, -0.035);
    }
    return accentColor().darker(115);
}

QColor ThemeManager::chatBackgroundColor() const {
    if (m_themeMode == 0) return QColor("#EBECF0");
    if (m_themeMode == 1) return QColor("#16191D");
    if (m_isDarkMode) {
        const QColor base = systemPaletteColor(QPalette::Base);
        if (base.isValid()) return base;
        const QColor win = systemPaletteColor(QPalette::Window);
        return win.isValid() ? win : QColor("#16191D");
    }
    const QColor surf = surfaceColor();
    QColor win = systemPaletteColor(QPalette::AlternateBase);
    if (!win.isValid()) win = systemPaletteColor(QPalette::Window);
    if (win.isValid() && oklabLightness(surf) - oklabLightness(win) >= 0.035) return win;
    return liftLightness(surf, -0.045);
}

QColor ThemeManager::backgroundColor() const {
    return surfaceColor();
}

QColor ThemeManager::surfaceColor() const {
    if (m_themeMode == 0) return QColor("#FFFFFF");
    if (m_themeMode == 1) return QColor("#22262B");
    QColor win = systemPaletteColor(QPalette::Window);
    if (!win.isValid()) return m_isDarkMode ? QColor("#22262B") : QColor("#FFFFFF");
    if (m_isDarkMode) {
        const QColor chat = chatBackgroundColor();
        if (oklabLightness(win) - oklabLightness(chat) < 0.055) {
            return liftLightness(chat, 0.06);
        }
    }
    return win;
}

QColor ThemeManager::cardBackgroundColor() const {
    if (m_themeMode == 0) return QColor("#EBECF0");
    if (m_themeMode == 1) return QColor("#1D2025");
    const QColor surf = surfaceColor();
    const QColor alt = systemPaletteColor(QPalette::AlternateBase);
    if (alt.isValid() && std::abs(oklabLightness(alt) - oklabLightness(surf)) >= 0.03) return alt;
    return liftLightness(surf, -0.035);
}

QColor ThemeManager::textColor() const {
    if (m_themeMode == 0) return QColor("#081B3A");
    if (m_themeMode == 1) return QColor("#DFE2E7");
    const QColor fg = systemPaletteColor(QPalette::WindowText);
    const QColor surf = surfaceColor();
    return ensureContrast(fg.isValid() ? fg : (m_isDarkMode ? QColor("#DFE2E7") : QColor("#081B3A")),
                          surf, 4.5, m_isDarkMode);
}

QColor ThemeManager::secondaryTextColor() const {
    if (m_themeMode == 0) return QColor("#5A6981");
    if (m_themeMode == 1) return QColor("#9FACBC");
    const QColor surf = surfaceColor();
    const QColor t = systemPaletteColor(QPalette::WindowText);
    const QColor c = t.isValid() ? QColor(t.red(), t.green(), t.blue(), 190)
                                 : (m_isDarkMode ? QColor("#9FACBC") : QColor("#5A6981"));
    return ensureContrast(c, surf, 4.5, m_isDarkMode);
}

QColor ThemeManager::borderColor() const {
    if (m_themeMode == 0) return QColor("#1A000000");
    if (m_themeMode == 1) return QColor("#1AFFFFFF");
    return m_isDarkMode ? QColor(255, 255, 255, 28) : QColor(0, 0, 0, 28);
}

QColor ThemeManager::chatBubbleMine() const {
    if (m_themeMode == 0) return QColor("#E5F1FF");
    if (m_themeMode == 1) return QColor("#1F344D");
    QColor acc = accentColor();
    return m_isDarkMode ? QColor(acc.red(), acc.green(), acc.blue(), 75)
                        : QColor(acc.red(), acc.green(), acc.blue(), 40);
}

QColor ThemeManager::chatBubbleTheir() const {
    if (m_themeMode == 0) return QColor("#FFFFFF");
    if (m_themeMode == 1) return QColor("#282D33");
    if (m_isDarkMode) {
        const QColor chat = chatBackgroundColor();
        const QColor win = systemPaletteColor(QPalette::Window);
        if (win.isValid() && oklabLightness(win) - oklabLightness(chat) >= 0.095) return win;
        return liftLightness(chat, 0.095);
    }
    const QColor base = systemPaletteColor(QPalette::Base);
    const QColor chat = chatBackgroundColor();
    if (base.isValid() && oklabLightness(base) - oklabLightness(chat) >= 0.04) return base;
    return QColor("#FFFFFF");
}

QColor ThemeManager::hoverColor() const {
    if (m_themeMode == 0) return QColor("#F1F2F4");
    if (m_themeMode == 1) return QColor("#0DFFFFFF");
    return m_isDarkMode ? QColor(255, 255, 255, 18) : QColor(0, 0, 0, 15);
}

QColor ThemeManager::selectedColor() const {
    if (m_themeMode == 0) return QColor("#E5F1FF");
    if (m_themeMode == 1) return QColor("#1F344D");
    QColor acc = accentColor();
    return QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 50 : 35);
}

QColor ThemeManager::pinnedColor() const {
    if (m_themeMode == 0) return QColor("#08081B3A");
    if (m_themeMode == 1) return QColor("#26000000");
    return m_isDarkMode ? QColor(0, 0, 0, 45) : QColor(0, 0, 0, 15);
}

QColor ThemeManager::inputFillColor() const {
    if (m_themeMode == 0) return QColor("#EBECF0");
    if (m_themeMode == 1) return QColor("#16191D");
    const QColor surf = surfaceColor();
    if (m_isDarkMode) {
        const QColor base = systemPaletteColor(QPalette::Base);
        if (base.isValid() && std::abs(oklabLightness(base) - oklabLightness(surf)) >= 0.045) return base;
        return oklabLightness(surf) >= 0.22 ? liftLightness(surf, -0.05) : liftLightness(surf, 0.055);
    }
    const QColor alt = systemPaletteColor(QPalette::AlternateBase);
    if (alt.isValid() && std::abs(oklabLightness(alt) - oklabLightness(surf)) >= 0.04) return alt;
    return liftLightness(surf, -0.055);
}

QColor ThemeManager::inputFillHoverColor() const {
    if (m_themeMode == 0) return QColor("#E5E7EB");
    if (m_themeMode == 1) return QColor("#1D2025");
    return cardBackgroundColor();
}

QColor ThemeManager::dividerColor() const {
    if (m_themeMode == 0) return QColor("#18000000");
    if (m_themeMode == 1) return QColor("#1AFFFFFF");
    return m_isDarkMode ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 22);
}

QColor ThemeManager::placeholderColor() const {
    if (m_themeMode == 0) return QColor("#5C697D");
    if (m_themeMode == 1) return QColor("#8B98A8");
    const QColor surf = surfaceColor();
    const QColor inBg = inputFillColor();
    const QColor raw = systemPaletteColor(QPalette::PlaceholderText);
    const QColor seed = (raw.isValid() && raw.alpha() >= 100) ? raw : (m_isDarkMode ? QColor("#8B98A8") : QColor("#5C697D"));
    QColor out = ensureContrast(seed, surf, 4.5, m_isDarkMode);
    if (contrastRatio(out, inBg) < 4.5) out = ensureContrast(out, inBg, 4.5, m_isDarkMode);
    if (contrastRatio(out, surf) < 4.5 || contrastRatio(out, inBg) < 4.5) {
        return m_isDarkMode ? QColor("#C6CFD9") : QColor("#495566");
    }
    return out;
}

QColor ThemeManager::iconColor() const {
    if (m_themeMode == 0) return QColor("#5A6981");
    if (m_themeMode == 1) return QColor("#9FACBC");
    return secondaryTextColor();
}

QColor ThemeManager::linkColor() const {
    if (m_themeMode == 0) return QColor("#005AE0");
    if (m_themeMode == 1) return QColor("#66A6FF");
    QColor l = systemPaletteColor(QPalette::Link);
    return l.isValid() ? l : accentColor();
}

QColor ThemeManager::badgeColor() const {
    return QColor(m_isDarkMode ? "#D63636" : "#C31818");
}

QColor ThemeManager::successColor() const {
    return QColor(m_isDarkMode ? "#6ACD8B" : "#37B361");
}

QColor ThemeManager::errorBackgroundColor() const {
    return QColor(m_isDarkMode ? "#3D1515" : "#FBE4E4");
}

QColor ThemeManager::warningBackgroundColor() const {
    return QColor(m_isDarkMode ? "#3A2F0A" : "#FFF7E0");
}

QColor ThemeManager::infoBackgroundColor() const {
    return selectedColor();
}

QColor ThemeManager::railHoverColor() const {
    if (m_themeMode == 0) return QColor("#26000000");
    if (m_themeMode == 1) return QColor("#1AFFFFFF");
    return m_isDarkMode ? QColor(255, 255, 255, 25) : QColor(0, 0, 0, 35);
}

QColor ThemeManager::railSelectedColor() const {
    if (m_themeMode == 0) return QColor("#40000000");
    if (m_themeMode == 1) return QColor("#0DFFFFFF");
    return m_isDarkMode ? QColor(255, 255, 255, 40) : QColor(0, 0, 0, 60);
}

QColor ThemeManager::timestampColor() const {
    if (m_themeMode == 0) return QColor("#33000000");
    if (m_themeMode == 1) return QColor("#0DFFFFFF");
    return m_isDarkMode ? QColor(255, 255, 255, 25) : QColor(0, 0, 0, 50);
}

QColor ThemeManager::reactionBackgroundColor() const {
    return cardBackgroundColor();
}

QColor ThemeManager::uiAccentColor() const {
    if (m_themeMode == 0) return QColor("#0068FF");
    if (m_themeMode == 1) return QColor("#0068FF");
    return accentColor();
}

QColor ThemeManager::activenessColor() const {
    if (m_themeMode == 0) return QColor("#0068FF");
    if (m_themeMode == 1) return QColor("#66A6FF");
    return accentColor();
}

QColor ThemeManager::uiLinkColor() const {
    if (m_themeMode == 0) return QColor("#0068FF");
    if (m_themeMode == 1) return QColor("#66A6FF");
    QColor l = systemPaletteColor(QPalette::Link);
    return l.isValid() ? l : accentColor();
}

QColor ThemeManager::reactionSurfaceColor() const {
    if (m_themeMode == 0) return QColor("#FFFFFF");
    if (m_themeMode == 1) return QColor("#1D2025");
    QColor b = systemPaletteColor(QPalette::Base);
    return b.isValid() ? b : (m_isDarkMode ? QColor("#1D2025") : QColor("#FFFFFF"));
}

QColor ThemeManager::inactiveSubtleColor() const {
    if (m_themeMode == 0) return QColor("#8A929B");
    if (m_themeMode == 1) return QColor("#6F7883");
    const QColor surf = surfaceColor();
    const QColor raw = systemPaletteColor(QPalette::PlaceholderText);
    const QColor seed = (raw.isValid() && raw.alpha() >= 100) ? raw : (m_isDarkMode ? QColor("#6F7883") : QColor("#8A929B"));
    return ensureContrast(seed, surf, 3.0, m_isDarkMode);
}

QColor ThemeManager::inactiveDisabledColor() const {
    if (m_themeMode == 0) return QColor("#DBDBDB");
    if (m_themeMode == 1) return QColor("#333333");
    QColor t = systemPaletteColor(QPalette::WindowText);
    return t.isValid() ? QColor(t.red(), t.green(), t.blue(), 90)
                       : (m_isDarkMode ? QColor("#333333") : QColor("#DBDBDB"));
}

QColor ThemeManager::activeDisabledColor() const {
    if (m_themeMode == 0) return QColor("#ADD1FF");
    if (m_themeMode == 1) return QColor("#00378A");
    QColor acc = accentColor();
    return QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 130 : 150);
}

QColor ThemeManager::dropOverlayColor() const {
    if (m_themeMode == 0) return QColor("#F0F7FF");
    if (m_themeMode == 1) return QColor("#001029");
    QColor acc = accentColor();
    return QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 45 : 28);
}

void ThemeManager::initSystemThemeDetection() {
    detectGnomeOrPortalTheme();
    detectKdeTheme();
    detectSystemAccentColor();

    QDBusConnection::sessionBus().connect(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.Settings",
        "SettingChanged",
        this,
        SLOT(onPortalSettingChanged(QString, QString, QDBusVariant))
    );

    watchKdeGlobals();
}

namespace {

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
    return kdeRgb(kdeValue(content, QStringLiteral("General"), QStringLiteral("AccentColor")));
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
    if (!next.isValid()) {
        QFile kdeGlobals(kdeGlobalsPath());
        if (kdeGlobals.open(QIODevice::ReadOnly)) next = kdeAccentFromGlobals(kdeGlobals.readAll());
    }
    if (!next.isValid()) {
        QColor highlight = m_systemPalette.color(QPalette::Highlight);
        if (highlight.isValid() && highlight != Qt::black && highlight != Qt::white) {
            next = highlight;
        }
    }
    if (next.isValid() && next != m_systemAccentColor) {
        m_systemAccentColor = next;
        emit systemAccentColorChanged(m_systemAccentColor);
        if (m_themeMode == 2) {
            emit themeColorsChanged();
        }
    }
}

namespace {

QVariant unwrapDbusVariant(QVariant v) {
    for (int i = 0; i < 4 && v.canConvert<QDBusVariant>(); ++i) {
        v = v.value<QDBusVariant>().variant();
    }
    return v;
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
        const QString val = line.mid(eq + 1).trimmed().toLower();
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

    QDBusMessage msg = QDBusMessage::createMethodCall(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.Settings",
        "Read"
    );
    msg << "org.freedesktop.appearance" << "accent-color";

    QDBusPendingCall pending = QDBusConnection::sessionBus().asyncCall(msg, 3000);
    auto* watcher = new QDBusPendingCallWatcher(pending, this);
    QPointer<ThemeManager> self(this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [self, watcher]() {
        watcher->deleteLater();
        if (!self) return;
        QColor detectedAccent;
        QDBusPendingReply<QDBusVariant> reply = *watcher;
        if (reply.isValid()) {
            detectedAccent = portalAccentFromVariant(reply.value().variant());
        }
        if (detectedAccent.isValid()) {
            QSettings().setValue("appearance/cachedAccentColor", detectedAccent.name());
            self->applySystemAccentColor(detectedAccent);
        } else {
            self->applySystemAccentColor(QColor());
        }
    });
}

void ThemeManager::detectKdeTheme() {
    QFile file(kdeGlobalsPath());
    if (!file.open(QIODevice::ReadOnly)) return;
    const QByteArray raw = file.readAll();
    bool known = false;
    const bool dark = kdeDarkFromGlobals(raw, &known);
    const QColor winBg = kdeRgb(kdeValue(raw, QStringLiteral("Colors:Window"), QStringLiteral("BackgroundNormal")));
    const QColor winFg = kdeRgb(kdeValue(raw, QStringLiteral("Colors:Window"), QStringLiteral("ForegroundNormal")));
    const QColor viewBg = kdeRgb(kdeValue(raw, QStringLiteral("Colors:View"), QStringLiteral("BackgroundNormal")));
    const QColor viewAlt = kdeRgb(kdeValue(raw, QStringLiteral("Colors:View"), QStringLiteral("BackgroundAlternate")));
    const QColor viewMuted = kdeRgb(kdeValue(raw, QStringLiteral("Colors:View"), QStringLiteral("ForegroundInactive")));
    if (winBg.isValid()) m_systemPalette.setColor(QPalette::Window, winBg);
    if (winFg.isValid()) m_systemPalette.setColor(QPalette::WindowText, winFg);
    if (viewBg.isValid()) m_systemPalette.setColor(QPalette::Base, viewBg);
    if (viewAlt.isValid()) m_systemPalette.setColor(QPalette::AlternateBase, viewAlt);
    if (viewMuted.isValid()) m_systemPalette.setColor(QPalette::PlaceholderText, viewMuted);
    if (known) {
        m_systemIsDark = dark;
        QSettings().setValue("appearance/cachedSystemDark", m_systemIsDark);
        if (m_themeMode == 2) setDarkMode(m_systemIsDark);
    }
    if (m_themeMode == 2) {
        syncApplicationPalette();
        emit themeColorsChanged();
    }
}

void ThemeManager::applyPortalDarkMode(bool dark) {
    m_systemIsDark = dark;
    QSettings().setValue("appearance/cachedSystemDark", m_systemIsDark);
    if (m_themeMode == 2) setDarkMode(m_systemIsDark);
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
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) continue;
        bool known = false;
        const bool dark = gtkDarkFromSettingsIni(file.readAll(), &known);
        if (known) {
            applyPortalDarkMode(dark);
            return true;
        }
    }
    QFile kdeFile(kdeGlobalsPath());
    if (kdeFile.open(QIODevice::ReadOnly)) {
        bool known = false;
        const bool dark = kdeDarkFromGlobals(kdeFile.readAll(), &known);
        if (known) {
            applyPortalDarkMode(dark);
            return true;
        }
    }
    return false;
}

void ThemeManager::detectGnomeOrPortalTheme() {
    QDBusMessage msg = QDBusMessage::createMethodCall(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.Settings",
        "Read"
    );
    msg << "org.freedesktop.appearance" << "color-scheme";

    QDBusPendingCall pending = QDBusConnection::sessionBus().asyncCall(msg, 3000);
    auto* watcher = new QDBusPendingCallWatcher(pending, this);
    QPointer<ThemeManager> self(this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [self, watcher]() {
        watcher->deleteLater();
        if (!self) return;
        QDBusPendingReply<QDBusVariant> reply = *watcher;
        const bool portalReplied = reply.isValid();
        if (portalReplied) {
            bool known = false;
            const bool dark = portalColorSchemeFromVariant(reply.value().variant(), &known);
            if (known) {
                self->applyPortalDarkMode(dark);
                return;
            }
        }

        QDBusMessage gnomePortalMsg = QDBusMessage::createMethodCall(
            "org.freedesktop.portal.Desktop",
            "/org/freedesktop/portal/desktop",
            "org.freedesktop.portal.Settings",
            "Read"
        );
        gnomePortalMsg << "org.gnome.desktop.interface" << "color-scheme";

        QDBusPendingCall gnomePending = QDBusConnection::sessionBus().asyncCall(gnomePortalMsg, 3000);
        auto* gnomeWatcher = new QDBusPendingCallWatcher(gnomePending, self);
        connect(gnomeWatcher, &QDBusPendingCallWatcher::finished, self, [self, gnomeWatcher, portalReplied]() {
            gnomeWatcher->deleteLater();
            if (!self) return;
            QDBusPendingReply<QDBusVariant> gnomeReply = *gnomeWatcher;
            if (gnomeReply.isValid()) {
                bool known = false;
                const bool dark = portalColorSchemeFromVariant(gnomeReply.value().variant(), &known);
                if (known) {
                    self->applyPortalDarkMode(dark);
                    return;
                }
            }
            if (!self->fallbackLocalDarkMode() && portalReplied) {
                self->applyPortalDarkMode(false);
            }
        });
    });
}

QString ThemeManager::familyFromFontSpec(const QString& spec) {
    QString s = spec.trimmed();
    if (s.contains(',')) s = s.section(',', 0, 0).trimmed();
    QStringList words = s.split(' ', Qt::SkipEmptyParts);
    bool sizeOk = false;
    if (!words.isEmpty()) words.last().toDouble(&sizeOk);
    if (sizeOk) words.removeLast();
    static const QStringList kStyleWords{
        "thin", "hairline", "extralight", "ultralight", "light", "semilight", "book", "regular", "normal", "medium",
        "semibold", "demibold", "bold", "extrabold", "ultrabold", "heavy", "black", "italic", "oblique",
        "condensed", "semicondensed", "extracondensed", "expanded"};
    while (words.size() > 1 && kStyleWords.contains(words.last().toLower())) words.removeLast();
    return words.join(' ');
}

namespace {

bool isKdeSession() {
    const auto env = QProcessEnvironment::systemEnvironment();
    const QString desktop = env.value(QStringLiteral("XDG_CURRENT_DESKTOP")).toLower();
    return desktop.contains(QLatin1String("kde"))
           || desktop.contains(QLatin1String("plasma"))
           || !env.value(QStringLiteral("KDE_FULL_SESSION")).isEmpty();
}

QString readKdeFontSpec() {
    QFile kdeGlobals(kdeGlobalsPath());
    if (!kdeGlobals.open(QIODevice::ReadOnly)) return QString();
    return kdeValue(kdeGlobals.readAll(), QStringLiteral("General"), QStringLiteral("font"));
}

QString userFontChoice() {
    return QSettings().value("appearance/fontFamily").toString();
}

QString pickUiFont(const QStringList& specs) {
    const QString chosen = ThemeManager::chooseUiFont(specs, &ThemeManager::isUsableUiFamily,
                                                      ThemeManager::fallbackUiFamily());
    const QString installed = ThemeManager::installedFamilyName(chosen);
    return installed.isEmpty() ? chosen : installed;
}

}

#ifdef ZALOS_TESTING
QString ThemeManager::resolveFontSpecForTesting(const QString& spec) {
    return pickUiFont({spec});
}
#endif

void ThemeManager::applyDetectedFont(const QString& family) {
    if (family.isEmpty()) return;
    QSettings settings;
    if (isUsableUiFamily(family)) settings.setValue("appearance/cachedDesktopFont", family);
    else settings.remove("appearance/cachedDesktopFont");
    setSystemFontFamily(family);
}

void ThemeManager::detectSystemFont() {
    const QString user = userFontChoice();
    const QString kdeSpec = readKdeFontSpec();
    if (isKdeSession()) {
        applyDetectedFont(pickUiFont({user, kdeSpec}));
        return;
    }
    if (m_systemFontFamily.isEmpty() || !isUsableUiFamily(m_systemFontFamily)) {
        applyDetectedFont(pickUiFont({user, kdeSpec}));
    }

    QDBusMessage msg = QDBusMessage::createMethodCall(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.Settings",
        "Read"
    );
    msg << "org.gnome.desktop.interface" << "font-name";

    QDBusPendingCall pending = QDBusConnection::sessionBus().asyncCall(msg, 3000);
    auto* watcher = new QDBusPendingCallWatcher(pending, this);
    QPointer<ThemeManager> self(this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [self, watcher, user, kdeSpec]() {
        watcher->deleteLater();
        if (!self) return;
        QString portalSpec;
        QDBusPendingReply<QDBusVariant> reply = *watcher;
        if (reply.isValid()) portalSpec = unwrapDbusVariant(reply.value().variant()).toString();
        self->applyDetectedFont(pickUiFont({user, portalSpec, kdeSpec}));
    });
}

void ThemeManager::onPortalSettingChanged(const QString& ns, const QString& key) {
    onPortalSettingChanged(ns, key, QDBusVariant());
}

void ThemeManager::onPortalSettingChanged(const QString& ns, const QString& key, const QDBusVariant& value) {
    const QVariant raw = value.variant();
    if (key == QLatin1String("color-scheme")) {
        if (raw.isValid()) {
            bool known = false;
            const bool dark = portalColorSchemeFromVariant(raw, &known);
            if (known) {
                applyPortalDarkMode(dark);
                return;
            }
        }
        detectGnomeOrPortalTheme();
    } else if (key == QLatin1String("accent-color")) {
        if (raw.isValid()) {
            const QColor detectedAccent = portalAccentFromVariant(raw);
            if (detectedAccent.isValid()) {
                QSettings().setValue("appearance/cachedAccentColor", detectedAccent.name());
                applySystemAccentColor(detectedAccent);
                return;
            }
        }
        detectSystemAccentColor();
    } else if (key == QLatin1String("font-name")) {
        if (raw.isValid() && !isKdeSession()) {
            const QString spec = unwrapDbusVariant(raw).toString();
            applyDetectedFont(pickUiFont({userFontChoice(), spec}));
            return;
        }
        detectSystemFont();
    } else if (ns == QLatin1String("org.freedesktop.appearance")) {
        detectGnomeOrPortalTheme();
        detectSystemAccentColor();
    } else if (ns == QLatin1String("org.gnome.desktop.interface")) {
        detectGnomeOrPortalTheme();
        detectSystemFont();
    }
}

}
