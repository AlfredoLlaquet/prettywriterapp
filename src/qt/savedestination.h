#pragma once

#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <functional>

// Save As and Export must check, confirm and write the very same pathname.
// QFileDialog::selectFile can leave a focused filename field unchanged.
class SaveDestinationDialog final : public QFileDialog {
public:
    using QFileDialog::QFileDialog;

    // Return the final name. A message keeps the dialog open so that the
    // writer can accept the suggestion, edit it or cancel the operation.
    std::function<QString(const QString &, QString *)> checkName;

    void accept() override
    {
        const auto files = selectedFiles();
        if (!checkName || files.isEmpty() || QFileInfo(files.first()).isDir()) {
            QFileDialog::accept();
            return;
        }
        if (files.size() != 1) {
            explain(tr("Choose one filename for this copy."));
            return;
        }
        QString message;
        const QString name = checkName(files.first(), &message);
        if (name != files.first()) {
            const QFileInfo target(name);
            if (directory() != target.absoluteDir()) setDirectory(target.absolutePath());
            selectFile(target.fileName());
            if (auto *field = findChild<QLineEdit *>("fileNameEdit")) {
                field->setText(target.fileName());
                field->setFocus();
                field->selectAll();
            }
        }
        if (!message.isEmpty()) {
            explain(message);
            return;
        }
        if (selectedFiles() != QStringList{name}) {
            explain(tr("Enter the full filename %1 to save the copy.").arg(name));
            return;
        }
        QFileDialog::accept(); // Qt asks about replacing only the verified file.
    }

private:
    void explain(const QString &message)
    {
        if (!notice_) {
            notice_ = new QLabel(this);
            notice_->setObjectName("destinationNotice");
            notice_->setWordWrap(true);
            notice_->setTextFormat(Qt::PlainText);
            if (auto *grid = qobject_cast<QGridLayout *>(layout()))
                grid->addWidget(notice_, grid->rowCount(), 0, 1, grid->columnCount());
        }
        notice_->setText(message);
        notice_->show();
    }

    QLabel *notice_ = nullptr;
};
