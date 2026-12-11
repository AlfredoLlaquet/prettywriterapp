#include "referencedialogs.h"
#include "manuscriptimages.h"
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTimer>

using namespace InlineReferences;

namespace ReferenceDialogs {
namespace {
constexpr auto locationMime = "application/x-prettywriter-address-source";

class Preview final : public QWidget {
public:
    using QWidget::QWidget;
    ImageOptions options;
    qreal imageSpacing = 0;
    QImage picture;
    QSize sizeHint() const override { return {360, 120}; }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(rect(), palette().base());
        auto area = QRectF(rect()).adjusted(8, 8, -8, -8);
        const QSizeF natural = picture.isNull() ? QSizeF(100, 65) : QSizeF(picture.size());
        QSizeF size = options.size(natural, area.width()*2) * .5;

        if (size.width() > area.width() || size.height() > area.height() * .68)
            size.scale(area.width() * .88, area.height() * .68, Qt::KeepAspectRatio);
        qreal left = area.left();
        if (options.position == Placement::Center) left += (area.width() - size.width()) / 2;
        if (options.position == Placement::Right) left = area.right() - size.width();
        QRectF box({left, area.top() + 14}, size);
        // Like the image itself, spacing in the preview is at half scale.
        const qreal gap = options.wrap ? imageSpacing * .5 : 0;
        const auto exclusion = box.adjusted(-gap, -gap, gap, gap);
        p.setPen(QPen(palette().mid().color(), 2, Qt::SolidLine, Qt::FlatCap));
        for (qreal y = area.top() + 4; y < area.bottom(); y += 9) {
            if (y + 1 <= exclusion.top() || y - 1 >= exclusion.bottom()) p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
            else if (options.wrap) {
                if (exclusion.left() > area.left()) p.drawLine(QPointF(area.left(), y), QPointF(exclusion.left(), y));
                if (exclusion.right() < area.right()) p.drawLine(QPointF(exclusion.right(), y), QPointF(area.right(), y));
            }
        }
        if (picture.isNull()) {
            p.setBrush(palette().alternateBase());
            p.drawRect(box);
            p.drawLine(box.topLeft(), box.bottomRight());
            p.drawLine(box.topRight(), box.bottomLeft());
        } else ManuscriptImages::draw(p, box, picture, {}, palette());
    }
};
}

void copyAddress(const QString& manuscript, const QString& fragment)
{
    auto* data = new QMimeData;
    data->setText(QFileInfo(manuscript).fileName() + fragment);
    if (!manuscript.isEmpty())
        data->setData(locationMime, QFileInfo(manuscript).absoluteFilePath().toUtf8());
    QApplication::clipboard()->setMimeData(data);
}

QString pastedAddress(const QString& text, const QString& recipient)
{
    const auto* data = QApplication::clipboard()->mimeData();
    if (!data || !data->hasFormat(locationMime) || data->text() != text) return text;
    const auto source = QString::fromUtf8(data->data(locationMime));
    const auto name = QFileInfo(source).fileName();
    if (!text.startsWith(name + u'#') || source.isEmpty()) return text;
    return relative(source, recipient) + text.mid(name.size());
}

std::optional<LinkEdit> hyperlink(QWidget* parent, const QString& manuscript, const QString& label,
                                  const QString& address, bool existing, bool removable)
{
    QDialog dialog(parent);
    dialog.setObjectName("hyperlinkDialog");
    dialog.setWindowTitle(existing ? QObject::tr("Edit Hyperlink") : QObject::tr("Hyperlink"));
    auto* form = new QFormLayout(&dialog);
    auto* words = new QLineEdit(label, &dialog);
    words->setObjectName("linkWords");
    auto* destination = new QLineEdit(address, &dialog);
    destination->setObjectName("linkAddress");
    destination->setMinimumWidth(330);
    auto* browse = new QPushButton(QObject::tr("Choose File…"), &dialog);
    browse->setObjectName("chooseLinkFile");
    auto* row = new QHBoxLayout;
    row->addWidget(destination);
    row->addWidget(browse);
    form->addRow(QObject::tr("Linked words"), words);
    form->addRow(QObject::tr("Address"), row);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    bool remove = false;
    if (existing && removable) {
        auto* button = buttons->addButton(QObject::tr("Remove Link"), QDialogButtonBox::DestructiveRole);
        button->setObjectName("removeLink");
        QObject::connect(button, &QPushButton::clicked, &dialog, [&] { remove = true; dialog.accept(); });
    }
    QObject::connect(destination, &QLineEdit::textEdited, &dialog, [&](const QString& value) {
        const auto rebased = pastedAddress(value, manuscript);
        if (rebased != value) destination->setText(rebased);
    });
    QObject::connect(browse, &QPushButton::clicked, &dialog, [&] {
        const auto file = QFileDialog::getOpenFileName(&dialog, QObject::tr("Choose a link destination"), QFileInfo(manuscript).absolutePath());
        if (!file.isEmpty()) destination->setText(relative(file, manuscript));
    });
    auto validate = [&] { buttons->button(QDialogButtonBox::Ok)->setEnabled(!destination->text().trimmed().isEmpty()); };
    QObject::connect(destination, &QLineEdit::textChanged, &dialog, validate);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    validate();
    destination->selectAll();
    destination->setFocus();
    if (dialog.exec() != QDialog::Accepted) return {};
    return LinkEdit{destination->text().trimmed(), words->text(), remove};
}

std::optional<Reference> image(QWidget* parent, const QString& manuscript, ManuscriptImages::Cache& cache,
                                const std::optional<Reference>& current, qreal imageSpacing)
{
    QDialog dialog(parent);
    dialog.setObjectName("imageDialog");
    dialog.setWindowTitle(current ? QObject::tr("Edit Image") : QObject::tr("Insert Image"));
    auto* form = new QFormLayout(&dialog);
    auto* source = new QLineEdit(current ? current->address : QString(), &dialog);
    source->setObjectName("imageAddress");
    source->setMinimumWidth(300);
    auto* browse = new QPushButton(QObject::tr("Choose File…"), &dialog);
    browse->setObjectName("chooseImageFile");
    auto* row = new QHBoxLayout;
    row->addWidget(source);
    row->addWidget(browse);
    form->addRow(QObject::tr("File or web address"), row);
    auto* sizing = new QComboBox(&dialog);
    sizing->addItems({QObject::tr("Original size"), QObject::tr("Pixels"), QObject::tr("Percentage of available width")});
    form->addRow(QObject::tr("Size"), sizing);
    const auto initial = current ? current->image : ImageOptions();
    sizing->setCurrentIndex(initial.pixels.isValid() ? 1 : initial.percent ? 2 : 0);
    auto spin = [&](const QString& suffix, int initialValue) {
        auto* control = new QSpinBox(&dialog);
        control->setRange(1, 100000);
        control->setSuffix(suffix);
        control->setValue(qMax(1, initialValue));
        return control;
    };
    auto* width = spin(QObject::tr(" px"), initial.pixels.width());
    auto* height = spin(QObject::tr(" px"), initial.pixels.height());
    auto* keep = new QCheckBox(QObject::tr("Keep proportions"), &dialog);
    keep->setChecked(true);
    auto* percent = spin("%", initial.percent ? initial.percent : 50);
    form->addRow(QObject::tr("Width"), width);
    form->addRow(QObject::tr("Height"), height);
    form->addRow(keep);
    form->addRow(QObject::tr("Width percentage"), percent);
    auto* placement = new QComboBox(&dialog);
    placement->addItems({QObject::tr("Left"), QObject::tr("Center"), QObject::tr("Right")});
    placement->setCurrentIndex(int(initial.position));
    form->addRow(QObject::tr("Position"), placement);
    auto* flow = new QComboBox(&dialog);
    flow->addItems({QObject::tr("On its own line"), QObject::tr("Wrap text around image")});
    flow->setCurrentIndex(initial.wrap ? 1 : 0);
    form->addRow(QObject::tr("Text flow"), flow);
    Preview preview(&dialog);
    preview.imageSpacing = imageSpacing;
    preview.setMinimumHeight(100);
    form->addRow(QObject::tr("Preview"), &preview);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    const auto options = [&] {
        ImageOptions o;
        if (sizing->currentIndex() == 1) o.pixels = {width->value(), height->value()};
        if (sizing->currentIndex() == 2) o.percent = percent->value();
        o.position = Placement(placement->currentIndex());
        o.wrap = flow->currentIndex() == 1;
        o.explicitPosition = initial.explicitPosition;
        o.explicitFlow = initial.explicitFlow;
        return o;
    };
    auto update = [&] {
        const int mode = sizing->currentIndex();
        form->setRowVisible(width, mode == 1);
        form->setRowVisible(height, mode == 1);
        form->setRowVisible(keep, mode == 1);
        form->setRowVisible(percent, mode == 2);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(!source->text().trimmed().isEmpty());
        preview.options = options();
        preview.update();
    };
    // Update only after typing settles; changing a spin box never starts a download.
    QTimer debounce;
    debounce.setSingleShot(true);
    debounce.setInterval(320);
    QString lastAddress;
    QPointer<ManuscriptImages::Cache> liveCache(&cache);
    auto readImage = [&] {
        if (!liveCache) return;
        const QString address = source->text().trimmed();
        if (address.isEmpty()) { preview.picture = {}; update(); return; }
        preview.picture = cache.load(resolve(address, manuscript));
        if (!preview.picture.isNull() && (width->value() == 1 || height->value() == 1 || (!lastAddress.isEmpty() && lastAddress != address))) {
            QSignalBlocker a(width), b(height);
            width->setValue(preview.picture.width());
            height->setValue(preview.picture.height());
        }
        lastAddress = address;
        update();
    };
    // The preview shares the document's asynchronous image cache.
    const auto previousChanged = cache.changed;
    cache.changed = [&] { if (previousChanged) previousChanged(); readImage(); };
    QObject::connect(&debounce, &QTimer::timeout, &dialog, readImage);
    QObject::connect(source, &QLineEdit::textChanged, &dialog, [&] { debounce.start(); update(); });
    QObject::connect(browse, &QPushButton::clicked, &dialog, [&] {
        const auto file = QFileDialog::getOpenFileName(&dialog, QObject::tr("Choose an image"), QFileInfo(manuscript).absolutePath(),
            QObject::tr("Images (*.png *.jpg *.jpeg *.webp *.gif *.bmp *.svg *.tif *.tiff);;All files (*)"));
        if (!file.isEmpty()) source->setText(relative(file, manuscript));
    });
    QObject::connect(width, &QSpinBox::valueChanged, &dialog, [&](int value) {
        if (keep->isChecked() && !preview.picture.isNull()) {
            QSignalBlocker blocker(height);
            height->setValue(qRound(value * double(preview.picture.height()) / preview.picture.width()));
        }
        update();
    });
    QObject::connect(height, &QSpinBox::valueChanged, &dialog, [&](int value) {
        if (keep->isChecked() && !preview.picture.isNull()) {
            QSignalBlocker blocker(width);
            width->setValue(qRound(value * double(preview.picture.width()) / preview.picture.height()));
        }
        update();
    });
    for (auto* control : {sizing, placement, flow}) QObject::connect(control, &QComboBox::currentIndexChanged, &dialog, update);
    QObject::connect(percent, &QSpinBox::valueChanged, &dialog, update);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    readImage();
    source->setFocus();
    const auto result = dialog.exec();
    if (liveCache) liveCache->changed = previousChanged;
    if (result != QDialog::Accepted) return {};
    Reference ref;
    ref.kind = Kind::Image;
    ref.address = source->text().trimmed();
    ref.image = options();
    return ref;
}
}
