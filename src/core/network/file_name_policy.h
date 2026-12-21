#pragma once

#include <QChar>
#include <QString>
#include <QStringList>

namespace Zalos::Core::Network::FileNamePolicy {

inline bool isReservedDeviceStem(const QString& stem) {
    const QString upper = stem.trimmed().toUpper();
    if (upper == QLatin1String("CON") || upper == QLatin1String("PRN") || upper == QLatin1String("AUX")
        || upper == QLatin1String("NUL")) {
        return true;
    }
    return upper.size() == 4 && (upper.startsWith(QLatin1String("COM")) || upper.startsWith(QLatin1String("LPT")))
           && upper.at(3) >= QChar(u'1') && upper.at(3) <= QChar(u'9');
}

inline bool isImageExt(const QString& lowerExt) {
    static const QStringList kImageExts{QStringLiteral("gif"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
                                        QStringLiteral("png"), QStringLiteral("webp")};
    return kImageExts.contains(lowerExt);
}

inline bool isVideoExt(const QString& lowerExt) {
    static const QStringList kVideoExts{QStringLiteral("mp4"), QStringLiteral("mov"), QStringLiteral("webm"),
                                        QStringLiteral("mkv"), QStringLiteral("m4v"), QStringLiteral("avi")};
    return kVideoExts.contains(lowerExt);
}

inline bool isVideoName(const QString& nameOrPath) {
    const QString clean = nameOrPath.trimmed();
    const qsizetype dot = clean.lastIndexOf(QLatin1Char('.'));
    return dot >= 0 && isVideoExt(clean.mid(dot + 1).toLower());
}

inline QString localAttachmentType(const QString& lowerExt) {
    return isImageExt(lowerExt) ? QStringLiteral("image") : QStringLiteral("file");
}

inline QString sanitize(const QString& raw) {
    static const QString kReservedChars = QStringLiteral("<>:\"/\\|?*");
    QString out;
    out.reserve(raw.size());
    for (const QChar ch : raw) {
        const QChar::Category category = ch.category();
        if (category == QChar::Other_Control || category == QChar::Other_Format
            || category == QChar::Separator_Line || category == QChar::Separator_Paragraph) {
            continue;
        }
        out.append(kReservedChars.contains(ch) ? QChar(u'_') : ch);
    }
    out = out.trimmed();
    while (!out.isEmpty() && (out.endsWith(QLatin1Char('.')) || out.endsWith(QLatin1Char(' ')))) {
        out.chop(1);
    }
    const int dot = out.indexOf(QLatin1Char('.'));
    if (isReservedDeviceStem(dot < 0 ? out : out.left(dot))) {
        out.prepend(QLatin1Char('_'));
    }
    return out;
}

}
