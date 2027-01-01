// SPDX-License-Identifier: MIT
#include <QTest>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QDirIterator>
#include <QFile>
#include <QHash>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>

#include <algorithm>
#include <functional>

namespace {

const QString kBareControls = QStringLiteral(
    "Button|TextField|ComboBox|TextArea|Switch|CheckBox|RadioButton|SpinBox|Slider|ToolButton|RoundButton|"
    "ScrollView|ScrollBar|Popup|Dialog|ToolTip|BusyIndicator|ProgressBar|ItemDelegate|TabBar|TabButton|Drawer|Page");

QStringList readLines(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
}

QStringList blockFrom(const QStringList& lines, int start) {
    int depth = 0;
    QStringList out;
    for (int j = start; j < lines.size(); ++j) {
        depth += lines[j].count(QLatin1Char('{')) - lines[j].count(QLatin1Char('}'));
        out << lines[j];
        if (depth <= 0 && j > start) break;
    }
    return out;
}

QStringList qmlFiles(const QString& dir) {
    QStringList out;
    QDirIterator it(dir, {QStringLiteral("*.qml")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) out << it.next().mid(dir.size() + 1);
    out.sort();
    return out;
}

}

class TestQmlGates : public QObject {
    Q_OBJECT

private slots:
    void qmlStyle();
    void qmlAotCoverage();
    void startupModules();
    void cppInvariants();
    void coreLayers();
    void textInvariants();
    void uiVisualDiff();
};

void TestQmlGates::qmlStyle() {
    const QString qmlDir = QStringLiteral(ZALOS_SOURCE_DIR) + QStringLiteral("/src/qml");
    const QStringList iconLines = readLines(QStringLiteral(ZALOS_SOURCE_DIR "/src/core/platform/icon_paths.cpp"));
    QVERIFY2(!iconLines.isEmpty(), "src/core/platform/icon_paths.cpp not readable");

    QSet<QString> icons{QStringLiteral("dot")};
    const QRegularExpression caseRe(QStringLiteral(R"re(^\s*\{"([a-z_0-9]+)", )re"));
    for (const QString& line : iconLines) {
        for (auto it = caseRe.globalMatch(line); it.hasNext();) icons.insert(it.next().captured(1));
    }

    const QRegularExpression bareControl(QStringLiteral(R"re(^\s*()re") + kBareControls + QStringLiteral(R"re()\s*\{)re"));
    const QRegularExpression zIcon(QStringLiteral(R"re(\bZIcon\b)re"));
    const QRegularExpression zIconOpen(QStringLiteral(R"re(\bZIcon\s*\{)re"));
    const QRegularExpression iconProp(QStringLiteral(R"re(^\s*(name|iconName|icon|glyph)\s*:)re"));
    const QRegularExpression iconAssign(QStringLiteral(R"re(\b(name|iconName|icon|glyph)\s*:\s*([^;}\n]+))re"));
    const QRegularExpression stringCompare(QStringLiteral(R"re([!=]==\s*"[^"]*")re"));
    const QRegularExpression quotedIcon(QStringLiteral(R"re("([a-z_0-9]+)")re"));
    const QRegularExpression zaloBlueLight(QStringLiteral(R"re(^\s*color:.*zaloBlueLight)re"));
    const QRegularExpression zaloBlueColor(QStringLiteral(R"re((?<!border\.)color:\s*Theme\.zaloBlue\s*(\}|$))re"));
    const QRegularExpression shortcut(QStringLiteral(R"re(\bsequence:\s*"([^"]+)")re"));
    const QRegularExpression hoverEnd(QStringLiteral(R"re(hoverColor|containsMouse|hovered)re"));
    const QRegularExpression colorBinding(QStringLiteral(R"re((?<![\w.])color:)re"));
    const QRegularExpression clearToken(QStringLiteral(R"re(ThemeManager\.(\w+)ClearColor\b)re"));
    const QRegularExpression colorToken(QStringLiteral(R"re(\b(?:ThemeManager|Theme)\.(\w+)\b|\b\w+\.(hover)Color\(\))re"));
    const QRegularExpression textSizeBinding(QStringLiteral(R"re(\b(?:font\.pixelSize|fontPx|\w+Px|\w*[pP]ixelSize|textSize|titleSize|fontSize):\s*([^;}]+))re"));
    const QRegularExpression textSizeSource(QStringLiteral(R"re(Theme\.font[A-Z]\w+|\b\w+\.(?:font\.pixelSize|textSize|titleSize|titlePixelSize|fontSize)\b)re"));
    const QRegularExpression textWeight(QStringLiteral(R"re(\bFont\.(?:Thin|ExtraLight|Light|Medium|Bold|ExtraBold|Black)\b|\bfont\.(?:bold|pointSize|pointSizeF|styleName|letterSpacing)\s*:)re"));
    const QRegularExpression inkProperty(QStringLiteral(R"re(\b(?:textColor|iconColor|titleColor):[^;}]*\bTheme\.(?:zaloBlue|badgeRed|onlineGreen)\b)re"));
    const QRegularExpression inkOpen(QStringLiteral(R"re(^(\s*)(?:[\w.]+:\s*)?(?:Text|ZText|ZTitle|ZLinkText|ZIcon)\s*\{)re"));
    const QRegularExpression fillColor(QStringLiteral(R"re(\bcolor:[^;}]*\bTheme\.(?:zaloBlue|badgeRed|onlineGreen)\b)re"));
    const QSet<QString> miniatureFiles{QStringLiteral("settings/SettingsChatPreview.qml"), QStringLiteral("settings/SettingsChatTab.qml")};
    const QRegularExpression roundedOpen(QStringLiteral(R"re(^\s*(?:[\w.]+:\s*)?ZRoundedImage\s*\{\s*$)re"));
    const QRegularExpression editOpen(QStringLiteral(R"re(^\s*(?:[\w.]+:\s*)?(TextEdit|TextInput|T\.TextField|T\.TextArea)\s*\{\s*$)re"));
    const QRegularExpression textOpen(QStringLiteral(R"re(^\s*(?:[\w.]+:\s*)?(Text|TextEdit|TextInput)\s*\{\s*$)re"));
    const QRegularExpression textBinding(QStringLiteral(R"re(^\s*text:\s*(.*)$)re"));
    const QRegularExpression bareMenu(QStringLiteral(R"re(^\s*(Menu|MenuItem|MenuSeparator)\s*\{)re"));
    const QRegularExpression staticText(QStringLiteral(R"re(^(I18n\.t\(.*\)|"[^"]*"|qsTr\(.*\))\s*$)re"));
    const QRegularExpression versionedImport(QStringLiteral(R"re(^import\s+Qt[A-Za-z.]+\s+[0-9])re"));
    const QRegularExpression bannedDialogRe(QStringLiteral(R"re(import\s+QtQuick\.Dialogs|\b(FileDialog|FolderDialog|MessageDialog)\b)re"));
    const QRegularExpression r18BanRe(QStringLiteral(R"re(qsTr\(|qsTranslate\(|qsTrId\(|console\.(log|debug|info|warn|error)\(|Qt\.callLater\(|font\.pointSize:|\bToolTip\.|\bmodel\.[a-zA-Z_])re"));
    const QRegularExpression sourceCompEffectRe(QStringLiteral(R"re(sourceComponent:.*\bZVideoView\b)re"));
    const QRegularExpression sectionPropRe(QStringLiteral(R"re(^\s*section\.property\s*:\s*(.+)$)re"));
    const QRegularExpression functionOpenRe(QStringLiteral(R"re(^(\s*)function\s+(\w+)\s*\()re"));
    constexpr qsizetype kMaxFunctionLines = 10;
    const QRegularExpression staticStringLitRe(QStringLiteral(R"re(^"[^"]*"$)re"));

    QStringList errors;
    for (const QString& name : qmlFiles(qmlDir)) {
        const QStringList lines = readLines(qmlDir + QLatin1Char('/') + name);
        const QString base = name.mid(name.lastIndexOf(QLatin1Char('/')) + 1);
        const QString fullText = lines.join(QLatin1Char('\n'));
        if (!fullText.contains(QStringLiteral("pragma ComponentBehavior: Bound")))
            errors << QStringLiteral("%1: R17 missing pragma ComponentBehavior: Bound").arg(name);
        for (int i = 0; i < lines.size(); ++i) {
            const QString& line = lines[i];
            const QString where = QStringLiteral("%1:%2").arg(name).arg(i + 1);

            if (line.trimmed().startsWith(QStringLiteral("import QtQuick.Controls"))
                || line.trimmed().startsWith(QStringLiteral("import QtQuick.Templates")))
                errors << QStringLiteral("%1: R14 QtQuick.Controls/Templates import (Z-kit is built on QtQuick)").arg(where);
            if (versionedImport.match(line.trimmed()).hasMatch() || bannedDialogRe.match(line).hasMatch())
                errors << QStringLiteral("%1: R16 versioned Qt import or banned QtQuick.Dialogs").arg(where);
            if (r18BanRe.match(line).hasMatch())
                errors << QStringLiteral("%1: R18 banned QML pattern").arg(where);
            if (line.trimmed().startsWith(QStringLiteral("import QtQuick.Effects")))
                errors << QStringLiteral("%1: R19 QtQuick.Effects import is banned").arg(where);
            if (line.trimmed().startsWith(QStringLiteral("import QtMultimedia")))
                errors << QStringLiteral("%1: R19 QtMultimedia import is banned").arg(where);
            if (sourceCompEffectRe.match(line).hasMatch())
                errors << QStringLiteral("%1: R19 sourceComponent loading Effects/Multimedia wrapper").arg(where);
            if (const QRegularExpressionMatch sp = sectionPropRe.match(line); sp.hasMatch()
                && !staticStringLitRe.match(sp.captured(1).trimmed()).hasMatch())
                errors << QStringLiteral("%1: R22 dynamic section.property binding (crashes ListView with reuseItems; keep static and hide section.delegate)").arg(where);
            if (const QRegularExpressionMatch fn = functionOpenRe.match(line);
                fn.hasMatch() && !line.trimmed().endsWith(QLatin1Char('}'))) {
                const QString closing = fn.captured(1) + QLatin1Char('}');
                qsizetype last = i + 1;
                while (last < lines.size() && !lines[last].startsWith(closing)) ++last;
                if (const qsizetype length = last - i + 1; length > kMaxFunctionLines)
                    errors << QStringLiteral("%1: R25 function %2 has %3 lines (over %4: move the logic to C++)")
                                  .arg(where, fn.captured(2)).arg(length).arg(kMaxFunctionLines);
            }
            const QRegularExpressionMatch control = bareControl.match(line);
            if (control.hasMatch() && !base.startsWith(QLatin1Char('Z'))) {
                bool hasBackground = false;
                for (const QString& l : blockFrom(lines, i)) hasBackground |= l.contains(QStringLiteral("background:"));
                if (!hasBackground)
                    errors << QStringLiteral("%1: R1 bare %2 (use ZButton/ZTextField/ZComboBox/ZSwitch/ZCheckBox/ZRadio)")
                                  .arg(where, control.captured(1));
            }

            if (zaloBlueLight.match(line).hasMatch()) {
                const QStringList blk = blockFrom(lines, i);
                for (int k = 1; k < blk.size(); ++k) {
                    if (zaloBlueColor.match(blk[k]).hasMatch())
                        errors << QStringLiteral("%1:%2: R2 Theme.zaloBlue on a zaloBlueLight background (use Theme.zaloBlueTonalText)")
                                      .arg(name).arg(i + k + 1);
                }
            }

            if (zIcon.match(line).hasMatch() || iconProp.match(line).hasMatch()) {
                bool inIcon = zIcon.match(line).hasMatch();
                for (int k = qMax(0, i - 3); k < i && !inIcon; ++k) inIcon = zIconOpen.match(lines[k]).hasMatch();
                for (auto it = iconAssign.globalMatch(line); it.hasNext();) {
                    const QRegularExpressionMatch assign = it.next();
                    const QString prop = assign.captured(1);
                    if (prop == QLatin1String("name") && !inIcon) continue;
                    QString value = assign.captured(2);
                    value.remove(stringCompare);
                    for (auto lit = quotedIcon.globalMatch(value); lit.hasNext();) {
                        const QString literal = lit.next().captured(1);
                        if (!icons.contains(literal))
                            errors << QStringLiteral("%1: R3 unknown icon \"%2\" (ZIcon draws: see its case list)").arg(where, literal);
                    }
                }
            }

            const QRegularExpressionMatch sequence = shortcut.match(line);
            if (sequence.hasMatch() && sequence.captured(1) != QLatin1String("Esc"))
                errors << QStringLiteral("%1: R4 literal shortcut \"%2\" (add it to ShortcutMap)").arg(where, sequence.captured(1));

            if (line.contains(QStringLiteral("\"transparent\"")) && line.contains(QLatin1Char('?')) && hoverEnd.match(line).hasMatch())
                errors << QStringLiteral("%1: R5 \"transparent\" as a hover end (use ThemeManager.hoverClearColor)").arg(where);

            if (colorBinding.match(line).hasMatch()) {
                QString expr = line;
                int last = i;
                while (last + 1 < lines.size() && last - i < 8) {
                    const QString prev = lines[last].trimmed();
                    const QString next = lines[last + 1].trimmed();
                    if (!prev.endsWith(QLatin1Char('?')) && !next.startsWith(QLatin1Char('?')) && !next.startsWith(QLatin1Char(':')))
                        break;
                    expr += QLatin1Char(' ') + lines[++last];
                }
                if (last > i && expr.contains(QStringLiteral("\"transparent\"")) && hoverEnd.match(expr).hasMatch())
                    errors << QStringLiteral("%1: R5 multi-line \"transparent\" as a hover end (use ThemeManager.hoverClearColor)").arg(where);
                if (const QRegularExpressionMatch cm = clearToken.match(expr); cm.hasMatch()) {
                    bool animated = false;
                    for (int k = last + 1; k < lines.size() && k <= last + 3 && !animated; ++k)
                        animated = lines[k].contains(QStringLiteral("Behavior on color"));
                    const QString pair = cm.captured(1);
                    QString foreign;
                    for (auto it = colorToken.globalMatch(expr); animated && it.hasNext() && foreign.isEmpty();) {
                        const QRegularExpressionMatch t = it.next();
                        const QString name = t.captured(1).isEmpty() ? t.captured(2) + QStringLiteral("Color") : t.captured(1);
                        if (name != pair + QStringLiteral("Color") && name != pair + QStringLiteral("ClearColor")) foreign = name;
                    }
                    if (!foreign.isEmpty())
                        errors << QStringLiteral("%1: R15 animated color mixes %2 with %3ClearColor (layer the states and animate opacity)").arg(where, foreign, pair);
                }
            }

            if (line.contains(QStringLiteral("Qt.openUrlExternally(")))
                errors << QStringLiteral("%1: R6 direct Qt.openUrlExternally (use ZaloClient.links.openExternalUrl)").arg(where);

            if (QRegularExpression(QStringLiteral(R"re(\.atYEnd\b)re")).match(line).hasMatch())
                errors << QStringLiteral("%1: R7 ListView.atYEnd (use distanceToEnd)").arg(where);

            if (const QRegularExpressionMatch m = bareMenu.match(line); m.hasMatch())
                errors << QStringLiteral("%1: R13 bare %2 (use ZPopupMenu/ZMenuRow/ZMenuDivider)").arg(where, m.captured(1));

            if (roundedOpen.match(line).hasMatch()) {
                const QStringList blk = blockFrom(lines, i);
                const qsizetype childIndent = (blk.first().size() - blk.first().trimmed().size()) + 4;
                bool fit = false;
                bool sized = false;
                for (int k = 1; k < blk.size(); ++k) {
                    const QString& b = blk[k];
                    if (b.size() - b.trimmed().size() != childIndent) continue;
                    if (b.contains(QStringLiteral("fillMode: Image.PreserveAspectFit"))) fit = true;
                    if (b.trimmed().startsWith(QStringLiteral("sourceSize"))) {
                        sized = true;
                        if (b.contains(QStringLiteral("devicePixelRatio")))
                            errors << QStringLiteral("%1: R24 ZRoundedImage sourceSize scaled by devicePixelRatio (Qt applies DPR; double scaling smears the rounded corners)").arg(where);
                    }
                }
                if (sized && !fit)
                    errors << QStringLiteral("%1: R24 cropped ZRoundedImage sets sourceSize (it decodes at its own rounded box; a larger decode is downscaled and smears the corners)").arg(where);
            }

            if (const QRegularExpressionMatch em = editOpen.match(line); em.hasMatch()) {
                const QString editBody = blockFrom(lines, i).mid(1).join(QLatin1Char('\n'));
                if (!editBody.contains(QStringLiteral("selectionColor: ThemeManager.accentColor"))
                    || !editBody.contains(QStringLiteral("selectedTextColor: ThemeManager.selectionTextColor")))
                    errors << QStringLiteral("%1: R23 %2 selection not themed (selectionColor: ThemeManager.accentColor + selectedTextColor: ThemeManager.selectionTextColor)").arg(where, em.captured(1));
            }

            if (textOpen.match(line).hasMatch()) {
                const QStringList blk = blockFrom(lines, i);
                const QString body = blk.mid(1).join(QLatin1Char('\n'));
                const auto indentOf = [](const QString& line) {
                    return line.size() - line.trimmed().size();
                };
                const qsizetype childIndent = indentOf(blk.first()) + 4;
                QString binding;
                for (int k = 1; k < blk.size() && binding.isEmpty(); ++k) {
                    if (indentOf(blk[k]) != childIndent) continue;
                    const QRegularExpressionMatch m = textBinding.match(blk[k]);
                    if (m.hasMatch()) binding = m.captured(1).trimmed();
                }
                if (!binding.isEmpty() && !body.contains(QStringLiteral("textFormat"))
                    && !staticText.match(binding).hasMatch())
                    errors << QStringLiteral("%1: R12 dynamic text without textFormat (use Text.PlainText)").arg(where);
                if (!body.contains(QStringLiteral("font.family")) && !body.contains(QStringLiteral("font:")))
                    errors << QStringLiteral("%1: R20 Text/TextEdit/TextInput missing font.family or font:").arg(where);
            }

            if (!miniatureFiles.contains(name)) {
                const auto size = textSizeBinding.match(line);
                if (size.hasMatch() && !textSizeSource.match(size.captured(1)).hasMatch())
                    errors << QStringLiteral("%1: R11 text size %2 is not a text role (use a Theme.font* token)").arg(where, size.captured(1).trimmed());
            }
            if (!name.startsWith(QStringLiteral("call/")) && !base.startsWith(QStringLiteral("ImageViewer"))) {
                bool fillAsInk = inkProperty.match(line).hasMatch();
                if (const auto ink = inkOpen.match(line); ink.hasMatch()) {
                    const QStringList blk = blockFrom(lines, i);
                    const bool dot = blk.join(QLatin1Char('\n')).contains(QStringLiteral("name: \"dot\""));
                    const QString childIndent(ink.captured(1).size() + 4, QLatin1Char(' '));
                    for (const QString& b : blk)
                        fillAsInk |= !dot && fillColor.match(b).hasMatch() && (&b == &blk.first() || b.startsWith(childIndent + QStringLiteral("color:")));
                }
                if (fillAsInk)
                    errors << QStringLiteral("%1: R28 fill color used for text or icon (use Theme.linkColor/dangerText/successText)").arg(where);
            }
            if (textWeight.match(line).hasMatch())
                errors << QStringLiteral("%1: R27 text weight outside Normal/DemiBold, or a style set by hand").arg(where);
        }
    }

    QDirIterator hdrIt(QStringLiteral(ZALOS_SOURCE_DIR) + QStringLiteral("/src/core"), {QStringLiteral("*.h")},
                       QDir::Files, QDirIterator::Subdirectories);
    while (hdrIt.hasNext()) {
        const QString path = hdrIt.next();
        const QString rel = path.mid(QStringLiteral(ZALOS_SOURCE_DIR).size() + 1);
        const QStringList lines = readLines(path);
        for (int i = 0; i < lines.size(); ++i) {
            if (lines[i].contains(QStringLiteral("Q_PROPERTY("))
                && !lines[i].contains(QStringLiteral("FINAL"))
                && !lines[i].contains(QStringLiteral("CONSTANT"))) {
                errors << QStringLiteral("%1:%2: R8 Q_PROPERTY missing FINAL or CONSTANT").arg(rel).arg(i + 1);
            }
        }
    }

    const QRegularExpression iconRow(QStringLiteral(R"re(^\s*\{"([a-z_0-9]+)", QLatin1StringView\("([^"]*)"\)\},$)re"));
    const QRegularExpression iconUse(QStringLiteral(R"re(icon|name:|layer\(|rows\.(?:add|submenu)\(|\badd\("|^\s*\{"\w+", "[a-z_]+", "|[?:] ")re"), QRegularExpression::CaseInsensitiveOption);
    QSet<QString> drawnIcons;
    QDirIterator sources(QStringLiteral(ZALOS_SOURCE_DIR "/src"), {QStringLiteral("*.qml"), QStringLiteral("*.cpp"), QStringLiteral("*.h")}, QDir::Files, QDirIterator::Subdirectories);
    while (sources.hasNext()) {
        const QString path = sources.next();
        if (path.endsWith(QLatin1String("/icon_paths.cpp"))) continue;
        for (const QString& line : readLines(path)) {
            if (!line.contains(iconUse)) continue;
            for (auto it = quotedIcon.globalMatch(line); it.hasNext();) drawnIcons.insert(it.next().captured(1));
        }
    }
    QHash<QString, QString> iconByShape;
    for (const QString& line : iconLines) {
        const QRegularExpressionMatch row = iconRow.match(line);
        if (!row.hasMatch()) continue;
        const QString name = row.captured(1);
        if (!drawnIcons.contains(name)) errors << QStringLiteral("icon_paths.cpp: R26 icon \"%1\" is not used").arg(name);
        const QString twin = iconByShape.value(row.captured(2));
        if (!twin.isEmpty()) errors << QStringLiteral("icon_paths.cpp: R26 \"%1\" and \"%2\" are the same drawing").arg(twin, name);
        iconByShape.insert(row.captured(2), name);
    }
    QVERIFY(!iconByShape.isEmpty());

    const QString cmakeText = readLines(QStringLiteral(ZALOS_SOURCE_DIR) + QStringLiteral("/CMakeLists.txt")).join(QLatin1Char('\n'));
    for (const QString& name : qmlFiles(qmlDir)) {
        if (!cmakeText.contains(QStringLiteral("src/qml/") + name))
            errors << QStringLiteral("CMakeLists.txt: R9 missing src/qml/%1 in qt_add_qml_module").arg(name);
    }

    const QString settingsText = readLines(qmlDir + QStringLiteral("/../core/views/page_list.cpp")).join(QLatin1Char('\n'));
    const QRegularExpression settingsTabRe(QStringLiteral(R"re(\{"[a-z_]+", .*, "(Settings\w+Tab\.qml)"(?:, true)?\},)re"));
    QStringList settingsPages;
    for (auto it = settingsTabRe.globalMatch(settingsText); it.hasNext();) settingsPages << it.next().captured(1);
    const QStringList settingsFiles = QDir(qmlDir + QStringLiteral("/settings")).entryList({QStringLiteral("Settings*Tab.qml")}, QDir::Files);
    for (const QString& page : settingsPages) {
        if (!settingsFiles.contains(page)) errors << QStringLiteral("page_list.cpp: R10 tab page \"%1\" does not exist").arg(page);
    }
    for (const QString& file : settingsFiles) {
        if (settingsPages.count(file) != 1) errors << QStringLiteral("page_list.cpp: R10 table must list \"%1\" once").arg(file);
    }
    for (const QString& e : errors) qInfo("%s", qPrintable(e));
    QVERIFY2(errors.isEmpty(), qPrintable(QStringLiteral("QML style: %1 problem(s)").arg(errors.size())));
}

void TestQmlGates::qmlAotCoverage() {
    const QString envDir = qEnvironmentVariable("ZALOS_AOTSTATS_DIR");
    const QString aotDir = envDir.isEmpty() ? (QStringLiteral(ZALOS_BUILD_DIR) + QStringLiteral("/.rcc/qmlcache")) : envDir;
    QStringList files;
    QDirIterator it(aotDir, {QStringLiteral("*.aotstats")},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) files << it.next();
    QVERIFY2(!files.isEmpty(), "no .aotstats found: build the zalos target first");

    qsizetype total = 0;
    qsizetype compiled = 0;
    QMap<QString, int> reasons;
    QStringList missingMembers;
    qsizetype staleFiles = 0;
    const QRegularExpression named(QStringLiteral(R"re((name|property) "?\w+"?)re"));
    const QRegularExpression missingCallRe(QStringLiteral(R"re(Type (\S+) does not have a property (\w+) for calling)re"));
    for (const QString& path : files) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        const QJsonArray modules = doc.isObject() ? doc.object().value(QStringLiteral("modules")).toArray() : doc.array();
        for (const QJsonValue& module : modules) {
            for (const QJsonValue& moduleFileValue : module.toObject().value(QStringLiteral("moduleFiles")).toArray()) {
                const QJsonObject moduleFile = moduleFileValue.toObject();
                const QString qmlPath = moduleFile.value(QStringLiteral("filePath")).toString();
                if (!qmlPath.isEmpty() && !QFileInfo::exists(qmlPath)) {
                    ++staleFiles;
                    continue;
                }
                for (const QJsonValue& entryValue : moduleFile.value(QStringLiteral("entries")).toArray()) {
                    const QJsonObject entry = entryValue.toObject();
                    ++total;
                    const bool ok = entry.contains(QStringLiteral("codegenResult"))
                                        ? entry.value(QStringLiteral("codegenResult")).toInt(-1) == 0
                                        : entry.value(QStringLiteral("codegenSuccessfull")).toBool();
                    if (ok) {
                        ++compiled;
                    } else {
                        const QString message = entry.contains(QStringLiteral("message"))
                                                    ? entry.value(QStringLiteral("message")).toString()
                                                    : entry.value(QStringLiteral("errorMessage")).toString();
                        QString key = message;
                        key.replace(named, QStringLiteral("\\1 X"));
                        ++reasons[key.left(90)];
                        const QRegularExpressionMatch missing = missingCallRe.match(message);
                        if (missing.hasMatch())
                            missingMembers << QStringLiteral("%1:%2: %3.%4() does not exist")
                                                  .arg(QFileInfo(qmlPath).fileName())
                                                  .arg(entry.value(QStringLiteral("line")).toInt())
                                                  .arg(missing.captured(1), missing.captured(2));
                    }
                }
            }
        }
    }
    const double share = 100.0 * double(compiled) / double(qMax<qsizetype>(1, total));
    qInfo("QML AOT: %lld/%lld bindings/functions compiled to C++ (%.2f%%, minimum %.1f%%)",
          compiled, total, share, double(ZALOS_AOT_MIN));
    QList<QPair<int, QString>> top;
    for (auto it2 = reasons.cbegin(); it2 != reasons.cend(); ++it2) top << qMakePair(it2.value(), it2.key());
    std::sort(top.begin(), top.end(), [](const QPair<int, QString>& a, const QPair<int, QString>& b) { return a.first > b.first; });
    for (int i = 0; i < qMin(5, int(top.size())); ++i) qInfo("  %5d  %s", top[i].first, qPrintable(top[i].second));
    if (staleFiles > 0) qInfo("  skipped %lld .aotstats record(s) of deleted QML files", staleFiles);
    for (const QString& m : missingMembers) qInfo("  missing C++ member: %s", qPrintable(m));
    QVERIFY2(missingMembers.isEmpty(), qPrintable(QStringLiteral("QML calls %1 C++ method(s) that do not exist").arg(missingMembers.size())));
    QVERIFY2(share >= ZALOS_AOT_MIN, qPrintable(QStringLiteral("AOT coverage %1% is below %2%").arg(share, 0, 'f', 2).arg(double(ZALOS_AOT_MIN), 0, 'f', 1)));
}

void TestQmlGates::startupModules() {
    const QString qmlDir = QStringLiteral(ZALOS_SOURCE_DIR) + QStringLiteral("/src/qml");
    QHash<QString, QString> fileOf;
    for (const QString& name : qmlFiles(qmlDir)) fileOf.insert(QFileInfo(name).completeBaseName(), name);
    QVERIFY(fileOf.contains(QStringLiteral("Main")));

    const QRegularExpression stringRe(QStringLiteral(R"re("(?:[^"\\\n]|\\.)*")re"));
    const QRegularExpression typeRe(QStringLiteral(R"re((?<![\w.])[A-Z]\w*)re"));
    const QRegularExpression mediaRe(QStringLiteral(R"re(^\s*import\s+QtMultimedia\b)re"), QRegularExpression::MultilineOption);
    QHash<QString, QString> chain{{QStringLiteral("Main"), QStringLiteral("Main")}};
    QStringList queue{QStringLiteral("Main")};
    QStringList errors;
    while (!queue.isEmpty()) {
        const QString type = queue.takeFirst();
        QString text = readLines(qmlDir + QLatin1Char('/') + fileOf.value(type)).join(QLatin1Char('\n'));
        if (mediaRe.match(text).hasMatch()) errors << chain.value(type);
        text.remove(stringRe);
        for (auto it = typeRe.globalMatch(text); it.hasNext();) {
            const QString used = it.next().captured();
            if (!fileOf.contains(used) || chain.contains(used)) continue;
            chain.insert(used, chain.value(type) + QStringLiteral(" -> ") + used);
            queue << used;
        }
    }
    QVERIFY(chain.size() > 20);
    for (const QString& e : std::as_const(errors)) qInfo("QtMultimedia is loaded at startup: %s", qPrintable(e));
    QVERIFY2(errors.isEmpty(), "name the type only behind a Loader source URL");
}

void TestQmlGates::coreLayers() {
    const QString root = QStringLiteral(ZALOS_SOURCE_DIR);
    const QHash<QString, QStringList> allowed{
        {QStringLiteral("base"), {}},
        {QStringLiteral("crypto"), {QStringLiteral("base")}},
        {QStringLiteral("db"), {QStringLiteral("base")}},
        {QStringLiteral("fs"), {QStringLiteral("base")}},
        {QStringLiteral("models"), {QStringLiteral("base")}},
        {QStringLiteral("media"), {QStringLiteral("base"), QStringLiteral("fs"), QStringLiteral("platform/media_controls.h"),
                                   QStringLiteral("platform/multimedia_support.h"),
                                   QStringLiteral("network/safe_network_access_manager.h")}},
        {QStringLiteral("platform"), {QStringLiteral("base"), QStringLiteral("db"), QStringLiteral("fs"), QStringLiteral("media"),
                                      QStringLiteral("network/curl_runtime.h"), QStringLiteral("network/guarded_network_access_manager.h"),
                                      QStringLiteral("call/call_wire.h"), QStringLiteral("call/h264_codec.h")}},
        {QStringLiteral("paint"), {QStringLiteral("base"), QStringLiteral("platform")}},
        {QStringLiteral("call"), {QStringLiteral("base"), QStringLiteral("fs"), QStringLiteral("media"), QStringLiteral("models"),
                                  QStringLiteral("platform"), QStringLiteral("network/zalo_crypto.h"), QStringLiteral("network/zalo_session.h")}},
        {QStringLiteral("offline"), {QStringLiteral("base"), QStringLiteral("db"), QStringLiteral("fs"), QStringLiteral("models"),
                                     QStringLiteral("platform/storage_manager.h"), QStringLiteral("network/curl_runtime.h"),
                                     QStringLiteral("network/message_parser.h"), QStringLiteral("network/safe_network_access_manager.h")}},
        {QStringLiteral("sync"), {QStringLiteral("base"), QStringLiteral("crypto"), QStringLiteral("db"),
                                  QStringLiteral("network/error_catalog.h"), QStringLiteral("network/zalo_session.h")}},
        {QStringLiteral("views"), {QStringLiteral("base"), QStringLiteral("media"), QStringLiteral("models"), QStringLiteral("network"),
                                   QStringLiteral("offline/offline_store.h"), QStringLiteral("platform")}},
        {QStringLiteral("network"), {QStringLiteral("base"), QStringLiteral("call"), QStringLiteral("crypto"), QStringLiteral("db"),
                                     QStringLiteral("fs"), QStringLiteral("media"), QStringLiteral("models"), QStringLiteral("offline"),
                                     QStringLiteral("platform"), QStringLiteral("sync"), QStringLiteral("views")}},
    };

    QHash<QString, QString> headers;
    QStringList sources;
    QDirIterator it(root + QStringLiteral("/src"), {QStringLiteral("*.h"), QStringLiteral("*.cpp")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString rel = it.next().mid(root.size() + 5);
        sources << rel;
        if (rel.endsWith(QLatin1String(".h"))) headers.insert(QFileInfo(rel).fileName(), rel);
    }

    const QString cmake = readLines(root + QStringLiteral("/CMakeLists.txt")).join(QLatin1Char('\n'));
    const auto sourceList = [&cmake](const QString& name) {
        const qsizetype from = cmake.indexOf(QStringLiteral("set(%1\n").arg(name));
        QSet<QString> stems;
        if (from < 0) return stems;
        const QRegularExpression entry(QStringLiteral("src/([\\w/]+)\\.(?:h|cpp)\\b"));
        for (const auto& m : entry.globalMatch(cmake.mid(from, cmake.indexOf(QStringLiteral("\n)"), from) - from))) stems.insert(m.captured(1));
        return stems;
    };
    const QSet<QString> common = sourceList(QStringLiteral("ZALOS_COMMON_SOURCES"));
    const QSet<QString> app = sourceList(QStringLiteral("ZALOS_APP_SOURCES"));
    QVERIFY(common.size() > 50 && app.size() > 50);

    const QRegularExpression includeRe(QStringLiteral("^\\s*(?:#include |Q_MOC_INCLUDE\\()\"([^\"]+)\""));
    const auto stemOf = [](const QString& path) { return path.left(path.lastIndexOf(QLatin1Char('.'))); };
    QStringList errors;
    for (const QString& source : std::as_const(sources)) {
        const QString layer = source.startsWith(QLatin1String("core/")) ? source.section(QLatin1Char('/'), 1, 1) : QString();
        const bool layered = source.count(QLatin1Char('/')) >= 2;
        if (layered && !allowed.contains(layer)) errors << QStringLiteral("src/%1: folder has no layer rule").arg(source);
        const QStringList lines = readLines(root + QStringLiteral("/src/") + source);
        for (int i = 0; i < lines.size(); ++i) {
            const auto m = includeRe.match(lines[i]);
            if (!m.hasMatch()) continue;
            const QString header = headers.value(QFileInfo(m.captured(1)).fileName());
            if (header.isEmpty()) continue;
            const QString where = QStringLiteral("src/%1:%2").arg(source).arg(i + 1);
            if (common.contains(stemOf(source)) && app.contains(stemOf(header)))
                errors << QStringLiteral("%1: zalos_core_common must not use %2 from zalos_app").arg(where, header);
            if (!layered || !allowed.contains(layer)) continue;
            const QString target = header.section(QLatin1Char('/'), 1, 1);
            if (header.startsWith(QLatin1String("core/")) && (target == layer || allowed.value(layer).contains(target)
                || allowed.value(layer).contains(header.mid(5)))) continue;
            errors << QStringLiteral("%1: %2 must not include %3").arg(where, layer, header);
        }
    }
    for (const QString& e : std::as_const(errors)) qInfo("%s", qPrintable(e));
    QVERIFY2(errors.isEmpty(), qPrintable(QStringLiteral("Core layers: %1 problem(s)").arg(errors.size())));
}

void TestQmlGates::textInvariants() {
    const QString root = QStringLiteral(ZALOS_SOURCE_DIR);
    const QRegularExpression commentRe(QStringLiteral(R"re(^\s*(//|/\*))re"));
    const QRegularExpression allowedCommentRe(QStringLiteral(R"re(SPDX|NOLINT|TODO|FIXME|#include|#pragma)re"));
    const QRegularExpression jargonRe(QStringLiteral(R"re(\b(E2EE|db-cross|wayland|pipewire|API|token|ZDB)\b)re"),
                                      QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression userStringRe(QStringLiteral(
        R"re((I18n\.t\(|\bL\(|^\s*(text|title|placeholderText|label|tooltip|ToolTip\.text)\s*:))re"));
    const QRegularExpression singleI18nRe(QStringLiteral(R"re(I18n\.t\(\s*"[^"]*"\s*\))re"));
    const QRegularExpression singleLRe(QStringLiteral(R"re(\bL\(\s*(QStringLiteral\(\s*"[^"]*"\s*\)|"[^"]*")\s*\))re"));
    const QRegularExpression vnTypoRe(QStringLiteral(R"re(Huỷ|Xoá)re"));

    QStringList errors;
    const QStringList dirs{root + QStringLiteral("/src"), root + QStringLiteral("/tests")};
    const QStringList exts{QStringLiteral("*.h"), QStringLiteral("*.cpp"), QStringLiteral("*.qml"), QStringLiteral("*.js")};
    for (const QString& dir : dirs) {
        QDirIterator it(dir, exts, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            const QString rel = path.mid(root.size() + 1);
            const QStringList lines = readLines(path);
            for (int i = 0; i < lines.size(); ++i) {
                const QString& line = lines[i];
                const QString where = QStringLiteral("%1:%2").arg(rel).arg(i + 1);
                if (commentRe.match(line).hasMatch() && !allowedCommentRe.match(line).hasMatch())
                    errors << QStringLiteral("%1: R3 explanatory comment (move the why to coding-comment)").arg(where);
                if (userStringRe.match(line).hasMatch() && jargonRe.match(line).hasMatch())
                    errors << QStringLiteral("%1: R2 jargon in user-visible text").arg(where);
                if (singleI18nRe.match(line).hasMatch() || singleLRe.match(line).hasMatch())
                    errors << QStringLiteral("%1: R1 user-visible text without a second language").arg(where);
                if (vnTypoRe.match(line).hasMatch() && rel.startsWith(QLatin1String("src/")))
                    errors << QStringLiteral("%1: R21 Vietnamese tone-mark typo (use Hủy / Xóa)").arg(where);
            }
        }
    }
    for (const QString& e : std::as_const(errors)) qInfo("  %s", qPrintable(e));
    QVERIFY2(errors.isEmpty(), qPrintable(QStringLiteral("%1 text invariant violations").arg(errors.size())));
}

void TestQmlGates::cppInvariants() {
    const QString srcRoot = QStringLiteral(ZALOS_SOURCE_DIR) + QStringLiteral("/src");
    const QString coreDir = srcRoot + QStringLiteral("/core");
    const QString qmlDir = srcRoot + QStringLiteral("/qml");
    const QString engineDir = QStringLiteral(ZALOS_SOURCE_DIR) + QStringLiteral("/engines/zcall-cpp");

    const QRegularExpression sleepRe(QStringLiteral(R"re(\b(QThread::(m|u)?sleep|std::this_thread::sleep_for)\b)re"));
    const QRegularExpression hackCommentRe(QStringLiteral(R"re(//\s*(HACK|WORKAROUND)\b)re"),
                                           QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression leakedCookieRe(QStringLiteral(R"re(\b(zpw_sek|zpsid)=[A-Za-z0-9._+/=-]{8,})re"));
    const QRegularExpression absHomeRe(QStringLiteral("/home/nnmt"));
    const QRegularExpression glibcxx20Re(QStringLiteral(R"re(#\s*include\s*<format>|\bstd::chrono::tzdb\b)re"));
    const QRegularExpression handmadeFontRe(QStringLiteral(R"re(\bset(?:PixelSize|PointSizeF?|Bold|StyleName)\(|\buiFont\(\s*\d|\bscaledTextPx\(\s*\{|\btextPx\(\s*\{|\bQFont::Medium\b)re"));
    const QSet<QString> fontOwners{
        QStringLiteral("src/core/paint/scene_paint.cpp"), QStringLiteral("src/core/platform/theme_fonts.cpp"),
        QStringLiteral("src/core/platform/qr_image_provider.cpp"), QStringLiteral("src/core/platform/system_tray_icon.cpp"),
        QStringLiteral("src/core/platform/screenshot_annotations.cpp"), QStringLiteral("src/core/views/annotation_canvas_item.cpp"),
        QStringLiteral("src/core/views/chat_reaction_views.cpp")};
    const QRegularExpression unsafePaletteRe(QStringLiteral(R"re(QPalette::(Light|Midlight|Mid|Dark|Shadow|BrightText)\b)re"));
    const QRegularExpression rawNamRe(QStringLiteral(
        R"re(\bnew\s+QNetworkAccessManager\b|make_(unique|shared)<QNetworkAccessManager>|\bQNetworkAccessManager\s+[A-Za-z_]\w*\s*[;({])re"));

    QStringList errors;

    QDirIterator coreIt(coreDir, {QStringLiteral("*.h"), QStringLiteral("*.cpp")},
                        QDir::Files, QDirIterator::Subdirectories);
    while (coreIt.hasNext()) {
        const QString path = coreIt.next();
        const QString rel = path.mid(QStringLiteral(ZALOS_SOURCE_DIR).size() + 1);
        const bool allowDesktopOpen = (rel == QLatin1String("src/core/fs/file_utils.cpp")
                                       || rel == QLatin1String("src/core/network/link_opener.cpp"));
        const QStringList lines = readLines(path);
        for (int i = 0; i < lines.size(); ++i) {
            const QString& line = lines[i];
            const QString where = QStringLiteral("%1:%2").arg(rel).arg(i + 1);
            if (glibcxx20Re.match(line).hasMatch())
                errors << QStringLiteral("%1: C6 <format>/std::chrono::tzdb pulls GLIBCXX > 3.4.30 (breaks AppImage on Ubuntu 22.04)").arg(where);
            if (sleepRe.match(line).hasMatch())
                errors << QStringLiteral("%1: C1 blocking sleep on core thread").arg(where);
            if (hackCommentRe.match(line).hasMatch())
                errors << QStringLiteral("%1: C2 HACK/WORKAROUND comment").arg(where);
            if (!allowDesktopOpen && line.contains(QStringLiteral("QDesktopServices::openUrl")))
                errors << QStringLiteral("%1: C3 direct QDesktopServices::openUrl (use Fs::FileUtils::openLocalPath)").arg(where);
            if (absHomeRe.match(line).hasMatch() || leakedCookieRe.match(line).hasMatch())
                errors << QStringLiteral("%1: C5 hardcoded home path or raw session cookie").arg(where);
            if (unsafePaletteRe.match(line).hasMatch())
                errors << QStringLiteral("%1: C7 unsafe QPalette role (use surface/border/text roles)").arg(where);
            if (!fontOwners.contains(rel) && handmadeFontRe.match(line).hasMatch())
                errors << QStringLiteral("%1: C9 font set by hand (use ScenePaint::textFont with a TextRole)").arg(where);
            if (rawNamRe.match(line).hasMatch())
                errors << QStringLiteral("%1: C8 raw QNetworkAccessManager (use Network::SafeNetworkAccessManager)").arg(where);
        }
    }

    QDirIterator engineIt(engineDir, {QStringLiteral("*.h"), QStringLiteral("*.cpp")},
                          QDir::Files, QDirIterator::Subdirectories);
    while (engineIt.hasNext()) {
        const QString path = engineIt.next();
        if (path.contains(QStringLiteral("/third_party/"))) continue;
        const QString rel = path.mid(QStringLiteral(ZALOS_SOURCE_DIR).size() + 1);
        const QStringList lines = readLines(path);
        for (int i = 0; i < lines.size(); ++i) {
            if (glibcxx20Re.match(lines[i]).hasMatch())
                errors << QStringLiteral("%1:%2: C6 <format>/std::chrono::tzdb pulls GLIBCXX > 3.4.30 (breaks AppImage on Ubuntu 22.04)")
                              .arg(rel).arg(i + 1);
        }
    }

    QDirIterator srcOtherIt(srcRoot, {QStringLiteral("*.h"), QStringLiteral("*.cpp"), QStringLiteral("*.qml"), QStringLiteral("*.js")},
                            QDir::Files, QDirIterator::Subdirectories);
    while (srcOtherIt.hasNext()) {
        const QString path = srcOtherIt.next();
        if (path.startsWith(coreDir + QLatin1Char('/'))) continue;
        const QString rel = path.mid(QStringLiteral(ZALOS_SOURCE_DIR).size() + 1);
        const QStringList lines = readLines(path);
        for (int i = 0; i < lines.size(); ++i) {
            const QString& line = lines[i];
            const QString where = QStringLiteral("%1:%2").arg(rel).arg(i + 1);
            if (hackCommentRe.match(line).hasMatch())
                errors << QStringLiteral("%1: C2 HACK/WORKAROUND comment").arg(where);
            if (absHomeRe.match(line).hasMatch() || leakedCookieRe.match(line).hasMatch())
                errors << QStringLiteral("%1: C5 hardcoded home path or raw session cookie").arg(where);
            if (unsafePaletteRe.match(line).hasMatch())
                errors << QStringLiteral("%1: C7 unsafe QPalette role (use surface/border/text roles)").arg(where);
            if (rawNamRe.match(line).hasMatch())
                errors << QStringLiteral("%1: C8 raw QNetworkAccessManager (use Network::SafeNetworkAccessManager)").arg(where);
        }
    }

    for (const QString& e : errors) qInfo("%s", qPrintable(e));
    QVERIFY2(errors.isEmpty(), qPrintable(QStringLiteral("C++/QML invariants: %1 problem(s)").arg(errors.size())));
}

void TestQmlGates::uiVisualDiff() {
    const QString buildDir = QStringLiteral(ZALOS_BUILD_DIR);
    QSet<QString> found;
    for (const QString& pattern : {QStringLiteral("test_chat_*.png"), QStringLiteral("test_qr_view.png"),
                                   QStringLiteral("test_call_*.png"), QStringLiteral("ui_*.png")}) {
        for (const QString& name : QDir(buildDir).entryList({pattern}, QDir::Files)) found << buildDir + QLatin1Char('/') + name;
    }
    if (found.isEmpty()) QSKIP("no screenshots found in the build directory: run test_system first");

    QStringList paths = found.values();
    std::sort(paths.begin(), paths.end());
    QStringList failures;
    for (const QString& path : paths) {
        const QString filename = QFileInfo(path).fileName();
        const QImage image(path);
        if (image.isNull()) {
            failures << QStringLiteral("ERROR reading %1").arg(filename);
            continue;
        }
        if (image.width() < 300 || image.height() < 300) {
            failures << QStringLiteral("FAIL: %1 dimensions too small: %2x%3").arg(filename).arg(image.width()).arg(image.height());
            continue;
        }
        QSet<QRgb> unique;
        for (int row = 0; row < 32; ++row)
            for (int column = 0; column < 32; ++column)
                unique.insert(image.pixel((image.width() - 1) * column / 31, (image.height() - 1) * row / 31));
        if (unique.size() < 2)
            failures << QStringLiteral("FAIL: %1 has zero visual entropy (completely dead canvas)").arg(filename);
    }
    for (const QString& f : failures) qInfo("  %s", qPrintable(f));
    QVERIFY2(failures.isEmpty(), qPrintable(QStringLiteral("%1 of %2 screenshots failed").arg(failures.size()).arg(paths.size())));
}

QTEST_APPLESS_MAIN(TestQmlGates)
#include "test_qml_gates.moc"
