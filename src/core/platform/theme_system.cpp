#include "theme_manager.h"
#include "theme_system_p.h"
#include "base/app_settings.h"

#include <QPalette>
#include <QSet>
#include <QVariant>

#include <cmath>

namespace Zalos::Core::Platform {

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

QStringList gtkSettingsLines(const QByteArray& content) {
    QStringList entries;
    const QStringList lines = QString::fromUtf8(content).split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char(';'))
            || line.startsWith(QLatin1Char('[')) || line.indexOf(QLatin1Char('=')) <= 0) {
            continue;
        }
        entries.append(line);
    }
    return entries;
}

}

namespace ThemeDetail {

QString gtkSettingsIniValue(const QByteArray& content, const QString& targetKey) {
    const QStringList lines = gtkSettingsLines(content);
    for (const QString& line : lines) {
        const qsizetype eq = line.indexOf(QLatin1Char('='));
        if (line.left(eq).trimmed() == targetKey) return stripMatchingQuotes(line.mid(eq + 1));
    }
    return {};
}

QHash<QString, QString> parseKdeGlobals(const QByteArray& content) {
    QHash<QString, QString> values;
    QString current;
    const QStringList lines = QString::fromUtf8(content).split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            current = line.mid(1, line.size() - 2);
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0 || current.isEmpty()) continue;
        const QString key = current + QLatin1Char('\0') + line.left(eq).trimmed();
        if (!values.contains(key)) values.insert(key, line.mid(eq + 1).trimmed());
    }
    return values;
}

QString kdeLookup(const QHash<QString, QString>& map, const QString& group, const QString& key) {
    return map.value(group + QLatin1Char('\0') + key);
}

QString kdeValue(const QByteArray& content, const QString& group, const QString& key) {
    return kdeLookup(parseKdeGlobals(content), group, key);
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

using ThemeDetail::gtkSettingsIniValue;
using ThemeDetail::kdeRgb;
using ThemeDetail::kdeValue;
using ThemeDetail::plainPortalValue;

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

bool ThemeManager::gtkDarkFromSettingsIni(const QByteArray& content, bool* known) {
    if (known) *known = false;
    bool hasSetting = false;
    bool preferDark = false;
    bool hasPreferDark = false;
    bool themeDark = false;
    const QStringList lines = gtkSettingsLines(content);
    for (const QString& line : lines) {
        const qsizetype eq = line.indexOf(QLatin1Char('='));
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

bool ThemeManager::portalColorSchemeFromVariant(const QVariant& raw, bool* known) {
    if (known) *known = false;
    const QVariant v = plainPortalValue(raw);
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
    const QVariant v = plainPortalValue(raw);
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

void ThemeManager::applyPortalDarkMode(bool dark) {
    m_systemIsDark = dark;
    AppSettings::setValue("appearance/cachedSystemDark", m_systemIsDark);
    if (m_themeMode == 2) setDarkMode(m_systemIsDark);
    refreshSystemPreview();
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

void ThemeManager::setWindowButtonLayoutForTesting(const QString& spec) {
    applyWindowButtonLayout(spec, false);
}

}
