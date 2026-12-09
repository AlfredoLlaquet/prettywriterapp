#include "manuscripteditor.h"
#include "monoblock.h"
#include "mainwindow.h"
#include "preferences.h"
#include "monohighlighter.h"
#include "documentformats.h"
#include "prettytext.h"

#include <QApplication>
#include <QAction>
#include <QDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QTimer>
#include <QClipboard>
#include <QFile>
#include <algorithm>
#include <QKeyEvent>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QTextLayout>
#include <cstdio>

namespace {
int failures = 0;
void check(bool value, const char* message)
{
    if (!value) {
        std::fprintf(stderr, "%s\n", message);
        ++failures;
    }
}
void key(ManuscriptEditor& editor, int code, const QString& text = {})
{
    QKeyEvent press(QEvent::KeyPress, code, Qt::NoModifier, text);
    QApplication::sendEvent(&editor, &press);
    QKeyEvent release(QEvent::KeyRelease, code, Qt::NoModifier, text);
    QApplication::sendEvent(&editor, &release);
}
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    const auto close = Monoblock::closing();
    for (const QString& name : {QString(), QStringLiteral("C++"), QStringLiteral("JavaScript"), QString::fromUtf8("A😀")}) {
        const auto open = Monoblock::opening(name);
        check(open.toUcs4().size() == 100 && open.back() == u'━', "Opening boundary width and last cell");
        check(Monoblock::openingLanguage(open) == std::optional<QString>(name), "Opening language round trip");
        check(!Monoblock::openingLanguage(open + u' ') && !Monoblock::openingLanguage(open.mid(1)), "Malformed openings remain text");
    }
    check(Monoblock::opening().count(u'━') == 50 && close == QStringLiteral(" ═").repeated(50), "Plain boundaries");
    check(Monoblock::opening(u"JavaScript").count(u'━') == 44, "JavaScript boundary");
    check(MonoHighlighter::languages().contains("JavaScript"), "Installed KDE language definitions");
    ManuscriptEditor editor;
    editor.resize(340, 330);
    editor.show();
    editor.setSmartLists(true, true);
    editor.setSmartPunctuation(true);
    const auto writingFont = editor.font(), originalMonoFont = editor.prettyTextFont();
    auto monoFont = originalMonoFont;
    monoFont.setPointSize(20);
    editor.setViewFonts(QFont("Serif", 10), monoFont);
    editor.loadText(Monoblock::opening() + QStringLiteral("\na\tb\n") + close);
    for (bool raw : {false, true}) {
        editor.setShowManuscriptMarkup(raw);
        const auto line = editor.document()->findBlockByNumber(1);
        editor.cursorRect(QTextCursor(line));
        const auto row = line.layout()->lineAt(0);
        const qreal fourColumns = 4 * QFontMetricsF(monoFont, editor.viewport()).horizontalAdvance(u' ');
        check(qAbs(row.cursorToX(2) - row.cursorToX(0) - fourColumns) < 1,
              "a tab in a monospaced block reaches the same four-column stop in both views");
    }
    editor.setShowManuscriptMarkup(false);
    editor.setViewFonts(writingFont, originalMonoFont);
    editor.loadText(QStringLiteral("Before\n   one   \n\t2. two\nAfter"));
    editor.selectRange(9, 22, false);
    editor.createMonospacedBlock("JavaScript");
    app.processEvents();
    auto body = editor.document()->findBlockByNumber(2);
    auto range = Monoblock::at(body);
    check(range && range->open.blockNumber() == 1 && range->close.blockNumber() == 4, "Complete selected lines enclosed");
    if (!range) return 1;
    check(!range->open.isVisible() && !range->close.isVisible(), "Writing view hides boundaries");
    editor.jumpTo(body.position(), false);
    editor.copyMonospacedBlock();
    check(app.clipboard()->text() == "   one   \n\t2. two", "Copy contents preserves spaces and tabs");
    editor.changeMonospacedLanguage("C++");
    check(Monoblock::at(editor.textCursor().block())->language == "C++", "Change language without moving out of the block");
    key(editor, Qt::Key_Return, "\r");
    key(editor, Qt::Key_Tab, "\t");
    key(editor, Qt::Key_Minus, "-");
    key(editor, Qt::Key_Minus, "-");
    key(editor, Qt::Key_Left);
    editor.finishTyping();
    editor.copyMonospacedBlock();
    check(app.clipboard()->text() == "\n\t--   one   \n\t2. two", "Code Enter, Tab and smart punctuation are literal");
    editor.insertLiteral(QStringLiteral("\n") + close + u'\n' + QString(250, u'x'));
    const auto manuscript = editor.manuscriptText();
    check(manuscript.contains(PrettyText::escapeLiteral(close)), "Exact closing boundary can be inserted as content");
    body = editor.textCursor().block();
    app.processEvents();
    editor.cursorRect();
    check(body.layout()->lineCount() == 1 && editor.horizontalScrollBar()->maximum() > 0, "Writing view scrolls code without wrapping");
    editor.setShowManuscriptMarkup(true);
    app.processEvents();
    check(Monoblock::at(body)->open.isVisible() && body.layout()->lineCount() == 1, "Pretty Text shows boundaries and scrolls code");
    editor.setShowManuscriptMarkup(false);
    editor.jumpTo(body.position(), false);
    editor.deleteMonospacedBlock();
    check(editor.manuscriptText() == "Before\nAfter", "Delete entire block");
    editor.undo();
    check(editor.manuscriptText() == manuscript, "Deletion is one undo operation");
    editor.jumpTo(editor.document()->findBlockByNumber(2).position(), false);
    editor.convertMonospacedBlock();
    check(!Monoblock::at(editor.textCursor().block()) && editor.manuscriptText().contains(PrettyText::escapeLiteral(close)), "Conversion protects literal notation");
    editor.undo();
    check(editor.manuscriptText() == manuscript, "Conversion is one undo operation");
    const QString words = QStringLiteral("\tconst x = 1;   \n\n  // ``` and ━");
    const auto sample = QStringLiteral("Before\n") + Monoblock::opening(u"JavaScript") + u'\n'
        + PrettyText::escapeLiteral(words) + u'\n' + close + QStringLiteral("\nAfter");
    editor.loadText(sample);
    const auto formatted = DocumentFormats::formattedDocument(&editor);
    check(DocumentFormats::fromRichText(*formatted) == sample, "Rich document recovers literal code and language");
    const auto html = DocumentFormats::toHtml(*formatted);
    check(html.contains("<pre") && html.contains("data-language=\"JavaScript\"")
        && DocumentFormats::fromPrettyHtml(QString::fromUtf8(html)) == std::optional<QString>(sample), "Preformatted HTML round trip");
    QTemporaryDir files;
    for (const auto kind : {DocumentFormats::Format::Markdown, DocumentFormats::Format::Docx, DocumentFormats::Format::Odt,
            DocumentFormats::Format::Text, DocumentFormats::Format::FixedText, DocumentFormats::Format::Pdf}) {
        const auto path = files.filePath(QString::number(int(kind)));
        QString error;
        DocumentFormats::TextOptions options;
        options.columns = 10;
        check(DocumentFormats::exportFile(path, kind, options, &editor, &error), "Export of a code block succeeds");
        if (kind == DocumentFormats::Format::Text || kind == DocumentFormats::Format::FixedText) {
            QFile file(path);
            check(file.open(QIODevice::ReadOnly) && QString::fromUtf8(file.readAll()) == QStringLiteral("Before\n") + words + QStringLiteral("\nAfter"),
                "Plain and fixed text keep every code tab, space and physical line");
        } else if (kind != DocumentFormats::Format::Pdf) {
            const auto imported = DocumentFormats::importFile(path, kind, {}, &error);
            if (imported != sample) {
                std::fprintf(stderr, "Round trip format %d: %s\n", int(kind), qPrintable(imported));
                ++failures;
            }
        }
    }
    const auto colors = editor.document()->findBlockByNumber(2).layout()->formats();
    check(std::any_of(colors.cbegin(), colors.cend(), [](const auto& range) {
        return range.format.foreground().style() != Qt::NoBrush && range.format.foreground().color().alpha() != 0;
    }), "KDE language definition colors the code");
    const auto legacy = PrettyText::oldDivider();
    const auto protectedSource = Monoblock::opening() + QStringLiteral("\n\t  1.  one   \n \t\n")
        + legacy + QStringLiteral("\n\t  2.   two  \n") + close;
    const auto dirty = QStringLiteral("Outside   words  \n") + protectedSource + QStringLiteral("\nA\tB   \n\n");
    editor.loadText(dirty);
    editor.setShowManuscriptMarkup(true);
    editor.setShowManuscriptMarkup(false);
    check(editor.manuscriptText() == dirty, "Legacy punctuation inside code survives load and view changes verbatim");
    editor.cleanManuscript(false);
    check(editor.manuscriptText() == QStringLiteral("Outside words\n") + protectedSource + QStringLiteral("\nA\tB\n\n"),
        "Space cleanup skips both code boundaries and all code whitespace");
    editor.cleanManuscript(true);
    check(editor.manuscriptText() == QStringLiteral("Outside words\n") + protectedSource + QStringLiteral("\nA   B\n\n"),
        "Expanding tabs skips every code line while respecting surrounding paragraphs and EOF");
    editor.undo();
    editor.undo();
    check(editor.manuscriptText() == dirty, "Both whitespace commands undo independently");
    const auto longCode = Monoblock::opening() + u'\n' + QString(400, u'w') + u'\n' + close;
    for (const auto& source : {longCode, longCode + u'\n'}) {
        editor.loadText(source);
        check(editor.textCursor().blockNumber() == 1 && editor.textCursor().atBlockEnd(),
            "Opening at the end of code leaves the caret on its final visible line");
    }
    app.processEvents();
    const auto wide = editor.horizontalScrollBar()->maximum();
    auto wideLine = editor.document()->findBlockByNumber(1);
    editor.selectRange(wideLine.position(), wideLine.position() + wideLine.length() - 1, false);
    editor.insertLiteral("short");
    app.processEvents();
    editor.cursorRect();
    app.processEvents();
    check(wide > 0 && editor.horizontalScrollBar()->maximum() < wide, "Shortening the longest code line shrinks its scroll range");
    const auto unicode = QString::fromUtf8("◂e\xCC\x81z");
    editor.loadText(Monoblock::opening() + u'\n' + PrettyText::escapeLiteral(unicode) + u'\n' + close);
    editor.jumpTo(editor.document()->findBlockByNumber(1).position(), false);
    editor.setOverwriteMode(true);
    key(editor, Qt::Key_A, "a");
    key(editor, Qt::Key_B, "b");
    editor.setOverwriteMode(false);
    editor.copyMonospacedBlock();
    check(app.clipboard()->text() == "abz", "Overwrite replaces a literal triangle and an accented grapheme without orphaning markup");
    editor.loadText(Monoblock::opening() + QStringLiteral("\n9.   list\n") + close + u'\n');
    auto inside = editor.document()->findBlockByNumber(1);
    editor.jumpTo(inside.position() + inside.length() - 1, false);
    key(editor, Qt::Key_Return, "\r");
    check(!editor.hasListProposal() && editor.manuscriptText() == Monoblock::opening()
        + QStringLiteral("\n9.   list\n\n") + close + u'\n', "Smart lists and automatic blank lines stay suspended inside code");

    Preferences prefs(files.filePath("settings.ini"));
    MainWindow window(prefs);
    window.show();
    app.processEvents();
    auto* active = static_cast<ManuscriptEditor*>(window.findChild<QPlainTextEdit*>("manuscript"));
    auto* create = window.findChild<QAction*>("mono.create");
    auto* change = window.findChild<QAction*>("mono.language");
    auto* copy = window.findChild<QAction*>("mono.copy");
    auto* remove = window.findChild<QAction*>("mono.delete");
    auto* convert = window.findChild<QAction*>("mono.convert");
    check(active && create && change && copy && remove && convert, "All five block commands are in the main menu");
    if (active && create && change && copy && remove && convert) {
        active->loadText("one\nsecond");
        active->jumpTo(1, false);
        app.processEvents();
        check(create->isEnabled() && !change->isEnabled(), "Menu commands reflect the current paragraph");
        QTimer::singleShot(0, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            check(dialog, "Create command opens the searchable language chooser");
            if (!dialog) return;
            auto* languages = dialog->findChild<QListWidget*>();
            auto* filter = dialog->findChild<QLineEdit*>();
            check(languages && languages->currentItem()->text() == "Text", "The chooser starts on Text");
            if (filter) filter->setText("JavaScript");
            dialog->accept();
        });
        create->trigger();
        check(active->inMonospacedBlock() && active->manuscriptText().startsWith(Monoblock::opening(u"JavaScript")),
            "Selecting a filtered language creates a highlighted block");
        check(!create->isEnabled() && change->isEnabled(), "Menu enables existing-block commands inside the new block");
        copy->trigger();
        check(app.clipboard()->text() == "one", "Copy command uses visible content only");
        QTimer::singleShot(0, [] {
            if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                dialog->findChild<QListWidget*>()->setCurrentRow(0);
                dialog->accept();
            }
        });
        change->trigger();
        check(active->manuscriptText().startsWith(Monoblock::opening()), "Choosing Text removes the label");
        convert->trigger();
        check(active->manuscriptText() == "one\nsecond", "Regular text conversion through the Format menu");
    }
    return failures ? 1 : 0;
}
