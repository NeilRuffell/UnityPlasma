// Normal application window with a chosen app id and title, for
// launcher virtual-desktop qualification (nested harness and the physical
// qualify-standalone-launcher-desktops.sh, which places only these windows).
// Args: APP_ID TITLE STOP_FILE [SECONDS]. Exits when STOP_FILE exists or after
// SECONDS (default 150, at most 1800).
#include <QApplication>
#include <QFileInfo>
#include <QLabel>
#include <QTimer>
#include <QWindow>
#include <QDebug>

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    const auto args=app.arguments();
    if ((args.size()!=4 && args.size()!=5) || !app.platformName().startsWith("wayland")) return 2;
    const int seconds=args.size()==5 ? args.at(4).toInt() : 150;
    if (seconds<1 || seconds>1800) return 2;
    app.setDesktopFileName(args.at(1));
    QLabel window(args.at(2));
    window.setWindowTitle(args.at(2));
    window.setAlignment(Qt::AlignCenter);
    window.resize(420,280);
    window.show();
    bool announced=false;
    QTimer timer;
    QObject::connect(&timer,&QTimer::timeout,&app,[&]{
        if (QFileInfo::exists(args.at(3))) {app.quit();return;}
        if (!announced && window.windowHandle() && window.windowHandle()->isExposed()) {
            announced=true;
            qInfo().noquote()<<"UNITYQT_DESKTOP_FIXTURE_SHOWN"<<args.at(2);
        }
    });
    timer.start(100);
    QTimer::singleShot(seconds*1000,&app,[&]{app.exit(9);});
    return app.exec();
}
