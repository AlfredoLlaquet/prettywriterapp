// The FreeBSD test session runs KWin in a dedicated virtual X11 display.
// Record the completed frame, including the window decorations KWin draws.
#include <QGuiApplication>
#include <QPixmap>
#include <QScreen>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    auto *desktop = app.primaryScreen();
    return argc==2 && desktop && desktop->grabWindow(0).save(argv[1]) ? 0 : 1;
}
