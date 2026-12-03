#include "theme_manager.h"
#include "app_settings.h"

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
#include <QFile>
#include <QDir>
#include <QFileSystemWatcher>
#include <QFileInfo>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDebug>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace Zalos::Core::Platform {

namespace {
bool isKdeSession();
}

ThemeManager::ThemeManager(QObject* parent)
    : QObject(parent) {
    s_instance = this;
    QObject::connect(this, &QObject::destroyed, [](QObject* gone) {
        if (static_cast<QObject*>(s_instance) == gone) s_instance = nullptr;
    });
    AppSettings::Scope settings;
    m_themeMode = settings.value("appearance/themeMode", 2).toInt();
    m_configuredScale = normalizeScalePercent(settings.value("appearance/interfaceScale", 100).toInt());
    recomputeUiScale();
    m_isGtkEnv = isGtkDesktop(qEnvironmentVariable("XDG_CURRENT_DESKTOP"));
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
    const bool kdeSession = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower().contains(QLatin1String("kde"))
                            || qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower().contains(QLatin1String("plasma"))
                            || !qEnvironmentVariableIsEmpty("KDE_FULL_SESSION");
    if (!kdeSession) {
        const QString cachedButtonLayout = settings.value("appearance/cachedButtonLayout").toString();
        if (!cachedButtonLayout.isEmpty()) {
            applyWindowButtonLayout(cachedButtonLayout, false);
        }
    }
    settings.remove("appearance/cachedSystemFont");
    m_fontChoice = settings.value("appearance/fontFamily").toString().trimmed();
    connect(qGuiApp, &QGuiApplication::fontDatabaseChanged, this, [this]() { m_availableFontFamilies.clear(); });
    const QString cachedFont = installedFamilyName(settings.value("appearance/cachedDesktopFont").toString());
    if (isUsableUiFamily(cachedFont)) m_desktopFontFamily = cachedFont;
    applyFontChoice();

    initSystemThemeDetection();
    detectSystemFont();
    if (!kdeSession) detectWindowButtonLayout();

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
    AppSettings::Scope settings;
    settings.setValue("appearance/themeMode", m_themeMode);
    emit themeModeChanged(m_themeMode);

    if (m_themeMode == 0) {
        setDarkMode(false);
    } else if (m_themeMode == 1) {
        setDarkMode(true);
    } else {
        detectGnomeOrPortalTheme();
        detectGtkTheme();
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

bool ThemeManager::isGtkDesktop(const QString& desktopEnv) {
    const QString desktop = desktopEnv.toLower();
    return desktop.contains(QLatin1String("gnome")) || desktop.contains(QLatin1String("ubuntu"))
           || desktop.contains(QLatin1String("unity")) || desktop.contains(QLatin1String("cinnamon"))
           || desktop.contains(QLatin1String("xfce")) || desktop.contains(QLatin1String("mate"))
           || desktop.contains(QLatin1String("budgie")) || desktop.contains(QLatin1String("pantheon"));
}

bool ThemeManager::isGtkEnvironment() const {
    return m_isGtkEnv;
}

bool ThemeManager::paletteIsDark(const QPalette& pal) {
    const QColor win = pal.color(QPalette::Window);
    if (!win.isValid()) return false;
    return 0.299 * win.red() + 0.587 * win.green() + 0.114 * win.blue() < 128.0;
}

QPalette ThemeManager::adwaitaPalette(bool dark) {
    static const QPalette cachedDark = buildAdwaitaPalette(true);
    static const QPalette cachedLight = buildAdwaitaPalette(false);
    return dark ? cachedDark : cachedLight;
}

QPalette ThemeManager::buildAdwaitaPalette(bool dark) {
    QPalette pal;
    if (dark) {
        pal.setColor(QPalette::Window, QColor("#242424"));
        pal.setColor(QPalette::Base, QColor("#1E1E1E"));
        pal.setColor(QPalette::AlternateBase, QColor("#303030"));
        pal.setColor(QPalette::WindowText, QColor("#FFFFFF"));
        pal.setColor(QPalette::Text, QColor("#FFFFFF"));
        pal.setColor(QPalette::PlaceholderText, QColor("#9A9996"));
    } else {
        pal.setColor(QPalette::Window, QColor("#FAFAFA"));
        pal.setColor(QPalette::Base, QColor("#FFFFFF"));
        pal.setColor(QPalette::AlternateBase, QColor("#EBEBEB"));
        pal.setColor(QPalette::WindowText, QColor("#323232"));
        pal.setColor(QPalette::Text, QColor("#323232"));
        pal.setColor(QPalette::PlaceholderText, QColor("#636363"));
    }
    return pal;
}

QColor ThemeManager::systemPaletteColor(QPalette::ColorRole role) const {
    if (m_gtkCssRoles.valid && m_gtkCssRoles.dark == m_isDarkMode) {
        switch (role) {
        case QPalette::Window:
            return m_gtkCssRoles.window;
        case QPalette::WindowText:
        case QPalette::Text:
            return m_gtkCssRoles.windowText;
        case QPalette::Base:
            return m_gtkCssRoles.base;
        case QPalette::AlternateBase:
            return m_gtkCssRoles.alternateBase;
        default:
            return {};
        }
    }
    if (m_hasExplicitSystemPalette) {
        const QColor win = m_systemPalette.color(QPalette::Window);
        if (win.isValid() && paletteIsDark(m_systemPalette) == m_isDarkMode) {
            return m_systemPalette.color(role);
        }
    }
    if (m_isGtkEnv) {
        if (!isKdeSession()) {
            switch (role) {
            case QPalette::Window:
            case QPalette::WindowText:
            case QPalette::Text:
            case QPalette::Base:
            case QPalette::AlternateBase:
            case QPalette::PlaceholderText:
                return adwaitaPalette(m_isDarkMode).color(role);
            default:
                return {};
            }
        }
    }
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
    if (m_themeMode == 0) return QColor("#F7F8F9");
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

QColor ThemeManager::controlFillColor() const {
    if (m_themeMode == 1 || (m_themeMode != 0 && m_isDarkMode)) return inputFillColor();
    return surfaceColor();
}

QColor ThemeManager::controlFillHoverColor() const {
    if (m_themeMode == 1 || (m_themeMode != 0 && m_isDarkMode)) return inputFillHoverColor();
    if (m_themeMode == 0) return QColor("#F3F4F6");
    return liftLightness(surfaceColor(), -0.02);
}

QColor ThemeManager::controlBorderColor() const {
    if (m_themeMode == 1 || (m_themeMode != 0 && m_isDarkMode)) return borderColor();
    return QColor(0, 0, 0, 46);
}

QColor ThemeManager::mediaPlaceholderColor() const {
    if (m_themeMode == 0) return QColor("#DCDFE4");
    if (m_themeMode == 1 || m_isDarkMode) return cardBackgroundColor();
    return liftLightness(chatBackgroundColor(), -0.05);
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

namespace {

bool isKdeSession() {
    static const bool kde = []() {
        const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
        return desktop.contains(QLatin1String("kde")) || desktop.contains(QLatin1String("plasma"))
               || !qEnvironmentVariableIsEmpty("KDE_FULL_SESSION");
    }();
    return kde;
}

QString stripCssComments(const QString& input) {
    QString out;
    out.reserve(input.size());
    int i = 0;
    const int n = input.size();
    while (i < n) {
        if (i + 1 < n && input[i] == QLatin1Char('/') && input[i + 1] == QLatin1Char('*')) {
            const int end = input.indexOf(QLatin1String("*/"), i + 2);
            if (end < 0) break;
            i = end + 2;
            continue;
        }
        out.append(input[i]);
        ++i;
    }
    return out;
}

int parseCssColorChannel(const QString& token) {
    const QString t = token.trimmed();
    if (t.endsWith(QLatin1Char('%'))) {
        bool ok = false;
        const double pct = t.left(t.size() - 1).trimmed().toDouble(&ok);
        if (!ok || !std::isfinite(pct)) return -1;
        return std::clamp(int(std::lround(pct * 2.55)), 0, 255);
    }
    bool ok = false;
    const double val = t.toDouble(&ok);
    if (!ok || !std::isfinite(val)) return -1;
    return std::clamp(int(std::lround(val)), 0, 255);
}

int parseCssAlpha(const QString& token) {
    const QString t = token.trimmed();
    if (t.endsWith(QLatin1Char('%'))) {
        bool ok = false;
        const double pct = t.left(t.size() - 1).trimmed().toDouble(&ok);
        if (!ok || !std::isfinite(pct)) return -1;
        return std::clamp(int(std::lround(pct * 2.55)), 0, 255);
    }
    bool ok = false;
    const double val = t.toDouble(&ok);
    if (!ok || !std::isfinite(val)) return -1;
    return std::clamp(int(std::lround(val * 255.0)), 0, 255);
}

QColor parseCssColorValue(const QString& rawValue) {
    const QString v = rawValue.trimmed();
    if (v.isEmpty()) return {};
    if (v.startsWith(QLatin1Char('#'))) {
        const QString hex = v.mid(1);
        auto parseHexByte = [](const QString& s, int pos, bool* ok) -> int {
            return s.mid(pos, 2).toInt(ok, 16);
        };
        auto parseHexNibble = [](const QChar ch, bool* ok) -> int {
            const int n = QString(ch).toInt(ok, 16);
            return n * 17;
        };
        if (hex.size() == 3 || hex.size() == 4) {
            bool okR = false, okG = false, okB = false, okA = true;
            const int r = parseHexNibble(hex[0], &okR);
            const int g = parseHexNibble(hex[1], &okG);
            const int b = parseHexNibble(hex[2], &okB);
            const int a = hex.size() == 4 ? parseHexNibble(hex[3], &okA) : 255;
            if (okR && okG && okB && okA) return QColor(r, g, b, a);
            return {};
        }
        if (hex.size() == 6 || hex.size() == 8) {
            bool okR = false, okG = false, okB = false, okA = true;
            const int r = parseHexByte(hex, 0, &okR);
            const int g = parseHexByte(hex, 2, &okG);
            const int b = parseHexByte(hex, 4, &okB);
            const int a = hex.size() == 8 ? parseHexByte(hex, 6, &okA) : 255;
            if (okR && okG && okB && okA) return QColor(r, g, b, a);
            return {};
        }
        return {};
    }

    const QString lower = v.toLower();
    const bool isRgba = lower.startsWith(QLatin1String("rgba("));
    const bool isRgb = lower.startsWith(QLatin1String("rgb("));
    if ((isRgb || isRgba) && v.endsWith(QLatin1Char(')'))) {
        const int open = v.indexOf(QLatin1Char('('));
        const QString inner = v.mid(open + 1, v.size() - open - 2).trimmed();
        QStringList parts;
        QString alphaStr;
        if (inner.contains(QLatin1Char(','))) {
            parts = inner.split(QLatin1Char(','), Qt::SkipEmptyParts);
            if (parts.size() == 4) alphaStr = parts.takeLast();
        } else {
            const int slash = inner.indexOf(QLatin1Char('/'));
            const QString rgbPart = slash >= 0 ? inner.left(slash) : inner;
            if (slash >= 0) alphaStr = inner.mid(slash + 1);
            parts = rgbPart.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        }
        if (parts.size() != 3) return {};
        const int r = parseCssColorChannel(parts[0]);
        const int g = parseCssColorChannel(parts[1]);
        const int b = parseCssColorChannel(parts[2]);
        const int a = alphaStr.isEmpty() ? 255 : parseCssAlpha(alphaStr);
        if (r < 0 || g < 0 || b < 0 || a < 0) return {};
        return QColor(r, g, b, a);
    }
    return {};
}

QColor resolveCssDefineColor(const QHash<QString, QString>& defs, const QString& key) {
    QString val = defs.value(key);
    for (int hop = 0; hop < 4 && val.startsWith(QLatin1Char('@')); ++hop) {
        val = defs.value(val.mid(1).trimmed().toLower());
    }
    return parseCssColorValue(val);
}

QColor firstValidCssColor(const QHash<QString, QString>& defs, std::initializer_list<const char*> keys) {
    for (const char* k : keys) {
        const QColor c = resolveCssDefineColor(defs, QString::fromLatin1(k));
        if (c.isValid()) return c;
    }
    return {};
}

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

}

void ThemeManager::initSystemThemeDetection() {
    detectGnomeOrPortalTheme();
    detectGtkTheme();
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
    if (m_isGtkEnv && !isKdeSession()) watchGtkConfigs();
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
    bool fromGtkCss = false;
    if (!next.isValid() && (m_isGtkEnv || m_gtkCssRoles.valid) && !isKdeSession() && m_gtkCssAccent.isValid()) {
        next = m_gtkCssAccent;
        fromGtkCss = true;
    }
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
    if (next.isValid()) {
        m_accentFromGtkCss = fromGtkCss;
        if (next != m_systemAccentColor) {
            m_systemAccentColor = next;
            emit systemAccentColorChanged(m_systemAccentColor);
            if (m_themeMode == 2) {
                emit themeColorsChanged();
            }
        }
    } else if (m_accentFromGtkCss) {
        m_accentFromGtkCss = false;
        if (m_systemAccentColor.isValid()) {
            m_systemAccentColor = QColor();
            emit systemAccentColorChanged(m_systemAccentColor);
            if (m_themeMode == 2) {
                emit themeColorsChanged();
            }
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
            AppSettings::setValue("appearance/cachedAccentColor", detectedAccent.name());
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
    if (winBg.isValid() || winFg.isValid() || viewBg.isValid() || viewAlt.isValid() || viewMuted.isValid()) {
        m_hasExplicitSystemPalette = true;
    }
    if (known) {
        m_systemIsDark = dark;
        AppSettings::setValue("appearance/cachedSystemDark", m_systemIsDark);
        if (m_themeMode == 2) setDarkMode(m_systemIsDark);
    }
    if (m_themeMode == 2) {
        syncApplicationPalette();
        emit themeColorsChanged();
    }
}

void ThemeManager::applyPortalDarkMode(bool dark) {
    m_systemIsDark = dark;
    AppSettings::setValue("appearance/cachedSystemDark", m_systemIsDark);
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
    if (!words.isEmpty()) {
        QString sizeToken = words.last();
        if (sizeToken.endsWith(QLatin1String("pt"), Qt::CaseInsensitive)
            || sizeToken.endsWith(QLatin1String("px"), Qt::CaseInsensitive)) {
            sizeToken.chop(2);
        }
        bool sizeOk = false;
        sizeToken.toDouble(&sizeOk);
        if (sizeOk) words.removeLast();
    }
    static const QStringList kStyleWords{
        "thin", "hairline", "extralight", "ultralight", "light", "semilight", "book", "regular", "normal", "medium",
        "semibold", "demibold", "bold", "extrabold", "ultrabold", "heavy", "black", "italic", "oblique",
        "condensed", "semicondensed", "extracondensed", "expanded"};
    while (words.size() > 1 && kStyleWords.contains(words.last().toLower())) words.removeLast();
    return words.join(' ');
}

namespace {

QString readKdeFontSpec() {
    QFile kdeGlobals(kdeGlobalsPath());
    if (!kdeGlobals.open(QIODevice::ReadOnly)) return QString();
    return kdeValue(kdeGlobals.readAll(), QStringLiteral("General"), QStringLiteral("font"));
}

QString readGtkIniValue(const QString& key) {
    for (const QString& dir : gtkConfigDirs()) {
        const QByteArray raw = readBoundedFile(dir + QStringLiteral("/settings.ini"), 64 * 1024);
        if (raw.isEmpty()) continue;
        const QString val = gtkSettingsIniValue(raw, key);
        if (!val.isEmpty()) return val;
    }
    return {};
}

QString pickUiFont(const QStringList& specs) {
    const QString chosen = ThemeManager::chooseUiFont(specs, &ThemeManager::isUsableUiFamily,
                                                      ThemeManager::fallbackUiFamily());
    const QString installed = ThemeManager::installedFamilyName(chosen);
    return installed.isEmpty() ? chosen : installed;
}

}

ThemeManager::GtkCssColors ThemeManager::gtkColorsFromCss(const QByteArray& content) {
    GtkCssColors out;
    if (content.isEmpty()) return out;
    const QString clean = stripCssComments(QString::fromUtf8(content));
    QHash<QString, QString> defs;
    static const QRegularExpression kDefineRe(
        QStringLiteral("@define-color\\s+([A-Za-z0-9_-]+)\\s+([^;]+);"),
        QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatchIterator it = kDefineRe.globalMatch(clean);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        defs.insert(m.captured(1).trimmed().toLower(), m.captured(2).trimmed());
    }
    if (defs.isEmpty()) return out;

    auto sanitizeSurface = [](QColor c) -> QColor {
        if (!c.isValid() || c.alpha() < 128) return {};
        c.setAlpha(255);
        return c;
    };

    out.windowBg = sanitizeSurface(firstValidCssColor(defs, {"window_bg_color", "theme_bg_color"}));
    out.viewBg = sanitizeSurface(firstValidCssColor(defs, {"view_bg_color", "theme_base_color"}));
    out.headerbarBg = sanitizeSurface(firstValidCssColor(defs, {"headerbar_bg_color"}));

    const QColor backdrop = out.windowBg.isValid() ? out.windowBg : out.headerbarBg;
    out.windowFg = firstValidCssColor(defs, {"window_fg_color", "theme_fg_color"});
    if (out.windowFg.isValid()) {
        if (out.windowFg.alpha() < 255) {
            if (backdrop.isValid()) out.windowFg = compositeOver(out.windowFg, backdrop);
            else if (out.windowFg.alpha() < 128) out.windowFg = QColor();
            else out.windowFg.setAlpha(255);
        }
    }

    out.cardBg = firstValidCssColor(defs, {"card_bg_color"});
    if (out.cardBg.isValid() && out.cardBg.alpha() < 255) {
        if (out.cardBg.alpha() >= 16 && backdrop.isValid()) {
            out.cardBg = compositeOver(out.cardBg, backdrop);
        } else if (out.cardBg.alpha() >= 128) {
            out.cardBg.setAlpha(255);
        } else {
            out.cardBg = QColor();
        }
    }

    out.accentBg = sanitizeSurface(firstValidCssColor(defs, {"accent_bg_color", "accent_color", "theme_selected_bg_color"}));
    if (out.accentBg.isValid()) {
        const double l = oklabLightness(out.accentBg);
        if (l < 0.15 || l > 0.92) out.accentBg = QColor();
    }
    return out;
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

void ThemeManager::applyGtkCssColors(const GtkCssColors& colors) {
    m_gtkCssRoles = {};
    m_gtkCssAccent = colors.accentBg;

    const QColor win = colors.windowBg.isValid() ? colors.windowBg : colors.headerbarBg;
    if (win.isValid()) {
        m_gtkCssRoles.window = win;
        m_gtkCssRoles.windowText = colors.windowFg;
        m_gtkCssRoles.base = colors.viewBg.isValid() ? colors.viewBg : win;
        m_gtkCssRoles.alternateBase = colors.cardBg.isValid()
                                          ? colors.cardBg
                                          : (colors.headerbarBg.isValid() && colors.headerbarBg != win
                                                 ? colors.headerbarBg
                                                 : QColor());
        m_gtkCssRoles.dark = 0.299 * win.red() + 0.587 * win.green() + 0.114 * win.blue() < 128.0;
        m_gtkCssRoles.valid = true;
    }

    if (!colors.accentBg.isValid() && m_accentFromGtkCss) {
        m_accentFromGtkCss = false;
        if (m_systemAccentColor.isValid()) {
            m_systemAccentColor = QColor();
            emit systemAccentColorChanged(m_systemAccentColor);
        }
    }

    if (m_themeMode == 2) {
        syncApplicationPalette();
        emit themeColorsChanged();
    }
}

void ThemeManager::detectGtkTheme() {
    if (!m_isGtkEnv || isKdeSession()) return;
    GtkCssColors merged;
    for (const QString& dir : gtkConfigDirs()) {
        const QByteArray raw = readBoundedFile(dir + QStringLiteral("/gtk.css"), 256 * 1024);
        if (raw.isEmpty()) continue;
        const GtkCssColors parsed = gtkColorsFromCss(raw);
        if (!merged.windowBg.isValid() && parsed.windowBg.isValid()) merged.windowBg = parsed.windowBg;
        if (!merged.windowFg.isValid() && parsed.windowFg.isValid()) merged.windowFg = parsed.windowFg;
        if (!merged.viewBg.isValid() && parsed.viewBg.isValid()) merged.viewBg = parsed.viewBg;
        if (!merged.cardBg.isValid() && parsed.cardBg.isValid()) merged.cardBg = parsed.cardBg;
        if (!merged.headerbarBg.isValid() && parsed.headerbarBg.isValid()) merged.headerbarBg = parsed.headerbarBg;
        if (!merged.accentBg.isValid() && parsed.accentBg.isValid()) merged.accentBg = parsed.accentBg;
    }
    applyGtkCssColors(merged);
}

void ThemeManager::watchGtkConfigs() {
    const QStringList dirs = gtkConfigDirs();
    QStringList watchPaths;
    for (const QString& dir : dirs) {
        if (QDir(dir).exists()) watchPaths << dir;
        for (const QString& name : {QStringLiteral("/settings.ini"), QStringLiteral("/gtk.css")}) {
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
                for (const QString& name : {QStringLiteral("/settings.ini"), QStringLiteral("/gtk.css")}) {
                    const QString filePath = dir + name;
                    if (QFile::exists(filePath) && !m_gtkWatcher->files().contains(filePath)) {
                        m_gtkWatcher->addPath(filePath);
                    }
                }
            }
            detectGtkTheme();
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
    QDBusMessage msg = QDBusMessage::createMethodCall(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.Settings",
        "Read"
    );
    msg << "org.gnome.desktop.wm.preferences" << "button-layout";

    QDBusPendingCall pending = QDBusConnection::sessionBus().asyncCall(msg, 3000);
    auto* watcher = new QDBusPendingCallWatcher(pending, this);
    QPointer<ThemeManager> self(this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [self, watcher]() {
        watcher->deleteLater();
        if (!self) return;
        QString spec;
        QDBusPendingReply<QDBusVariant> reply = *watcher;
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

QString ThemeManager::resolveFontSpecForTesting(const QString& spec) {
    return pickUiFont({spec});
}

void ThemeManager::setGtkCssForTesting(const QByteArray& css) {
    applyGtkCssColors(gtkColorsFromCss(css));
    applySystemAccentColor(QColor());
}

void ThemeManager::setWindowButtonLayoutForTesting(const QString& spec) {
    applyWindowButtonLayout(spec, false);
}

void ThemeManager::applyDetectedFont(const QString& family) {
    if (family.isEmpty()) return;
    AppSettings::Scope settings;
    if (isUsableUiFamily(family)) settings.setValue("appearance/cachedDesktopFont", family);
    else settings.remove("appearance/cachedDesktopFont");
    if (m_desktopFontFamily != family) {
        m_desktopFontFamily = family;
        emit desktopFontFamilyChanged();
    }
    if (followsDesktopFont()) setSystemFontFamily(family);
}

void ThemeManager::applyFontChoice() {
    QString family;
    if (followsDesktopFont()) family = m_desktopFontFamily;
    else if (!m_fontChoice.isEmpty() && isUsableUiFamily(m_fontChoice)) family = installedFamilyName(m_fontChoice);
    if (family.isEmpty()) family = fallbackUiFamily();
    setSystemFontFamily(family);
}

void ThemeManager::setFontChoice(const QString& choice) {
    const QString value = choice.trimmed();
    if (value == m_fontChoice) return;
    m_fontChoice = value;
    AppSettings::Scope settings;
    if (value.isEmpty()) settings.remove("appearance/fontFamily");
    else settings.setValue("appearance/fontFamily", value);
    emit fontChoiceChanged();
    applyFontChoice();
}

QString ThemeManager::baseFontFamily(const QString& family, const QStringList& installed) {
    static const QSet<QString> kVariantWords{
        "thin", "hairline", "extralight", "ultralight", "light", "semilight", "demilight", "book", "regular",
        "normal", "medium", "semibold", "demibold", "bold", "extrabold", "ultrabold", "heavy", "black",
        "extrablack", "ultrablack", "condensed", "semicondensed", "extracondensed", "ultracondensed", "narrow",
        "expanded", "semiexpanded", "extraexpanded", "wide", "extra", "ultra", "semi", "demi"};
    QStringList words = family.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QString base = family;
    while (words.size() > 1 && kVariantWords.contains(words.last().toLower())) {
        words.removeLast();
        const QString candidate = words.join(QLatin1Char(' '));
        if (installed.contains(candidate, Qt::CaseInsensitive)) base = candidate;
    }
    return base;
}

QStringList ThemeManager::availableFontFamilies() {
    if (!m_availableFontFamilies.isEmpty()) return m_availableFontFamilies;
    const QString defaultFamily = fallbackUiFamily();
    QStringList installed;
    for (const QString& entry : QFontDatabase::families()) {
        if (QFontDatabase::isPrivateFamily(entry)) continue;
        QString name = entry;
        const int bracket = name.indexOf(QLatin1String(" ["));
        if (bracket > 0) name.truncate(bracket);
        if (!name.startsWith(QLatin1Char('.')) && !installed.contains(name, Qt::CaseInsensitive)) installed << name;
    }
    static const QSet<QString> kGenericAliases{"sans", "sans serif", "sans-serif", "serif", "monospace", "mono",
                                               "system-ui", "cursive", "fantasy", "emoji", "math"};
    QStringList out;
    for (const QString& name : installed) {
        if (name.compare(defaultFamily, Qt::CaseInsensitive) == 0 || kGenericAliases.contains(name.toLower())) continue;
        if (baseFontFamily(name, installed).compare(name, Qt::CaseInsensitive) != 0) continue;
        if (isEmojiOrSymbolFamily(name)) continue;
        const QList<QFontDatabase::WritingSystem> systems = QFontDatabase::writingSystems(name);
        if (!systems.contains(QFontDatabase::Vietnamese)) {
            if (!systems.contains(QFontDatabase::Latin)) continue;
            const bool cjk = systems.contains(QFontDatabase::SimplifiedChinese)
                             || systems.contains(QFontDatabase::TraditionalChinese)
                             || systems.contains(QFontDatabase::Japanese) || systems.contains(QFontDatabase::Korean);
            if (cjk || !isUsableUiFamily(name)) continue;
        }
        out << name;
    }
    std::sort(out.begin(), out.end(), [](const QString& a, const QString& b) {
        return QString::compare(a, b, Qt::CaseInsensitive) < 0;
    });
    m_availableFontFamilies = out;
    return m_availableFontFamilies;
}

void ThemeManager::detectSystemFont() {
    const QString kdeSpec = readKdeFontSpec();
    if (isKdeSession()) {
        applyDetectedFont(pickUiFont({kdeSpec}));
        return;
    }
    const QString gtkSpec = readGtkIniValue(QStringLiteral("gtk-font-name"));
    if (m_desktopFontFamily.isEmpty() || !isUsableUiFamily(m_desktopFontFamily)) {
        applyDetectedFont(pickUiFont({gtkSpec, kdeSpec}));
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
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [self, watcher, gtkSpec, kdeSpec]() {
        watcher->deleteLater();
        if (!self) return;
        QString portalSpec;
        QDBusPendingReply<QDBusVariant> reply = *watcher;
        if (reply.isValid()) portalSpec = unwrapDbusVariant(reply.value().variant()).toString();
        self->applyDetectedFont(pickUiFont({portalSpec, gtkSpec, kdeSpec}));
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
                AppSettings::setValue("appearance/cachedAccentColor", detectedAccent.name());
                applySystemAccentColor(detectedAccent);
                return;
            }
        }
        detectSystemAccentColor();
    } else if (key == QLatin1String("font-name")) {
        if (raw.isValid() && !isKdeSession()) {
            const QString spec = unwrapDbusVariant(raw).toString();
            applyDetectedFont(pickUiFont({spec, readGtkIniValue(QStringLiteral("gtk-font-name"))}));
            return;
        }
        detectSystemFont();
    } else if (key == QLatin1String("button-layout")) {
        if (raw.isValid()) {
            const QString spec = unwrapDbusVariant(raw).toString().trimmed();
            if (!spec.isEmpty()) {
                applyWindowButtonLayout(spec, true);
                return;
            }
        }
        detectWindowButtonLayout();
    } else if (ns == QLatin1String("org.freedesktop.appearance")) {
        detectGnomeOrPortalTheme();
        detectSystemAccentColor();
    } else if (ns == QLatin1String("org.gnome.desktop.interface")) {
        detectGnomeOrPortalTheme();
        detectSystemFont();
    } else if (ns == QLatin1String("org.gnome.desktop.wm.preferences")) {
        detectWindowButtonLayout();
    }
}

}
