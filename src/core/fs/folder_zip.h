#pragma once

#include <QString>

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace Zalos::Core::Fs {

enum class FolderError : quint8 {
    None,
    Cancelled,
    Unreadable,
    Empty,
    TooLarge,
    TooMany,
    NoSpace,
    WriteFailed,
    Broken,
    Unsafe,
};

inline constexpr qint64 kMaxFolderBytes = 800LL * 1024 * 1024;
inline constexpr int kMaxFolderEntries = 50000;

using FolderProgress = std::function<void(double share)>;

struct FolderEntry {
    std::string source;
    QString name;
    bool directory{false};
};

struct FolderListing {
    FolderError error{FolderError::None};
    QString culprit;
    std::vector<FolderEntry> entries;
    qint64 bytes{0};
    int files{0};
    int photos{0};
    int skippedLinks{0};
};

struct FolderPack {
    FolderError error{FolderError::None};
    QString culprit;
    qint64 size{0};
};

struct UnpackLimits {
    int entries{kMaxFolderEntries};
    qint64 entryBytes{1024LL * 1024 * 1024};
    qint64 totalBytes{2048LL * 1024 * 1024};
};

struct UnpackedFolder {
    FolderError error{FolderError::None};
    QString path;
    int files{0};
};

FolderListing listFolder(const QString& folder, const std::atomic_bool& stop, qint64 maxBytes = kMaxFolderBytes,
                         int maxEntries = kMaxFolderEntries);
FolderPack packFolder(const FolderListing& listing, const QString& zipPath, const std::atomic_bool& stop,
                      const FolderProgress& progress = {}, qint64 maxBytes = kMaxFolderBytes);
UnpackedFolder unpackFolder(const QString& zipPath, const QString& parentDir, const QString& title,
                            const std::atomic_bool& stop, const FolderProgress& progress = {},
                            const UnpackLimits& limits = {});

}
