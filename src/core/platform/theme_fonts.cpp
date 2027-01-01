#include "theme_manager.h"
#include "theme_manager_p.h"
#include "type_scale.h"
#include "base/app_settings.h"

#include <QGuiApplication>
#include <QFont>
#include <QFontDatabase>
#include <QRawFont>
#include <QFileInfo>
#include <QCoreApplication>
#include <QStandardPaths>

#include <cmath>
#include <QSet>
#include <algorithm>

namespace Zalos::Core::Platform {

namespace {

QString& cachedEmojiFallbackFamily() {
    static QString family;
    return family;
}

const QSet<QString>& variantWords() {
    static const QSet<QString> words{
        "thin", "hairline", "extralight", "ultralight", "light", "semilight", "demilight", "book", "regular",
        "normal", "medium", "semibold", "demibold", "bold", "extrabold", "ultrabold", "heavy", "black",
        "extrablack", "ultrablack", "condensed", "semicondensed", "extracondensed", "ultracondensed", "narrow",
        "expanded", "semiexpanded", "extraexpanded", "wide", "extra", "ultra", "semi", "demi"};
    return words;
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
    return findBundledFontPath(QStringLiteral("TwemojiMozilla.ttf"));
}

}

namespace ThemeDetail {

QString pickUiFont(const QStringList& specs) {
    const QString chosen = ThemeManager::chooseUiFont(specs, &ThemeManager::isUsableUiFamily,
                                                      ThemeManager::fallbackUiFamily());
    const QString installed = ThemeManager::installedFamilyName(chosen);
    return installed.isEmpty() ? chosen : installed;
}

}

using ThemeDetail::pickUiFont;

QString ThemeManager::appFontFamily() const {
    return QGuiApplication::font().family();
}

void ThemeManager::setSystemFontFamily(const QString& family) {
    if (m_systemFontFamily != family && !family.isEmpty()) {
        m_systemFontFamily = family;
        applyEmojiFallbackToFamily(m_systemFontFamily);
        const QString fallback = fallbackUiFamily();
        QStringList families{m_systemFontFamily};
        if (!fallback.isEmpty() && fallback.compare(m_systemFontFamily, Qt::CaseInsensitive) != 0) families << fallback;
        QFont font(families);
        font.setPixelSize(textSize(TextRole::Body).px);
        font.setHintingPreference(QFont::PreferVerticalHinting);
        QGuiApplication::setFont(font);
        emit systemFontFamilyChanged(m_systemFontFamily);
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

static bool supportsVietnameseLatin(const QString& name) {
    QFont probe(name);
    probe.setStyleStrategy(QFont::NoFontMerging);
    const QRawFont raw = QRawFont::fromFont(probe);
    if (!raw.isValid()) return false;
    for (const char16_t c : {u'a', u'\u1EA1', u'\u01B0', u'\u01A1', u'\u0111', u'\u1EC5'}) {
        if (!raw.supportsCharacter(QChar(c))) return false;
    }
    return true;
}

bool ThemeManager::isUsableUiFamily(const QString& family) {
    const QString name = installedFamilyName(family);
    if (name.isEmpty() || isEmojiOrSymbolFamily(name)) return false;
    return supportsVietnameseLatin(name);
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
    for (const QLatin1String file : {QLatin1String("NotoSans-VF.ttf"), QLatin1String("NotoSans-Medium.ttf"),
                                     QLatin1String("NotoSans-SemiBold.ttf"), QLatin1String("NotoSans-Bold.ttf")}) {
        const QString path = findBundledFontPath(file);
        const int id = path.isEmpty() ? -1 : QFontDatabase::addApplicationFont(path);
        const QStringList families = id >= 0 ? QFontDatabase::applicationFontFamilies(id) : QStringList();
        if (family.isEmpty() && !families.isEmpty()) family = families.first();
    }
    if (!family.isEmpty()) return family;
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
        const double sizeValue = sizeToken.toDouble(&sizeOk);
        if (sizeOk && std::isfinite(sizeValue)) words.removeLast();
    }
    static const QStringList kStyleWords{
        "thin", "hairline", "extralight", "ultralight", "light", "semilight", "book", "regular", "normal", "medium",
        "semibold", "demibold", "bold", "extrabold", "ultrabold", "heavy", "black", "italic", "oblique",
        "condensed", "semicondensed", "extracondensed", "expanded"};
    while (words.size() > 1 && kStyleWords.contains(words.last().toLower())) words.removeLast();
    return words.join(' ');
}

QString ThemeManager::resolveFontSpecForTesting(const QString& spec) {
    return pickUiFont({spec});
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
    QSet<QString> installedLower;
    installedLower.reserve(installed.size());
    for (const QString& name : installed) installedLower.insert(name.toLower());
    QStringList words = family.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QString base = family;
    while (words.size() > 1 && variantWords().contains(words.last().toLower())) {
        words.removeLast();
        const QString candidate = words.join(QLatin1Char(' '));
        if (installedLower.contains(candidate.toLower())) base = candidate;
    }
    return base;
}

QStringList ThemeManager::availableFontFamilies() {
    if (!m_availableFontFamilies.isEmpty()) return m_availableFontFamilies;
    const QString defaultFamily = fallbackUiFamily();
    QStringList installed;
    QSet<QString> installedLower;
    const QStringList families = QFontDatabase::families();
    installed.reserve(families.size());
    installedLower.reserve(families.size());
    for (const QString& entry : families) {
        if (QFontDatabase::isPrivateFamily(entry)) continue;
        QString name = entry;
        const int bracket = name.indexOf(QLatin1String(" ["));
        if (bracket > 0) name.truncate(bracket);
        const QString lower = name.toLower();
        if (!name.startsWith(QLatin1Char('.')) && !installedLower.contains(lower)) {
            installedLower.insert(lower);
            installed << name;
        }
    }
    const auto isBaseFamily = [&installedLower](const QString& family) {
        QStringList words = family.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        while (words.size() > 1 && variantWords().contains(words.last().toLower())) {
            words.removeLast();
            if (installedLower.contains(words.join(QLatin1Char(' ')).toLower())) return false;
        }
        return true;
    };
    static const QSet<QString> kGenericAliases{"sans", "sans serif", "sans-serif", "serif", "monospace", "mono",
                                               "system-ui", "cursive", "fantasy", "emoji", "math"};
    QStringList out;
    for (const QString& name : installed) {
        if (name.compare(defaultFamily, Qt::CaseInsensitive) == 0 || kGenericAliases.contains(name.toLower())) continue;
        if (!isBaseFamily(name)) continue;
        if (isEmojiOrSymbolFamily(name)) continue;
        const QList<QFontDatabase::WritingSystem> systems = QFontDatabase::writingSystems(name);
        if (!systems.contains(QFontDatabase::Vietnamese)) {
            if (!systems.contains(QFontDatabase::Latin)) continue;
            const bool cjk = systems.contains(QFontDatabase::SimplifiedChinese)
                             || systems.contains(QFontDatabase::TraditionalChinese)
                             || systems.contains(QFontDatabase::Japanese) || systems.contains(QFontDatabase::Korean);
            if (cjk || !supportsVietnameseLatin(name)) continue;
        }
        out << name;
    }
    std::sort(out.begin(), out.end(), [](const QString& a, const QString& b) {
        return QString::compare(a, b, Qt::CaseInsensitive) < 0;
    });
    m_availableFontFamilies = out;
    return m_availableFontFamilies;
}

}
