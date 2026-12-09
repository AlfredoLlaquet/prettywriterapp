#pragma once

#include <QList>
#include <QStringList>
#include <QStringView>
#include <functional>
#include <optional>

namespace PrettyTable {

enum class Border { Fine, Thick, Mixed, Double };
// Background import can suspend or stop long grid scans. Interactive edits omit it.
using Checkpoint = std::function<bool()>;

struct Position {
    int row = -1;
    int column = -1;
    int offset = 0; // UTF-16 offset in the logical cell
    bool valid() const { return row >= 0 && column >= 0; }
};

struct Source {
    int line = 0; // relative to the table's opening border
    int offset = 0; // UTF-16 offset in the physical line
};

struct Span {
    int begin = 0; // first writable position, after the left padding
    int end = 0;   // last writable position, before the right padding
    int offset = 0;
    int length = 0; // significant UTF-16 units on this line
};

struct Line {
    int row = -1; // structural borders have no row or cell spans
    QList<Span> cells;
};

struct Layout {
    QStringList lines;
    QList<Line> mapping;
    QList<int> rowStarts; // first content line of each logical row
    int rowEnd(int row) const; // exclusive, at the following border
    Position position(int line, int offset) const;
    Source source(Position position) const;
};

struct Table {
    static constexpr int defaultWidth = 100;
    static constexpr int maxWidth = 32767;
    static constexpr int maxRows = 65535;
    Border border = Border::Fine;
    QList<int> widths; // usable character positions; excludes both padding spaces
    QList<QStringList> rows;

    static QString sizeError(int rows, int columns, int width);
    static std::optional<Table> create(int rows, int columns, int width, Border border, QString *error = nullptr);
    int width() const;
    bool addRow(int after, QString *error = nullptr);
    bool deleteRow(int row, QString *error = nullptr);
    bool addColumn(int after, QString *error = nullptr);
    bool deleteColumn(int column, QString *error = nullptr);
    bool setWidth(int width, QString *error = nullptr);
    bool setColumnWidth(int column, int width, QString *error = nullptr);
    bool setCell(int row, int column, const QString &text, QString *error = nullptr);
    bool fitImportedContents(QString *error = nullptr, const Checkpoint &checkpoint = {});
    Layout render(const Checkpoint &checkpoint = {}) const;
    QString normalText() const;
};

struct Parsed {
    Table table;
    Layout layout; // actual input, including a safely repairable grid
    bool repaired = false;
};

bool isOpening(QStringView line);
bool isFrameLine(QStringView line);
int displayWidth(QStringView text);
// Normalize a logical cell, retaining its raw formatting and an optional source caret.
QString normalizeCell(const QString &source, int tabWidth, int *caret = nullptr);
// Remap several sorted raw offsets together when importing a bookmarked cell.
QString normalizeCell(const QString &source, int tabWidth, QList<int> &carets);
QString normalizeImportedCells(const QString &source, int tabWidth);
enum class SourceFormat { PrettyTextV2, CrumbWriter413 };
std::optional<Parsed> parse(const QStringList &lines, int first = 0,
                            SourceFormat format = SourceFormat::PrettyTextV2, const Checkpoint &checkpoint = {});

} // namespace PrettyTable
