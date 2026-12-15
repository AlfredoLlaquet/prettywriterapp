#pragma once

#include <QFileInfo>
#include <QLockFile>
#include <QObject>
#include <filesystem>
#ifdef Q_OS_MACOS
#include <unistd.h>
#endif

namespace ManuscriptPath {

// Keep the full name (including periods) and append the native suffix exactly once.
inline QString nativeName(const QString &name)
{
    if (name.isEmpty() || name.endsWith(QStringLiteral(".pretty.txt"), Qt::CaseInsensitive))
        return name;
    return name + QStringLiteral(".pretty.txt");
}

inline QString lockError(const QString &path, QLockFile::LockError reason)
{
    if (reason == QLockFile::PermissionError)
        return QObject::tr("You do not have permission to write in the folder containing %1. Use Save As to choose another folder.").arg(path);
    if (reason == QLockFile::LockFailedError)
        return QObject::tr("Another process has locked %1. Wait for it to finish and try again.").arg(path);
    return QObject::tr("Pretty Writer could not lock %1. The system did not report why. Try again or use Save As to choose another folder.").arg(path);
}

// The suffix is a logical companion type, shared by live edits and save journals.
inline QString companion(const QString &manuscript, const QString &suffix)
{
    if (manuscript.isEmpty()) return {};
    QString stem = nativeName(manuscript);
    stem.chop(4); // Remove the final .txt, keeping .pretty.
    return stem + suffix + (suffix == QStringLiteral(".bookmarks")
                                ? QStringLiteral(".json") : QStringLiteral(".txt"));
}

// Open must recognize two hard links to the same file. Save As replaces
// just the selected directory entry, which can have its own companion files.
enum class Identity { File, Name };
inline bool same(const QString &a, const QString &b, Identity identity = Identity::File)
{
    if (a.isEmpty() || b.isEmpty()) return false;
    if (a == b) return true;
    namespace fs = std::filesystem;
    const auto first = QFileInfo(a).filesystemAbsoluteFilePath();
    const auto second = QFileInfo(b).filesystemAbsoluteFilePath();
    std::error_code error;
    if (fs::equivalent(first, second, error)) {
        if (identity == Identity::File) return true;
    } else if (!error) {
        return false; // Both names were inspected and identify different files.
    }

    // Resolve all existing parents, including directory symlinks, then compare
    // the still-missing components. Never equate two failed resolutions.
    const auto firstName = fs::weakly_canonical(first, error);
    if (error || firstName.empty()) return false;
    const auto secondName = fs::weakly_canonical(second, error);
    if (error || secondName.empty()) return false;
    if (firstName == secondName) return true;
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
#ifdef Q_OS_MACOS
    // APFS volumes can use either spelling policy. Query the existing parent
    // before treating case variants of a future filename as the same name.
    auto directory = firstName.parent_path();
    while (directory != directory.root_path() && !fs::exists(directory, error))
        directory = directory.parent_path();
    if (directory.empty() || pathconf(directory.c_str(), _PC_CASE_SENSITIVE) != 0) return false;
#endif
    return QFileInfo(firstName).filePath().compare(QFileInfo(secondName).filePath(), Qt::CaseInsensitive) == 0;
#else
    return false;
#endif
}

} // namespace ManuscriptPath
