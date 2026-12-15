#include "manuscriptpath.h"
#include "packagesmoke.h"
#include "crumbwriterimport.h"
#include "crumbwritercompanions.h"
#include "documentstore.h"
#include "documentformats.h"
#include "manuscripteditor.h"
#include "monohighlighter.h"
#include "monoblock.h"
#include "mainwindow.h"
#include "preferences.h"
#include "spellwords.h"
#include "symbolcatalog.h"
#include "textcompanion.h"
#include "thesaurus.h"

#include <QApplication>
#include <QDebug>
#include <QClipboard>
#include <QElapsedTimer>
#include <QFile>
#include <QDialog>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QTextBrowser>
#include <QIcon>
#include <QImageReader>
#include <QSslSocket>
#include <QMap>
#include <QTemporaryDir>
#include <QThread>
#include <QWindow>

namespace {
int fail(const QString &message)
{
    qCritical().noquote() << "Pretty Writer™ package test:" << message;
    return 1;
}

QByteArray readBytes(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

template<typename Predicate> bool until(Predicate ready)
{
    QElapsedTimer clock;
    clock.start();
    while (!ready() && clock.elapsed() < 10000) {
        QApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
    }
    return ready();
}

// Use the same menu entries and embedded guide on each installed desktop.
bool checkDialogs(MainWindow &window)
{
    auto trigger = [&](const QString &title) {
        for (auto *menu : window.findChildren<QMenu *>()) {
            for (auto *action : menu->actions()) {
                if (action->text().section(u'\t', 0, 0).remove('&') == title && action->isEnabled()) {
                    action->trigger();
                    return true;
                }
            }
        }
        return false;
    };
    window.editor()->loadText("Clock");
    if (!trigger("Manuscript statistics…")) return false;
    auto *statistics = window.findChild<QDialog *>("statisticsDialog");
    auto *words = statistics ? statistics->findChild<QLabel *>("statisticsWords") : nullptr;
    if (!words || !until([&] { return statistics->isVisible() && words->text() == "1"; })) return false;
    statistics->close();

    if (!trigger("Pretty Writer™ Help")) return false;
    auto *help = window.findChild<QDialog *>("helpBrowser");
    if (!help || !help->isVisible()) return false;
    auto *topics = help->findChild<QListWidget *>();
    auto *reader = help->findChild<QTextBrowser *>();
    if (!topics || !reader) return false;
    auto contains = [&](const QString &topic, const QString &phrase) {
        const auto entries = topics->findItems(topic, Qt::MatchExactly);
        if (entries.size() != 1) return false;
        topics->setCurrentItem(entries.first());
        return reader->toPlainText().contains(phrase, Qt::CaseInsensitive);
    };
    const bool found = contains("Import and export", "MacRoman")
        && contains("Smart lists", "• Two") && contains("Fixed-width blocks", "New paragraph")
        && contains("Current Keyboard Shortcuts", "Manuscript statistics");
    help->close();
    return found;
}

bool checkMacRoman(ManuscriptEditor *editor, const QTemporaryDir &directory)
{
    const QString text = QStringLiteral("Café");
    const QByteArray expected = QByteArray::fromHex("4361668e");
    editor->loadText(text);
    for (bool fixed : {false, true}) {
        const auto path = directory.filePath(fixed ? "fixed.txt" : "plain.txt");
        const auto format = fixed ? DocumentFormats::Format::FixedText : DocumentFormats::Format::Text;
        const DocumentFormats::TextOptions options{QStringLiteral("MacRoman"), 80, fixed};
        QString error;
        if (!DocumentFormats::exportFile(path, format, options, editor, &error)
            || readBytes(path) != expected
            || DocumentFormats::decode(expected, options.encoding, &error) != text || !error.isEmpty())
            return false;
    }
    return true;
}

bool checkDraftRecovery(const QTemporaryDir &directory)
{
    // Use only a temporary draft. Leave the writer's actual recovery folder alone.
    const auto path = directory.filePath("draft.txt");
    const auto destination = ManuscriptPath::nativeName(directory.filePath("Harbor.v2"));
    if (!destination.endsWith("Harbor.v2.pretty.txt")) return false;
    const QByteArray original = "A page to recover.";
    QFile draft(path);
    if (!draft.open(QIODevice::WriteOnly) || draft.write(original) != original.size()) return false;
    draft.close();
    QString text, error;
    DocumentStore recovered;
    if (!recovered.openDraft(path, &text, &error) || text.toUtf8() != original
        || !recovered.path().isEmpty() || !recovered.needsCloseConfirmation()) return false;
    recovered.setSnapshotProvider([&] { return text; });
    recovered.onError = [&](const QString &reason) { error = reason; };
    recovered.saveAs(destination, false);
    return until([&] { return !recovered.isSaving(); }) && error.isEmpty()
        && !recovered.isDirty() && !QFile::exists(path) && readBytes(destination) == original;
}
}

int runPackageSmokeTest()
{
    QTemporaryDir directory;
    if (!directory.isValid()) return fail(directory.errorString());

    Preferences preferences(directory.filePath("settings.ini"));
    MainWindow window(preferences);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    window.show();
    if (!until([&] { return window.windowHandle() && window.windowHandle()->isExposed(); }))
        return fail("The Qt manuscript window could not be displayed.");
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
    const auto formats = QImageReader::supportedImageFormats();
    if (!formats.contains("jpeg") || !formats.contains("gif"))
        return fail("The installed editor cannot read both JPEG and GIF pictures.");
    if (!QSslSocket::supportsSsl())
        return fail("The installed editor cannot load pictures from HTTPS addresses.");
#endif
    if (QIcon(":/icons/prettywriter.png").pixmap(32, 32).isNull())
        return fail("The manuscript icon could not be decoded.");
    if (QIcon(":/help/prettywriter-mascot.png").pixmap(150, 150).isNull())
        return fail("The logo for offline Help could not be displayed.");
    if (QIcon(":/bsd-first/badge.png").pixmap(72, 72).isNull() ||
        !readBytes(":/bsd-first/CC0").contains("CC0 1.0 Universal"))
        return fail("The BSD first artwork or its dedication is missing.");
    if (!readBytes(":/license/LICENSE").contains("GNU GENERAL PUBLIC LICENSE") ||
        !readBytes(":/license/Product-Notices.txt").contains("Copyright © 2026 Alfredo Llaquet-Alsina.") ||
        !readBytes(":/license/CC-BY-4.0.txt").contains("Attribution 4.0 International"))
        return fail("The offline software license is missing.");
    if (!MonoHighlighter::languages().contains(QStringLiteral("JavaScript")))
        return fail("The installed syntax-highlighting language definitions are unavailable.");
    const auto &symbols = SymbolCatalog::instance();
    const auto heart = symbols.search("U+2661");
    if (heart.size() != 1 || symbols.at(heart.first()).text != QStringLiteral("♡"))
        return fail("The offline symbol catalog could not be searched.");
    if (!SpellWords::available() || !SpellWords().issues(QStringLiteral("She’s writing in color")).isEmpty() ||
        SpellWords().issues("zzqzwrrp").isEmpty())
        return fail("The American English spelling dictionary is unusable.");
    const auto &thesaurus = EnglishThesaurus::instance();
    bool foundPhysician = false;
    for (const auto &sense : thesaurus.lookup("doctor"))
        for (const auto &term : sense.terms)
            if (term.word == QStringLiteral("physician")) foundPhysician = true;
    if (!foundPhysician) return fail("The offline US English thesaurus could not look up doctor.");
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
    if (!thesaurus.usingBundledDictionary()) return fail("The packaged US English thesaurus is missing.");
    if (!SpellWords::usingBundledDictionary()) return fail("The packaged en_US dictionary is missing.");
#endif

    if (!readBytes(":/help/README.md").contains("Harbor.pretty.txt") ||
        !readBytes(":/license/NOTICE.md").contains("WordNet"))
        return fail("The integrated guide or third-party notices are missing.");
    if (!readBytes(":/help/Pretty-Text-Format.txt").contains("U+25C2"))
        return fail("The offline Pretty Text specification is missing.");
    if (!checkDialogs(window))
        return fail("The installed Statistics or Help dialog did not show the expected information.");
    if (!checkMacRoman(window.editor(), directory))
        return fail("The installed text converters could not save and read Café in MacRoman.");
    if (!checkDraftRecovery(directory))
        return fail("The editor could not save a recovered draft as Harbor.v2.pretty.txt.");
    const QString innerTitle = QStringLiteral("━ The Moon Ferry ━");
    const QString literal = QStringLiteral("\\◂one\\▸  ◂one▸\t");
    const auto inner = Monoblock::opening(u"C++") + u'\n' + literal + u'\n' + Monoblock::closing();
    const auto body = innerTitle + u'\n' + inner + u'\n' + QStringLiteral("Pears        3");
    window.editor()->loadText(Monoblock::opening() + u'\n' + body + u'\n' + Monoblock::closing());
    window.editor()->jumpTo(window.editor()->document()->findBlockByNumber(3).position(), false);
    window.editor()->copyMonospacedBlock();
    if (Monoblock::boundaryCount(window.editor()->document()) != 2 || QApplication::clipboard()->text() != body)
        return fail("The installed editor changed the contents or boundaries of a nested monospaced block.");
    QString conversionError;
    window.editor()->loadText("━ A Book ━\nA short PDF proof.");
    const auto pdf = directory.filePath(QStringLiteral("Prova Núria 東京.pdf"));
    if (!DocumentFormats::exportFile(pdf, DocumentFormats::Format::Pdf, {}, window.editor(), &conversionError) ||
        !DocumentFormats::importFile(pdf, DocumentFormats::Format::Pdf, {}, &conversionError).contains("short PDF proof"))
        return fail("Installed PDF export or text extraction failed. " + conversionError);

    const QString manuscript = directory.filePath(QStringLiteral("Capítol 風.txt"));
    const QByteArray original = QByteArray::fromHex("efbbbf") + "Chapter one\r\n";
    QFile file(manuscript);
    if (!file.open(QIODevice::WriteOnly) || file.write(original) != original.size()) return fail(file.errorString());
    file.close();
    DocumentStore store;
    QString loaded, error;
    if (!store.open(manuscript, true, &loaded, &error)) return fail(error);
    if (loaded != QStringLiteral("Chapter one\n") || readBytes(store.backupPath()) != original)
        return fail("Unicode filename, newline decoding or byte-for-byte backup failed.");
    const QString revised = QStringLiteral("L’escriptor—風…\n");
    store.setSnapshotProvider([&] { return revised; });
    store.onError = [&](const QString &reason) { error = reason; };
    store.markEdited();
    store.save();
    if (!until([&] { return !store.isDirty() || !error.isEmpty(); }) || !error.isEmpty())
        return fail(error.isEmpty() ? QStringLiteral("Saving timed out.") : error);
    if (readBytes(manuscript) != QString(revised).replace(u'\n', "\r\n").toUtf8())
        return fail("The saved UTF-8 manuscript has incorrect bytes.");
    TextCompanion dictionary(".dictionary");
    const auto word = QStringLiteral("Cézanne\n").toUtf8();
    if (!dictionary.openManuscript(manuscript, &error) || !dictionary.write(word, &error)) return fail(error);
    if (readBytes(ManuscriptPath::companion(manuscript, ".dictionary")) != word) return fail("Unicode sidecar round trip failed.");
    const auto legacy = directory.filePath(QStringLiteral("Voyage.txt"));
    const QMap<QString, QByteArray> originals{
        {QString(), QStringLiteral("━ Voyage\n— Arrival\n«Ship» at ‹dawn›.").toUtf8()},
        {".characters", "Mara Vale, Mara\n"}, {".recurring", "The Ferry, Night boat\n"},
        {".dictionary", "Tidefruit\n"},
        {".bookmarks", R"({"version":2,"bookmarks":[{"category":"Routes","name":"Dock","line":3}]})"}
    };
    for (auto item = originals.cbegin(); item != originals.cend(); ++item)
        if (!FormatCompanion::write(legacy + item.key(), item.value(), &error)) return fail(error);
    const auto legacyText = DocumentFormats::readCrumbWriterSource(legacy, &error);
    if (!error.isEmpty()) return fail(error);
    const auto converted = CrumbWriterImport::convert(legacyText, 4);
    if (converted.text != QStringLiteral("━ Voyage ━\n─ Arrival ─\n◂Ship▸ at ◃dawn▹."))
        return fail("The installed Crumb Writer importer did not preserve the titles and emphasis.");
    const auto companions = CrumbWriterImport::readCompanions(legacy, legacyText, converted.text, converted.lines);
    if (companions.files.size() != 4 || !companions.warnings.isEmpty())
        return fail("The installed Crumb Writer importer did not read all four companion files.");
    const auto destination = directory.filePath(QStringLiteral("Voyage.pretty.txt"));
    if (!FormatCompanion::stage(destination, converted.text.toUtf8(), companions.files, false, &error, true) ||
        !FormatCompanion::write(destination, converted.text.toUtf8(), &error) ||
        !FormatCompanion::finish(destination, &error)) return fail(error);
    for (const auto &companion : companions.files)
        if (readBytes(ManuscriptPath::companion(destination, companion.suffix)) != companion.value)
            return fail("A companion file was missing or changed after saving the converted manuscript.");
    for (auto item = originals.cbegin(); item != originals.cend(); ++item)
        if (readBytes(legacy + item.key()) != item.value())
            return fail("Import changed an original Crumb Writer file.");
    return 0;
}
