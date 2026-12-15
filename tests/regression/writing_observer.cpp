// This test-only Qt plugin observes the installed program. It never gives
// focus to a widget or delivers a key. The X11 desktop chooses the recipient.
#include <QApplication>
#include <QDialog>
#include <QFileDialog>
#include <QGenericPlugin>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QTabWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QWindow>

namespace {
QJsonArray point(QWidget *widget, QPoint local)
{
    const auto position = widget->mapToGlobal(local);
    return {position.x(), position.y()};
}

QJsonObject observe(QWidget *window)
{
    QJsonObject result{{"title", window->windowTitle()}, {"name", window->objectName()},
                       {"active", window == QApplication::activeWindow()}};
    if (window->objectName() == "manuscriptWindow") {
        auto *tabs = window->findChild<QTabWidget *>("manuscript");
        auto *editor = tabs ? qobject_cast<QPlainTextEdit *>(tabs->currentWidget()) : nullptr;
        if (!editor) return result;
        result["dark"] = window->palette().color(QPalette::Window).lightness() < 128;
        result["text"] = editor->toPlainText();
        result["focus"] = editor->hasFocus();
        if (const auto *widget = QApplication::focusWidget())
            result["focused widget"] = widget->objectName();
        if (auto *query = window->findChild<QLineEdit *>("cw-find"); query && query->isVisible())
            result["find"] = query->text();
        result["tabs"] = tabs->count();
        result["selection"] = editor->textCursor().selectedText();
        auto *notice = window->findChild<QLabel *>("notice");
        if (notice && notice->isVisible()) result["notice"] = notice->text();
        return result;
    }
    const auto rect = window->windowHandle()->frameGeometry();
    result["frame"] = QJsonArray{rect.x(), rect.y(), rect.width(), rect.height()};
    QJsonObject buttons;
    for (auto *button : window->findChildren<QPushButton *>())
        if (button->window() == window && button->isVisible())
            buttons[button->text().remove('&')] = point(button, button->rect().center());
    result["buttons"] = buttons;
    if (auto *dialog = qobject_cast<QFileDialog *>(window)) {
        result["filter"] = dialog->selectedNameFilter();
        if (auto *field = window->findChild<QLineEdit *>("fileNameEdit")) {
            result["filename"] = field->text();
            result["field"] = point(field, field->rect().center());
        }
        if (auto *notice = window->findChild<QLabel *>("destinationNotice"))
            result["notice"] = notice->text();
        if (auto *view = window->findChild<QListView *>("listView")) {
            QJsonArray names;
            const auto *model = view->model();
            for (int i = 0; model && i < model->rowCount(view->rootIndex()); ++i)
                names.append(model->index(i, 0, view->rootIndex()).data().toString());
            result["items"] = names;
        }
    }
    if (auto *box = qobject_cast<QMessageBox *>(window)) result["message"] = box->text();
    if (auto *reader = window->findChild<QTextBrowser *>()) result["help"] = reader->toPlainText();
    return result;
}

QByteArray snapshot()
{
    QJsonObject windows;
    for (auto *w : QApplication::topLevelWidgets()) {
        if (!w->isVisible() || (w->objectName() != "manuscriptWindow" && !qobject_cast<QDialog *>(w))) continue;
        windows.insert(QString::number(w->winId()), observe(w));
    }
    QJsonArray actions;
    QString selected;
    if (auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
        for (auto *action : menu->actions()) {
            if (!action->isEnabled() || !action->isVisible() || action->isSeparator()) continue;
            const auto label = action->text().section(u'\t', 0, 0).remove('&');
            if (menu->activeAction() == action) selected = label;
            actions.append(label);
        }
    }
    return QJsonDocument(QJsonObject{{"windows", windows}, {"menu", actions}, {"selected", selected}}).toJson(QJsonDocument::Compact);
}
}

class WritingObserver final : public QGenericPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QGenericPluginFactoryInterface" FILE "plugin.json")
public:
    QObject *create(const QString &key, const QString &) override
    {
        const auto output = qEnvironmentVariable("PRETTYWRITER_TEST_OBSERVATIONS");
        if (key != "prettywriter-regression" || output.isEmpty()) return nullptr;
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        auto *timer = new QTimer;
        connect(timer, &QTimer::timeout, timer, [output, previous = QByteArray{}]() mutable {
            const auto current = snapshot();
            if (current == previous) return;
            QSaveFile file(output);
            if (!file.open(QIODevice::WriteOnly) || file.write(current) != current.size() || !file.commit())
                qFatal("Could not write the observed desktop state.");
            previous = current;
        });
        timer->start(25);
        return timer;
    }
};
#include "writing_observer.moc"
