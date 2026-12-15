#include "manuscriptpath.h"
#include "formatcompanion.h"
#include "prettytext.h"
#include <QJsonDocument>
#include <QJsonObject>
#include "genericparagraph.h"
#include "guillemetmarkup.h"
#include "crumb.h"
#include <QCryptographicHash>
#include <QFileInfo>
#include <QLockFile>
#include <algorithm>
#include <memory>
#include <vector>
#include <QJsonArray>
#include <QSaveFile>
#include <QTemporaryFile>

namespace {
bool fail(QString* error, const QString& why)
{
    if (error)
        *error = why;
    return false;
}
bool readFile(const QString& p, QByteArray& contents, QString* err)
{
    QFile file(p);
    if (!file.open(QIODevice::ReadOnly))
        return fail(err, QObject::tr("Cannot open %1. %2").arg(p, file.errorString()));
    contents = file.readAll();
    return file.error() == QFileDevice::NoError || fail(err, QObject::tr("Cannot read %1. %2").arg(p, file.errorString()));
}
QByteArray digest(QByteArray text)
{
    if (text.startsWith(QByteArray::fromHex("efbbbf")))
        text.remove(0, 3);
    text.replace("\r\n", "\n");
    text.replace('\r', '\n');
    return QCryptographicHash::hash(text, QCryptographicHash::Sha256).toHex();
}
}
QString FormatCompanion::convert(const QString& source, bool literal, QVector<int>* sourceLines, QVector<Position>* positions, LegacyTitles titles)
{
    const auto lines = source.split(u'\n');
    QStringList out;
    sourceLines->resize(lines.size());
    if (positions) positions->clear();
    int oldStart = 0, newStart = 0;
    CwCrumb row {};
    cw_crumb_parse(lines.first().toUtf8().constData(), true, &row);
    const bool generic = row.record_start == 0;
    cw_crumb_clear(&row);
    for (int i = 0; i < lines.size(); ++i) {
        const int old = i;
        QString text = PrettyText::escapeLiteral(lines[i]);
        int addedPrefix = 0;
        if (generic && !literal) {
            for (const auto& span : GuillemetMarkup::pairs(text)) {
                // The earlier editor displayed the author's brackets and braces literally.
                if (text.lastIndexOf(QStringLiteral("‹{"), span.open) > text.lastIndexOf(QStringLiteral("}›"), span.open)
                    && text.indexOf(QStringLiteral("}›"), span.close) >= 0)
                    continue;
                text[span.open] = u'◃';
                text[span.close] = u'▹';
            }
        }
        (*sourceLines)[i] = out.size() + 1;
        if (generic && GenericParagraph::canHaveMarker(lines[i])) {
            const int marker = i + 1 < lines.size() ? GenericParagraph::markerLevel(lines[i + 1]) : 0;
            const bool knownOlderOpening = i == 0 && titles != LegacyTitles::Explicit;
            const bool followedByBlank = i + 1 < lines.size() && lines[i + 1].trimmed().isEmpty()
                && !(i + 2 == lines.size() && lines.last().isEmpty()); // A terminal LF ends a line.
            const bool implicitTitle = knownOlderOpening && titles == LegacyTitles::Inferred
                && (marker || followedByBlank || !lines[i].contains(u'.') || (lines[i].isUpper() && !lines[i].isLower()));
            if (implicitTitle || (marker && (knownOlderOpening || GenericParagraph::markerAllowed(i, marker)))) {
                const bool main = implicitTitle || (i == 0 && titles == LegacyTitles::Explicit);
                addedPrefix = PrettyText::prefixSize(main ? -1 : marker);
                text = PrettyText::title(main ? -1 : marker, text);
                if (marker) (*sourceLines)[++i] = out.size() + 1;
            }
        }
        if (positions) {
            const int content = newStart + addedPrefix;
            const auto &original = lines[old];
            int segment = 0, escapes = 0;
            for (int j = 0; j < original.size(); ++j) {
                if (!PrettyText::reserved(original[j])) continue;
                if (segment < j)
                    positions->append({oldStart + segment, content + segment + escapes, j - segment});
                segment = j;
                ++escapes;
            }
            positions->append({oldStart + segment, content + segment + escapes, int(original.size()) - segment});
            if (i != old)
                positions->append({oldStart + int(lines[old].size()) + 1, content, 0});
        }
        oldStart += int(lines[old].size()) + 1;
        if (i != old) oldStart += int(lines[i].size()) + 1;
        newStart += int(text.size()) + 1;
        out << text;
    }
    return out.join(u'\n');
}
int FormatCompanion::convertPosition(const QVector<Position>& positions, int oldOffset)
{
    if (positions.isEmpty()) return oldOffset;
    auto it = std::upper_bound(positions.begin(), positions.end(), oldOffset,
        [](int offset, const Position& line) { return offset < line.oldStart; });
    if (it != positions.begin()) --it;
    return it->newStart + qBound(0, oldOffset - it->oldStart, it->length);
}

QByteArray FormatCompanion::remapBookmarks(const QByteArray& bytes, const QVector<int>& lines)
{
    auto root = QJsonDocument::fromJson(bytes).object();
    if (!root.value("bookmarks").isArray())
        return bytes;
    auto entries = root.value("bookmarks").toArray();
    for (int i = 0; i < entries.size(); ++i) {
        auto row = entries[i].toObject();
        int n = row.value("line").toInt();
        if (n > 0 && n <= lines.size()) {
            row["line"] = lines[n - 1];
            row.remove("context");
            entries[i] = row;
        }
    }
    root["bookmarks"] = entries;
    return QJsonDocument(root).toJson();
}
bool FormatCompanion::write(const QString& path, const QByteArray& data, QString* error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        return fail(error, QStringLiteral("Cannot write %1. %2").arg(path, file.errorString()));
    return true;
}
namespace {
const QStringList allowedSuffixes { ".bookmarks", ".characters", ".recurring", ".dictionary" };

bool readOptional(const QString& path, std::optional<QByteArray>& bytes, QString* error)
{
    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink()) {
        bytes.reset();
        return true;
    }
    QByteArray data;
    if (!readFile(path, data, error)) return false;
    bytes = data;
    return true;
}

QJsonValue fingerprint(const std::optional<QByteArray>& bytes)
{
    return bytes ? QJsonValue(QString::fromLatin1(QCryptographicHash::hash(*bytes, QCryptographicHash::Sha256).toHex()))
                 : QJsonValue(QJsonValue::Null);
}

// Publish the complete companion only if the destination is still unused.
bool installNew(const QString &path, const QByteArray &bytes, QString *error)
{
    QTemporaryFile staged(path + ".XXXXXX");
    if (!staged.open() || staged.write(bytes) != bytes.size() || !staged.flush())
        return fail(error, QObject::tr("Cannot prepare %1. %2").arg(path, staged.errorString()));
    // QTemporaryFile keeps the handle after close(). On Windows that handle
    // prevents a separate QFile from renaming the temporary file.
    if (!staged.rename(path))
        return fail(error, QObject::tr("Cannot create %1. %2").arg(path, staged.errorString()));
    staged.setAutoRemove(false);
    return true;
}
}

QStringList FormatCompanion::occupiedMembers(const QString &path, bool includeManuscript)
{
    QStringList files;
    auto check = [&](const QString &file) {
        const QFileInfo info(file);
        if (info.exists() || info.isSymLink()) files.append(file);
    };
    if (includeManuscript) check(path);
    check(path + ".companions-pending");
    for (const auto &suffix : allowedSuffixes)
        check(ManuscriptPath::companion(path, suffix));
    return files;
}

bool FormatCompanion::canCarry(const QString& source, const QVector<Sidecar>& captured, bool copying, QString* error)
{
    if (source.isEmpty()) return true;
    for (const auto& suffix : allowedSuffixes) {
        // An ordinary migration leaves non-positional lists beside the original.
        // Save As must also carry these lists, including intentionally empty files.
        if (!copying && suffix != ".bookmarks") continue;
        const QFileInfo file(ManuscriptPath::companion(source, suffix));
        if (!file.exists() && !file.isSymLink()) continue;
        const auto known = std::find_if(captured.begin(), captured.end(),
            [&](const Sidecar& entry) { return entry.suffix == suffix; });
        if (known == captured.end())
            return fail(error, QObject::tr("The companion %1 could not be captured. Reload it before saving the conversion or copy.").arg(file.filePath()));
    }
    return true;
}

bool FormatCompanion::stage(const QString& path, const QByteArray& text,
    const QVector<Sidecar>& companions, bool copying, QString* error, bool requireUnused)
{
    const bool newCompanions = copying || requireUnused;
    if (newCompanions) {
        const auto occupied = occupiedMembers(path, requireUnused);
        if (!occupied.isEmpty())
            return fail(error, QObject::tr("These files already exist. Choose a different manuscript name to keep them separate.\n%1")
                                   .arg(occupied.join(u'\n')));
    }
    std::optional<QByteArray> original;
    if (!readOptional(path, original, error)) return false;
    if (requireUnused && original)
        return fail(error, QObject::tr("%1 appeared during the import. Choose another filename.").arg(path));
    QJsonObject changes;
    for (const auto& entry : companions) {
        if (!allowedSuffixes.contains(entry.suffix))
            return fail(error, QObject::tr("Unknown companion %1.").arg(entry.suffix));
        if (!newCompanions && entry.opened == entry.value) continue;
        const QString file = ManuscriptPath::companion(path, entry.suffix);
        std::optional<QByteArray> disk;
        if (!readOptional(file, disk, error)) return false;
        if (newCompanions && disk)
            return fail(error, QObject::tr("%1 appeared during the save. Choose another filename.").arg(file));
        if (disk == entry.value) continue;
        if (!newCompanions && disk != entry.opened)
            return fail(error, QObject::tr("%1 changed or belongs to the destination manuscript. Choose another filename or reload.").arg(file));
        changes.insert(entry.suffix, QJsonObject{{"before", fingerprint(disk)}, {"data", QString::fromLatin1(entry.value.toBase64())}});
    }
    QJsonObject record{{"version", 1}, {"before", original ? QJsonValue(QString::fromLatin1(digest(*original))) : QJsonValue(QJsonValue::Null)},
        {"after", QString::fromLatin1(digest(text))}, {"companions", changes}};
    if (requireUnused) record.insert("newManuscript", true);
    // A copy may replace an existing manuscript, but every unlisted
    // companion must remain absent even if recovery resumes after a crash.
    if (newCompanions) record.insert("newCompanions", true);
    return installNew(path + ".companions-pending", QJsonDocument(record).toJson(), error);
}

bool FormatCompanion::finish(const QString& path, QString* error, Completion state)
{
    const QString journal = path + ".companions-pending";
    if (!QFileInfo::exists(journal)) return true;
    QByteArray bytes;
    std::optional<QByteArray> manuscript;
    if (!readFile(journal, bytes, error) || !readOptional(path, manuscript, error)) return false;
    auto record = QJsonDocument::fromJson(bytes).object();
    if (record.value("version").toInt() != 1 || !record.value("companions").isObject()
        || record.value("after").toString().size() != 64 || !record.contains("before"))
        return fail(error, QObject::tr("Invalid conversion record for %1. Its files were preserved.").arg(path));

    const QJsonValue current = manuscript ? QJsonValue(QString::fromLatin1(digest(*manuscript))) : QJsonValue(QJsonValue::Null);
    const bool install = state != Completion::Refused && current == record.value("after");
    const auto changes = record.value("companions").toObject();
    const bool fresh = record.value("newCompanions").toBool() || record.value("newManuscript").toBool();
    std::vector<std::unique_ptr<QLockFile>> locks;
    auto lockMember = [&](const QString &file) {
        auto lock = std::make_unique<QLockFile>(file + ".lock");
        if (!lock->tryLock(0)) return fail(error, ManuscriptPath::lockError(file, lock->error()));
        locks.push_back(std::move(lock));
        return true;
    };
    QStringList absent;
    if (fresh) {
        for (const auto &suffix : allowedSuffixes) {
            // Before the new manuscript reaches disk, none of its companion
            // files could have been installed, including those in the record.
            if (install && changes.contains(suffix)) continue;
            const QString file = ManuscriptPath::companion(path, suffix);
            if (!lockMember(file)) return false;
            absent.append(file);
        }
    }
    auto stillAbsent = [&] {
        for (const auto &file : absent) {
            const QFileInfo info(file);
            if (info.exists() || info.isSymLink())
                return fail(error, QObject::tr("%1 appeared during the save. Pretty Writer kept that file and the recovery record. Move the unexpected file before retrying.").arg(file));
        }
        return true;
    };
    if (!stillAbsent()) return false;
    if (install) {
        // Check every companion before publishing any remaining part. On
        // restart, an already installed file will contain the saved bytes.
        QVector<QPair<QString, QByteArray>> pending;
        for (auto it = changes.begin(); it != changes.end(); ++it) {
            auto change = it.value().toObject();
            const auto previous = change.value("before");
            auto data = QByteArray::fromBase64Encoding(change.value("data").toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
            if (!allowedSuffixes.contains(it.key()) || !change.value("data").isString() || !data
                || !(previous.isNull() || previous.toString().size() == 64))
                return fail(error, QObject::tr("Invalid companion in the conversion record for %1.").arg(path));
            const QString file = ManuscriptPath::companion(path, it.key());
            if (!lockMember(file)) return false;
            std::optional<QByteArray> disk;
            if (!readOptional(file, disk, error)) return false;
            if (disk == data.decoded && (!fresh || state == Completion::Recover)) continue;
            if (fingerprint(disk) != previous)
                return fail(error, QObject::tr("%1 changed during the save. Pretty Writer kept that file and the recovery record.").arg(file));
            pending.append({file, std::move(data.decoded)});
        }
        for (const auto& change : pending) {
            if (fresh ? !installNew(change.first, change.second, error)
                      : !write(change.first, change.second, error)) return false;
        }
    } else if (state == Completion::Published || (state == Completion::Recover && current != record.value("before")))
        return fail(error, QObject::tr("%1 changed during the save. Pretty Writer kept the recovery record.").arg(path));
    if (!stillAbsent()) return false;
    return QFile::remove(journal) || fail(error, QObject::tr("Could not clear the completed conversion record for %1.").arg(path));
}

bool FormatCompanion::recover(const QString& path, QString* error)
{
    if (path.isEmpty() || !QFileInfo::exists(path + ".companions-pending")) return true;
    QLockFile lock(path + ".companions-write.lock");
    if (!lock.tryLock(0)) return fail(error, ManuscriptPath::lockError(path, lock.error()));
    return finish(path, error);
}
