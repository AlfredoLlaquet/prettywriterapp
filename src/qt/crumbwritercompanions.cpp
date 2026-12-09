#include "crumbwritercompanions.h"

#include "bookmarkfile.h"
#include "synonymfile.h"

#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <utility>

namespace {
bool readSource(const QFileInfo &info, QByteArray &bytes, QString &error)
{
    if (!info.isFile()) {
        error = QObject::tr("This path does not point to a regular file.");
        return false;
    }
    QFile file(info.filePath());
    if (file.open(QIODevice::ReadOnly)) {
        bytes = file.readAll();
        if (file.error() == QFileDevice::NoError) return true;
    }
    error = file.errorString();
    return false;
}
}

namespace CrumbWriterImport {

Companions readCompanions(const QString &sourcePath, const QString &originalText,
                          const QString &convertedText, const QVector<int> &lines,
                          const std::function<bool(int, const QString &)> &progress)
{
    const struct { QString suffix, name; } types[] = {
        {QStringLiteral(".characters"), QObject::tr("Characters")},
        {QStringLiteral(".recurring"), QObject::tr("Recurring")},
        {QStringLiteral(".bookmarks"), QObject::tr("Bookmarks")},
        {QStringLiteral(".dictionary"), QObject::tr("Dictionary")},
    };
    Companions result;
    int completed = 0;
    for (const auto &type : types) {
        if (progress && !progress(completed, type.name)) return {};
        ++completed;
        const QFileInfo info(sourcePath + type.suffix);
        if (!info.exists() && !info.isSymLink()) {
            result.missing.append(type.name);
            continue;
        }

        QString error;
        QByteArray bytes;
        if (readSource(info, bytes, error)) {
            if (type.suffix == QStringLiteral(".bookmarks")) {
                QByteArray mapped;
                if (BookmarkFile::convertForImport(bytes, originalText, convertedText, lines, mapped, &error))
                    bytes = std::move(mapped);
            } else if (type.suffix == QStringLiteral(".dictionary")) {
                if (!bytes.isValidUtf8() || bytes.contains('\0'))
                    error = QObject::tr("The dictionary must be a UTF-8 text file with one entry per line.");
            } else {
                QList<SynonymEntry> groups;
                SynonymFile::decodeGroups(bytes, groups, &error);
            }
        }
        if (!error.isEmpty()) {
            result.warnings.append(QObject::tr("Could not import %1. %2").arg(info.fileName(), error));
            continue;
        }
        result.files.append({type.suffix, std::nullopt, std::move(bytes)});
        result.imported.append(type.name);
    }
    return result;
}

} // namespace CrumbWriterImport
