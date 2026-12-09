#pragma once

#include <QList>
#include <QSize>
#include <QString>
#include <QUrl>
#include <optional>

namespace InlineReferences {
enum class Kind { Link, Image };
enum class Placement { Left, Center, Right };
struct ImageOptions {
    QSize pixels;
    int percent = 0;
    Placement position = Placement::Left;
    bool wrap = false;
    bool explicitPosition = false, explicitFlow = false;
    QString notation() const;
    QSizeF size(QSizeF intrinsic, qreal available) const;
};
struct Reference {
    Kind kind = Kind::Link;
    int start = 0, end = 0, labelStart = 0, labelEnd = 0;
    QString address;
    ImageOptions image;
};
QList<Reference> parse(QStringView text);
QString plainText(QStringView source);
QString link(QStringView markedLabel, QStringView address);
QString picture(QStringView address, const ImageOptions& options);
std::optional<ImageOptions> parseOptions(QStringView options);
QUrl resolve(const QString& address, const QString& manuscript);
QString relative(const QString& file, const QString& manuscript);

struct Anchor {
    QString file, text;
    int level = 0; // 0 is a paragraph, -1 is the main title.
    int occurrence = 1;
    QString fragment() const;
};
std::optional<Anchor> anchor(const QString& address);
}
