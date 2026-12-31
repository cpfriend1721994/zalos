#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include "file_name_policy.h"
#include "text_fold.h"

namespace Zalos::Core::FolderMessage {

inline constexpr int kWireType = 2;
inline constexpr int kMaxDataChars = 1024;
inline const QString kFilesKey = QStringLiteral("folderFiles");
inline const QString kDataKey = QStringLiteral("folderData");

inline QString titleOf(const QString& fileName) {
    for (const QLatin1StringView tail : {QLatin1StringView("[fromZaloPC].zip"), QLatin1StringView("[ZaloPC_Folder].zip"),
                                         QLatin1StringView(".zip")}) {
        if (fileName.size() > tail.size() && fileName.endsWith(tail)) return fileName.chopped(tail.size());
    }
    return fileName;
}

inline QString safeTitle(const QString& title) {
    QString name = FileNamePolicy::sanitize(title.normalized(QString::NormalizationForm_C));
    while (name.toUtf8().size() > 200) name = leftWhole(name, name.size() - 1);
    return name.isEmpty() ? QStringLiteral("folder") : name;
}

inline QString archiveName(const QString& title) { return safeTitle(title) + QStringLiteral(".zip"); }

inline QString dataOf(int files, int photos) {
    const bool album = photos > 50 || (files > 0 && photos * 10 > files * 8);
    return QString::fromUtf8(QJsonDocument(QJsonObject{
        {"type", album ? 2 : 1},
        {"cntImg", photos},
        {"total", files},
        {"ver", 2},
        {"suffix", "[ZaloPC_Folder]"},
    }).toJson(QJsonDocument::Compact));
}

inline QJsonObject wireOf(int files, const QString& data) {
    return {{"fType", kWireType}, {"fileCount", files}, {"fdata", data}};
}

}
