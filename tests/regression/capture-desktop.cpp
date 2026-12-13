// Check keyboard delivery on the isolated Plasma Wayland desktop before
// editing starts. The same helper captures decorated windows from the
// private X11 display that hosts KWin.
#include <QElapsedTimer>
#include <QEventLoop>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QPainter>
#include <QPixmap>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRasterWindow>
#include <QScreen>
#include <QThread>
#include <cstdio>

class KeyboardWindow final : public QRasterWindow
{
public:
    bool lostFocus = false;
    bool pressed = false;
    int pairs = 0;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(QRect(QPoint(0, 0), size()), Qt::white);
        painter.setPen(Qt::black);
        painter.drawText(QRect(QPoint(0, 0), size()), Qt::AlignCenter,
                         QStringLiteral("Checking keyboard input before testing Pretty Writer™"));
    }

    void focusOutEvent(QFocusEvent *) override { lostFocus = true; }
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->spontaneous() && !event->isAutoRepeat() && event->key() == Qt::Key_Shift)
            pressed = true;
    }
    void keyReleaseEvent(QKeyEvent *event) override
    {
        if (pressed && event->spontaneous() && !event->isAutoRepeat() && event->key() == Qt::Key_Shift) {
            pressed = false;
            ++pairs;
        }
    }
};

static int checkKeyboard()
{
    const auto display = qEnvironmentVariable("PRETTYWRITER_TEST_INPUT_DISPLAY");
    if (display.isEmpty() || QGuiApplication::platformName() != "wayland") return 1;
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("DISPLAY", display);
    KeyboardWindow window;
    window.resize(600, 160);
    window.show();
    QElapsedTimer clock;
    clock.start();
    int sent = 0;
    qint64 nextPress = 0;
    // Plasma may still be opening its panels after drawing the wallpaper.
    // Wait for six complete pairs in the same active window, one second apart.
    while (clock.elapsed() < 10000) {
        QGuiApplication::processEvents(QEventLoop::AllEvents, 25);
        if (window.lostFocus) break;
        if (window.isExposed() && window.isActive()) {
            if (window.pairs == 6) {
                std::puts("Plasma Wayland delivered six Shift presses and releases without losing focus.");
                return 0;
            }
            if (clock.elapsed() >= nextPress) {
                if (window.pairs != sent) break;
                QProcess input;
                input.setProcessEnvironment(environment);
                input.start("xdotool", {"key", "--delay", "20", "Shift_L"});
                if (!input.waitForFinished(1200) || input.exitStatus() != QProcess::NormalExit || input.exitCode())
                    return 1;
                ++sent;
                nextPress = clock.elapsed() + 1000;
            }
        }
        QThread::msleep(10);
    }
    std::printf("The test window received %d of %d Shift pairs. %s\n", window.pairs, sent,
                window.lostFocus ? "The window lost focus." : "Keyboard input was incomplete.");
    return 1;
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    if (argc == 2 && QString::fromLocal8Bit(argv[1]) == "--check-keyboard") return checkKeyboard();
    auto *desktop = app.primaryScreen();
    return argc==2 && desktop && desktop->grabWindow(0).save(argv[1]) ? 0 : 1;
}
