// Reproduce the ten editing sessions on disposable copies. Look up key
// recipients at the moment of dispatch, even after switching tabs or dialogs.
#include "commandwindow.h"
#include <algorithm>
#include <QCryptographicHash>
#include <QDir>
#include <QLocale>
#include <QTabWidget>

namespace {
constexpr auto controlShift = Qt::ControlModifier | Qt::ShiftModifier;

void press(Qt::Key code, Qt::KeyboardModifiers modifiers = {}, const QString &text = {})
{
    CHECK(waitFor([] { return QApplication::focusWidget() != nullptr; }));
    key(QApplication::focusWidget(), code, modifiers, text);
}

void undo() { press(Qt::Key_Z, Qt::ControlModifier); }

QByteArray bytes(const QString &path)
{
    QFile file(path);
    CHECK(file.open(QIODevice::ReadOnly));
    const auto data = file.readAll();
    CHECK(file.error() == QFile::NoError);
    return data;
}

void checkWords(Window &w, const QDir &evidence, int words)
{
    CHECK(w.editor->model().isGeneric() && !w.editor->showManuscriptMarkup());
    press(Qt::Key_I, controlShift);
    auto *dialog = w.window.findChild<QDialog *>("statisticsDialog");
    CHECK(dialog && waitFor([&] { return dialog->isActiveWindow(); }));
    const auto *label = dialog->findChild<QLabel *>("statisticsWords");
    CHECK(label);
    const auto expected = QLocale("en_US").toString(words);
    same(label->text(), expected);
    press(Qt::Key_C, Qt::ControlModifier);
    CHECK(QApplication::clipboard()->text().contains("Total words: " + expected));
    CHECK(dialog->grab().save(evidence.filePath("statistics.png")));
    press(Qt::Key_Escape);
    w.window.activateManuscript(false);
    CHECK(waitFor([&] { return w.editor->hasFocus(); }));
}

// Each chart uses a distinct solid ink color on the same cream paper. Read
// that color from the original PNG and check the rendered editor independently.
QPoint checkChart(Window &w, const QString &name, const QDir &evidence)
{
    const auto offset = w.editor->manuscriptText().indexOf("● " + name + " ○");
    CHECK(offset >= 0);
    w.editor->jumpTo(offset);
    const QImage source(w.directory.filePath(name));
    CHECK(!source.isNull());
    QHash<QRgb, int> histogram;
    const auto paper = source.pixel(0, 0);
    for (int y = 0; y < source.height(); ++y)
        for (int x = 0; x < source.width(); ++x)
            if (source.pixel(x, y) != paper) ++histogram[source.pixel(x, y)];
    CHECK(!histogram.isEmpty());
    const auto ink = std::max_element(histogram.cbegin(), histogram.cend()).key();
    auto *view = w.editor->viewport();
    QPoint point;
    QImage image;
    CHECK(waitFor([&] {
        image = view->grab().toImage().convertToFormat(QImage::Format_RGB32);
        int pixels = 0;
        for (int y = 0; y < image.height(); ++y) {
            const auto *row = reinterpret_cast<const QRgb *>(image.constScanLine(y));
            for (int x = 0; x < image.width(); ++x)
                if (row[x] == ink && ++pixels == 500) {
                    point = QPoint(x, y) / image.devicePixelRatio();
                    return true;
                }
        }
        return false;
    }));
    CHECK(image.save(evidence.filePath("display-" + name)));
    return point;
}

void followReturnLink(Window &w, const QString &original, bool switchTabs)
{
    const int link = original.lastIndexOf(u'◖');
    CHECK(link >= 0);
    w.select(link + 3);
    const auto origin = w.editor->textCursor().position();
    press(Qt::Key_J, controlShift);
    auto position = [&] { return w.editor->textCursor().position(); };
    CHECK(waitFor([&] { return w.editor->textCursor().blockNumber() == 1; }));
    CHECK(w.editor->textCursor().block().text() == original.section(u'\n', 1, 1));
    if (!switchTabs) return;
    const int title = position();
    press(Qt::Key_T, Qt::ControlModifier);
    CHECK(waitFor([&] { return w.window.editor() != w.editor && w.window.editor()->hasFocus(); }));
    press(Qt::Key_Tab, Qt::ControlModifier);
    CHECK(waitFor([&] { return w.editor->hasFocus(); }));
    press(Qt::Key_F2);
    CHECK(position() == origin);
    press(Qt::Key_F2, Qt::ShiftModifier);
    CHECK(position() == title);
}

PrettyTable::Table tableAtCaret(Window &w)
{
    const auto grid = w.editor->tableAt(w.editor->textCursor().block());
    CHECK(grid);
    return grid->parsed.table;
}

void bicycle(Window &w, const QString &original)
{
    w.select(original.indexOf("◂Piece▸") + 2);
    const auto before = tableAtCaret(w).rows;
    CHECK(before.size() == 5 && before.first().size() == 3);
    w.click("Table|Add Row");
    const auto expanded = w.editor->manuscriptText();
    auto withRow = before;
    withRow.insert(1, QStringList{"", "", ""});
    CHECK(tableAtCaret(w).rows == withRow);
    undo();
    same(w.editor->manuscriptText(), original);
    press(Qt::Key_Z, controlShift);
    same(w.editor->manuscriptText(), expanded);
    undo();
    w.select(original.indexOf("◂Piece▸") + 2);
    press(Qt::Key_Y, controlShift);
    press(Qt::Key_C, {}, "c");
    auto withColumn = before;
    for (auto &row : withColumn) row.insert(1, "");
    CHECK(tableAtCaret(w).rows == withColumn);
    const auto widened = w.editor->manuscriptText();
    undo();
    same(w.editor->manuscriptText(), original);
    press(Qt::Key_Z, controlShift);
    same(w.editor->manuscriptText(), widened);
    undo();
}

void pear(Window &w, const QString &original)
{
    const int word = original.indexOf("pear in two");
    CHECK(word >= 0);
    w.select(word + 4, word);
    w.click("Format|Bold");
    const auto bold = QString(original).replace(word, 4, "◂pear▸");
    same(w.editor->manuscriptText(), bold);
    press(Qt::Key_K, Qt::ControlModifier);
    const auto both = QString(original).replace(word, 4, "◂◃pear▹▸");
    same(w.editor->manuscriptText(), both);
    auto style = [&](int position) {
        const auto block = w.editor->document()->findBlock(position);
        const int offset = position - block.position();
        for (const auto &span : block.layout()->formats())
            if (span.start <= offset && offset < span.start + span.length) return span.format;
        return QTextCharFormat{};
    };
    CHECK(waitFor([&] {
        return style(word + 2).fontItalic() && style(word + 2).fontWeight() >= QFont::Bold;
    }));
    CHECK(both.at(word + 8) == u' ');
    CHECK(!style(word + 8).fontItalic() && style(word + 8).fontWeight() < QFont::Bold);
    press(Qt::Key_F9, controlShift);
    CHECK(w.editor->showManuscriptMarkup() && w.editor->isReadOnly());
    same(w.editor->manuscriptText(), both);
    press(Qt::Key_F9, controlShift);
    CHECK(!w.editor->showManuscriptMarkup());
    undo();
    same(w.editor->manuscriptText(), bold);
    undo();
}

void cueSheet(Window &w, const QString &original)
{
    const QString sheet = "Clock     Player            Sound\n"
                          "00:00     Weather           A slow shower\n"
                          "00:06     Stationmaster     Two notes\n"
                          "00:10     Porter            Wren\n"
                          "00:14     Weather           Train arrives";
    w.select(original.indexOf(sheet));
    CHECK(w.editor->inMonospacedBlock());
    w.click("Insert|Fixed-Width Block|Copy Block Contents");
    same(QApplication::clipboard()->text(), sheet);
    for (const auto *part : {"Keep the clock running", "Radio collections", "Back to the kitchen"}) {
        const int offset = original.indexOf(part);
        CHECK(offset > original.indexOf(Monoblock::closing()));
        w.select(offset);
        CHECK(!w.editor->inMonospacedBlock());
    }
}

void pencils(Window &w, const QString &original, const QString &picture, QPoint point)
{
    const auto path = w.directory.filePath(picture);
    const auto png = bytes(path);
    mouse(w.editor->viewport(), QEvent::MouseButtonPress, point);
    mouse(w.editor->viewport(), QEvent::MouseButtonRelease, point);
    const auto token = "● " + picture + " ○";
    same(w.editor->textCursor().selectedText(), token);
    press(Qt::Key_Delete);
    same(w.editor->manuscriptText(), QString(original).remove(token));
    CHECK(bytes(path) == png);
    undo();
    same(w.editor->textCursor().selectedText(), token);
    w.click("Insert|Edit Image…", [](QDialog *dialog) {
        CHECK(dialog->objectName() == "imageDialog");
        dialog->reject();
    });
    w.window.resize(660, 540);
    CHECK(waitFor([&] { return w.editor->hasFocus(); }));
}

void exchange(Window &w, const QString &original)
{
    press(Qt::Key_L, Qt::ControlModifier);
    auto *line = w.window.findChild<QLineEdit *>("cw-crumb-number");
    CHECK(line && line->hasFocus());
    line->setText("37");
    press(Qt::Key_Return);
    CHECK(w.editor->hasFocus() && w.editor->textCursor().blockNumber() == 36);
    press(Qt::Key_End);
    press(Qt::Key_Return, {}, "\r");
    same(w.editor->suggestion(), "(11) ");
    QApplication::clipboard()->setText("Open the door.");
    press(Qt::Key_V, Qt::ControlModifier);
    same(w.editor->manuscriptText(), QString(original).replace("(11) Read", "(11) Open the door.\n\n(12) Read"));
    undo();
}

void nightTrain(Window &w, const QString &original)
{
    const QString title = "#main\"Letters from the Night Train\"";
    const QString chapter = "#tit1\"2. Tuesday at Willow Junction\"";
    w.select(original.indexOf("Back to Monday") + 2);
    w.click("Insert|Edit Hyperlink…", linkDialog("Back to Monday’s letters", title, {}, chapter));
    const auto changed = QString(original).replace(title, chapter);
    same(w.editor->manuscriptText(), changed);
    CHECK(waitFor([&] { return w.editor->hasFocus(); }));
    press(Qt::Key_Exclam, Qt::ShiftModifier, "!");
    same(w.editor->manuscriptText(), QString(changed).replace("letters◗", "letters!◗"));
    undo();
    same(w.editor->manuscriptText(), changed);
    undo();
}

void orchard(Window &w, const QString &original)
{
    const QString prose = "◂Day▸ ◂Apples▸ ◂Pears▸ ◂Plums▸\nMonday 1 1 0\nTuesday 0 0 2\n"
                          "Wednesday 2 1 0\nThursday 0 2 1\nFriday 2 0 1\nSaturday 1 1 1";
    const int first = original.indexOf(u'┌');
    const int end = original.indexOf(u'┘') + 1;
    CHECK(first > 0 && end > first);
    w.select(original.indexOf("◂Day▸") + 2);
    w.click("Table|Convert Table to Normal Text");
    same(w.editor->manuscriptText(), QString(original).replace(first, end - first, prose));
    undo();
    w.select(original.indexOf("◂Day▸") + 2);
    const auto restored = tableAtCaret(w);
    CHECK(restored.rows.size() == 7 && restored.widths.size() == 4);
    for (int row = 0; row < 7; ++row)
        CHECK(restored.rows[row] == prose.section(u'\n', row, row).split(u' '));
}

void museum(Window &w)
{
    press(Qt::Key_Dollar, controlShift);
    auto *outline = w.window.findChild<QLineEdit *>("genresSearch");
    CHECK(outline && outline->hasFocus());
    outline->setText("1.2.1.1.1");
    press(Qt::Key_Return, Qt::ControlModifier);
    CHECK(w.editor->hasFocus());
    same(w.editor->textCursor().block().text(), "─ ─ ─ ─ ─ 1.2.1.1.1. The penciled addition");
    auto *query = w.window.findChild<QLineEdit *>("cw-find");
    auto *status = w.window.findChild<QLabel *>("cw-search-status");
    CHECK(query && status);
    for (bool regex : {false, true}) {
        press(regex ? Qt::Key_R : Qt::Key_P, Qt::ControlModifier);
        CHECK(query->hasFocus());
        query->setText(regex ? "violet.*watering can" : "PRINT THIS SIDE");
        if (regex) press(Qt::Key_Return);
        const auto expected = regex ? "violet watering can" : "PRINT THIS SIDE";
        if (!waitFor([&] {
            return w.editor->selectionText() == expected && status->text().startsWith("1 of 1");
        })) {
            std::fprintf(stderr, "Find %s selected '%s'. Search status: '%s'.\n",
                         qPrintable(query->text()), qPrintable(w.editor->selectionText()), qPrintable(status->text()));
            CHECK(false);
        }
        press(Qt::Key_Escape);
    }
}

void session(const QDir &input, const QDir &evidence, int number, int words)
{
    Window w("");
    const auto pictures = input.entryList({"*.png"}, QDir::Files, QDir::Name);
    const auto names = input.entryList({"*.pretty.txt"}, QDir::Files);
    CHECK(pictures.size() == 2 && names.size() == 1);
    for (const auto &name : pictures + names)
        CHECK(QFile::copy(input.filePath(name), w.directory.filePath(name)));
    const auto path = w.directory.filePath(names.first());
    const auto reference = bytes(input.filePath(names.first()));
    const auto original = read(path);
    CHECK(original.toUtf8() == reference);
    CHECK(w.window.loadDocument(path) && w.window.editor() == w.editor);
    CHECK(waitFor([&] { return w.editor->hasFocus(); }));
    same(w.editor->manuscriptText(), original);
    checkWords(w, evidence, words);
    followReturnLink(w, original, number == 2);
    checkChart(w, pictures.first(), evidence);
    const auto point = checkChart(w, pictures.last(), evidence);
    switch (number) {
    case 1: {
        const int pos = original.indexOf("1. From the station");
        CHECK(pos >= 0);
        w.select(pos + 1, pos);
        press(Qt::Key_3, {}, "3");
        const auto changed = w.editor->manuscriptText();
        CHECK(changed.contains("─ 3. From the station to the ferry ─"));
        CHECK(changed.contains("─ ─ ─ 3.2.1. Where to pause"));
        CHECK(changed.contains("─ 4. Across the inner harbor ─") && changed.contains("─ 5. Home through the gardens ─"));
        undo();
        break;
    }
    case 2: break; // History was checked immediately after the jump.
    case 3: bicycle(w, original); break;
    case 4: pear(w, original); break;
    case 5: cueSheet(w, original); break;
    case 6: pencils(w, original, pictures.last(), point); break;
    case 7: exchange(w, original); break;
    case 8: nightTrain(w, original); break;
    case 9: orchard(w, original); break;
    case 10: museum(w); break;
    default: CHECK(false);
    }
    same(w.editor->manuscriptText(), original);
    w.select(original.size());
    press(Qt::Key_X, {}, "x");
    same(w.editor->manuscriptText(), original + "x");
    undo();
    same(w.editor->manuscriptText(), original);
    auto *tabs = w.window.findChild<QTabWidget *>("manuscript");
    CHECK(tabs && tabs->tabText(tabs->currentIndex()).startsWith("• "));
    w.click("File|Save");
    CHECK(waitFor([&] { return !tabs->tabText(tabs->currentIndex()).startsWith("• "); }));
    CHECK(bytes(path) == reference);
    CHECK(w.window.close());
    for (const auto &name : pictures)
        CHECK(bytes(w.directory.filePath(name)) == bytes(input.filePath(name)));
    Window reopened("");
    CHECK(reopened.window.loadDocument(path));
    CHECK(reopened.editor->manuscriptText().toUtf8() == reference);
    CHECK(reopened.window.close());
    const auto digest = QCryptographicHash::hash(reference, QCryptographicHash::Sha256).toHex();
    std::printf("%s: %d words. Saved and reopened %lld bytes. SHA-256 %s\n",
                scenario, words, static_cast<long long>(reference.size()), digest.constData());
    std::fflush(stdout);
}
}

int main(int argc, char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
#ifdef Q_OS_MACOS
    QApplication::setAttribute(Qt::AA_MacDontSwapCtrlAndMeta);
#endif
    scenario = "Writing sessions";
    QTemporaryDir directory;
    CHECK(directory.isValid());
    qputenv("XDG_DATA_HOME", QFile::encodeName(directory.filePath("data")));
    QApplication app(argc, argv);
    QApplication::setQuitOnLastWindowClosed(false);
    QLocale::setDefault(QLocale("en_US"));
    CHECK(argc == 3);
    const QDir manuscripts(app.arguments().at(1)), evidence(app.arguments().at(2));
    const auto folders = manuscripts.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    const int words[] = {1381, 1237, 1407, 1309, 1285, 1318, 1513, 1308, 1379, 1950};
    CHECK(folders.size() == 10);
    int total = 0;
    for (int i = 0; i < folders.size(); ++i) {
        const auto name = folders[i].toUtf8();
        scenario = name.constData();
        CHECK(evidence.mkpath(folders[i]));
        session(QDir(manuscripts.filePath(folders[i])), QDir(evidence.filePath(folders[i])), i + 1, words[i]);
        total += words[i];
    }
    scenario = "Writing sessions";
    CHECK(total == 14087);
    std::puts("All ten manuscripts passed. Statistics reported 14,087 words. All twenty charts appeared.");
}
